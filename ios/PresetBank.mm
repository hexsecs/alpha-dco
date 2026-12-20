#import "PresetBank.h"

#include <cmath>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace juno {
namespace {
constexpr NSUInteger bankVersion = 2;
constexpr NSUInteger maxPresets = 4096;
constexpr NSUInteger maxBankBytes = 4 * 1024 * 1024;

bool UserId(NSString* id) {
  return [id isKindOfClass:NSString.class] && [id hasPrefix:@"user."] &&
         [[NSUUID alloc] initWithUUIDString:[id substringFromIndex:5]] != nil;
}

bool PresetId(NSString* id) {
  if (UserId(id)) return true;
  if (![id isKindOfClass:NSString.class] || ![id hasPrefix:@"factory."] || id.length > 64) return false;
  auto* forbidden = [[NSCharacterSet characterSetWithCharactersInString:@"abcdefghijklmnopqrstuvwxyz0123456789.-"] invertedSet];
  return [id rangeOfCharacterFromSet:forbidden].location == NSNotFound;
}

NSString* PresetName(id text) {
  if (![text isKindOfClass:NSString.class]) return nil;
  NSString* clean = [text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
  const char* value = clean.UTF8String;
  if (!value || clean.length > 40 || !PresetSession::validText(value)) return nil;
  return clean;
}

NSMutableDictionary* EmptyBank() {
  return [@{@"version": @(bankVersion), @"user": [NSMutableArray array],
            @"favorites": [NSMutableArray array], @"recent": [NSMutableArray array]} mutableCopy];
}

NSMutableDictionary* Decode(NSData* data) {
  if (!data || data.length > maxBankBytes) return nil;
  id raw = [NSJSONSerialization JSONObjectWithData:data options:0 error:nullptr];
  if (![raw isKindOfClass:NSDictionary.class]) return nil;
  NSDictionary* doc = raw;
  if (![doc[@"version"] isEqual:@1] && ![doc[@"version"] isEqual:@(bankVersion)]) return nil;
  if (![doc[@"user"] isKindOfClass:NSArray.class] || [doc[@"user"] count] > maxPresets) return nil;

  NSMutableDictionary* value = EmptyBank();
  NSMutableSet* ids = [NSMutableSet set];
  for (id row in doc[@"user"]) {
    if (![row isKindOfClass:NSDictionary.class]) return nil;
    NSString* id = row[@"id"];
    NSString* name = PresetName(row[@"name"]);
    Patch patch;
    if (!UserId(id) || !name || [ids containsObject:id] || !ReadPresetValues(row[@"values"], patch))
      return nil;
    [ids addObject:id];
    [value[@"user"] addObject:@{@"id": id, @"name": name, @"values": PresetValues(patch)}];
  }
  // Version 1 had no preference lists. IDs never depend on factory bank order.
  if ([doc[@"version"] isEqual:@(bankVersion)]) {
    for (NSString* key in @[@"favorites", @"recent"]) {
      NSArray* list = doc[key];
      if (![list isKindOfClass:NSArray.class] || list.count > maxPresets + 32) return nil;
      for (id id in list) {
        if (!PresetId(id)) return nil;
        if (UserId(id) && ![ids containsObject:id]) continue;
        if (![value[key] containsObject:id]) [value[key] addObject:id];
      }
    }
  }
  return value;
}

struct FileLock {
  int fd = -1;
  explicit FileLock(NSURL* path) {
    fd = open(path.fileSystemRepresentation, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (fd >= 0 && flock(fd, LOCK_EX) < 0) {
      close(fd);
      fd = -1;
    }
  }
  ~FileLock() { if (fd >= 0) close(fd); }
};

NSData* ReadBank(NSURL* path) {
  NSNumber* size = nil;
  if (![path getResourceValue:&size forKey:NSURLFileSizeKey error:nullptr] ||
      size.unsignedLongLongValue > maxBankBytes) return nil;
  return [NSData dataWithContentsOfURL:path options:0 error:nullptr];
}
} // namespace

NSArray* PresetValues(const Patch& patch) {
  NSMutableArray* values = [NSMutableArray arrayWithCapacity:parameters.size()];
  for (size_t id = 0; id < parameters.size(); ++id) [values addObject:@(patch.get(id))];
  return values;
}

bool ReadPresetValues(id values, Patch& patch) {
  if (![values isKindOfClass:NSArray.class] || [values count] != parameters.size()) return false;
  Patch next;
  for (size_t index = 0; index < parameters.size(); ++index) {
    id item = [values objectAtIndex:index];
    if (![item isKindOfClass:NSNumber.class] || CFGetTypeID((__bridge CFTypeRef)item) == CFBooleanGetTypeID())
      return false;
    const double v = [item doubleValue];
    if (!std::isfinite(v) || v < parameters[index].minimum || v > parameters[index].maximum ||
        v != std::trunc(v) || !next.set(index, static_cast<int>(v))) return false;
  }
  patch = next;
  return true;
}

PresetBank::PresetBank(NSURL* root) {
  if (!root) {
    root = [[NSFileManager defaultManager] URLsForDirectory:NSApplicationSupportDirectory
                                                 inDomains:NSUserDomainMask].firstObject;
    root = [root URLByAppendingPathComponent:@"AlphaJuno Presets" isDirectory:YES];
  }
  directory = root;
}

NSDictionary* PresetBank::read() const {
  if (!directory) return EmptyBank();
  return Decode(ReadBank([directory URLByAppendingPathComponent:@"bank.json"])) ?:
         Decode(ReadBank([directory URLByAppendingPathComponent:@"bank.previous.json"])) ?: EmptyBank();
}

NSDictionary* PresetBank::edit(NSString* action, NSString* presetId, NSString* name, const Patch* patch) const {
  return update(action, presetId, name, patch, nullptr);
}

NSDictionary* PresetBank::importTones(const std::vector<sysex::Tone>& tones) const {
  return update(nil, nil, nil, nullptr, &tones);
}

NSDictionary* PresetBank::update(NSString* action, NSString* presetId, NSString* name, const Patch* patch,
                                 const std::vector<sysex::Tone>* tones) const {
  if (!directory || ![[NSFileManager defaultManager] createDirectoryAtURL:directory
                         withIntermediateDirectories:YES attributes:nil error:nullptr]) return nil;
  FileLock lock([directory URLByAppendingPathComponent:@"bank.lock"]);
  if (lock.fd < 0) return nil;

  NSURL* primary = [directory URLByAppendingPathComponent:@"bank.json"];
  NSURL* backup = [directory URLByAppendingPathComponent:@"bank.previous.json"];
  NSData* oldData = ReadBank(primary);
  NSMutableDictionary* value = Decode(oldData);
  const bool hadPrimary = value != nil;
  NSData* previous = hadPrimary ? nil : ReadBank(backup);
  if (!value) {
    if (oldData) {
      id unrecognized = [NSJSONSerialization JSONObjectWithData:oldData options:0 error:nullptr];
      if ([unrecognized isKindOfClass:NSDictionary.class] &&
          [unrecognized[@"version"] isKindOfClass:NSNumber.class] &&
          [unrecognized[@"version"] unsignedIntegerValue] > bankVersion) return nil;
    }
    value = Decode(previous) ?: EmptyBank();
  }

  NSMutableArray* entries = value[@"user"];
  const auto index = [entries indexOfObjectPassingTest:^BOOL(NSDictionary* row, NSUInteger, BOOL*) {
    return [row[@"id"] isEqual:presetId];
  }];
  NSString* result = nil;
  if (tones) {
    if (tones->empty() || tones->size() > maxPresets - entries.count) return nil;
    for (const auto& tone : *tones) {
      NSString* title = PresetName([NSString stringWithUTF8String:tone.name.c_str()]);
      if (!title) return nil;
      NSString* importedId = [@"user." stringByAppendingString:NSUUID.UUID.UUIDString.lowercaseString];
      if (!result) result = importedId;
      [entries addObject:@{@"id":importedId, @"name":title, @"values":PresetValues(tone.patch)}];
    }
  } else if ([action isEqualToString:@"save"] && patch && (name = PresetName(name)) && entries.count < maxPresets) {
    result = [@"user." stringByAppendingString:NSUUID.UUID.UUIDString.lowercaseString];
    [entries addObject:@{@"id":result, @"name":name, @"values":PresetValues(*patch)}];
  } else if ([action isEqualToString:@"favorite"] && PresetId(presetId) && (!UserId(presetId) || index != NSNotFound)) {
    NSMutableArray* favorites = value[@"favorites"];
    if ([favorites containsObject:presetId]) [favorites removeObject:presetId]; else [favorites addObject:presetId];
  } else if ([action isEqualToString:@"recent"] && PresetId(presetId) && (!UserId(presetId) || index != NSNotFound)) {
    NSMutableArray* recent = value[@"recent"];
    [recent removeObject:presetId];
    [recent insertObject:presetId atIndex:0];
    if (recent.count > 32) [recent removeLastObject];
  } else if (UserId(presetId) && index != NSNotFound) {
    NSDictionary* entry = entries[index];
    if ([action isEqualToString:@"delete"]) {
      [entries removeObjectAtIndex:index];
      [value[@"favorites"] removeObject:presetId];
      [value[@"recent"] removeObject:presetId];
    } else if ([action isEqualToString:@"rename"] && (name = PresetName(name))) {
      entries[index] = @{@"id":presetId, @"name":name, @"values":entry[@"values"]};
    } else if ([action isEqualToString:@"overwrite"] && patch) {
      entries[index] = @{@"id":presetId, @"name":entry[@"name"], @"values":PresetValues(*patch)};
      result = presetId;
    } else return nil;
  } else return nil;

  NSData* next = [NSJSONSerialization dataWithJSONObject:value options:0 error:nullptr];
  if (!next || next.length > maxBankBytes) return nil;
  if (hadPrimary && ![oldData writeToURL:backup options:NSDataWritingAtomic error:nullptr]) return nil;
  if (![next writeToURL:primary options:NSDataWritingAtomic error:nullptr]) return nil;
  if (!hadPrimary && !previous) [next writeToURL:backup options:NSDataWritingAtomic error:nullptr];
  return @{@"bank": value, @"saved": result ?: @""};
}
} // namespace juno
