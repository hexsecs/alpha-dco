#import "PresetBank.h"
#include "FactoryPrograms.h"

#import <CommonCrypto/CommonDigest.h>

#include <algorithm>
#include <cmath>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace juno {
namespace {
constexpr NSUInteger bankVersion = 4; // 4 added patch settings. Older apps leave the file alone.
constexpr NSUInteger maxPresets = 4096;
constexpr size_t tonesPerBank = 64; // One Program Change group.
constexpr NSUInteger maxBankBytes = 4 * 1024 * 1024;

bool UserId(NSString* id) {
  return [id isKindOfClass:NSString.class] && [id hasPrefix:@"user."] &&
         [[NSUUID alloc] initWithUUIDString:[id substringFromIndex:5]] != nil;
}

bool ImportedBankId(NSString* id) {
  return [id isKindOfClass:NSString.class] && [id hasPrefix:@"bank."] &&
         [[NSUUID alloc] initWithUUIDString:[id substringFromIndex:5]] != nil;
}

NSString* SourceSignature(const std::vector<sysex::Tone>& tones) {
  std::vector<uint8_t> canonical;
  canonical.reserve(tones.size() * sizeof(sysex::Apr));
  for (const auto& tone : tones) {
    const auto bytes = sysex::encode(tone);
    canonical.insert(canonical.end(), bytes.begin(), bytes.end());
    if (!tone.performance) continue;
    for (size_t id = glide; id < parameters.size(); ++id)
      canonical.push_back(uint8_t(tone.patch.get(id) - parameters[id].minimum));
    canonical.insert(canonical.end(), tone.chord.notes.begin(), tone.chord.notes.end());
  }
  unsigned char digest[CC_SHA256_DIGEST_LENGTH];
  CC_SHA256(canonical.data(), static_cast<CC_LONG>(canonical.size()), digest);
  NSMutableString* signature = [NSMutableString stringWithCapacity:sizeof(digest) * 2];
  for (auto byte : digest) [signature appendFormat:@"%02x", static_cast<unsigned>(byte)];
  return signature;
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

NSString* NumberedBankName(NSString* name, size_t number) {
  NSString* suffix = [NSString stringWithFormat:@" %zu", number];
  const NSUInteger room = 40 - suffix.length;
  if (name.length > room)
    name = [name substringToIndex:[name rangeOfComposedCharacterSequenceAtIndex:room].location];
  return [[name stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet] stringByAppendingString:suffix];
}

NSArray* ChordNotes(const ChordMemory& chord) {
  NSMutableArray* notes = [NSMutableArray array];
  for (unsigned i = 0; i < chord.count; ++i) [notes addObject:@(chord.notes[i])];
  return notes;
}

NSMutableDictionary* EmptyBank() {
  return [@{@"version": @(bankVersion), @"user": [NSMutableArray array],
            @"banks": [NSMutableArray array], @"favorites": [NSMutableArray array], @"recent": [NSMutableArray array]} mutableCopy];
}

NSMutableDictionary* Decode(NSData* data) {
  if (!data || data.length > maxBankBytes) return nil;
  id raw = [NSJSONSerialization JSONObjectWithData:data options:0 error:nullptr];
  if (![raw isKindOfClass:NSDictionary.class]) return nil;
  NSDictionary* doc = raw;
  if (![@[@1, @2, @3, @(bankVersion)] containsObject:doc[@"version"] ?: @0]) return nil;
  const NSUInteger version = [doc[@"version"] unsignedIntegerValue];
  constexpr NSUInteger firstWithBanks = 3;
  if (![doc[@"user"] isKindOfClass:NSArray.class] || [doc[@"user"] count] > maxPresets) return nil;

  NSMutableDictionary* value = EmptyBank();
  NSMutableSet* bankIds = [NSMutableSet setWithArray:@[@"existing", @"personal"]];
  if (version >= firstWithBanks) {
    if (![doc[@"banks"] isKindOfClass:NSArray.class] || [doc[@"banks"] count] > maxPresets) return nil;
    auto* hexOnly = [[NSCharacterSet characterSetWithCharactersInString:@"0123456789abcdef"] invertedSet];
    for (id row in doc[@"banks"]) {
      if (![row isKindOfClass:NSDictionary.class]) return nil;
      NSString* key = row[@"id"];
      NSString* name = PresetName(row[@"name"]);
      NSString* signature = row[@"sourceSignature"];
      if (!ImportedBankId(key) || [bankIds containsObject:key] || !name ||
          ![signature isKindOfClass:NSString.class] || signature.length != CC_SHA256_DIGEST_LENGTH * 2 ||
          [signature rangeOfCharacterFromSet:hexOnly].location != NSNotFound) return nil;
      [bankIds addObject:key];
      [value[@"banks"] addObject:@{@"id":key, @"name":name, @"sourceSignature":signature}];
    }
  }
  NSMutableSet* ids = [NSMutableSet set];
  for (id row in doc[@"user"]) {
    if (![row isKindOfClass:NSDictionary.class]) return nil;
    NSString* id = row[@"id"];
    NSString* name = PresetName(row[@"name"]);
    NSString* group = version >= firstWithBanks ? row[@"bank"] : @"existing";
    Patch patch;
    if (![bankIds containsObject:group] || !UserId(id) || !name || [ids containsObject:id] || !ReadPresetValues(row[@"values"], patch))
      return nil;
    [ids addObject:id];
    NSMutableDictionary* entry = [@{@"id": id, @"name": name, @"bank": group, @"values": PresetValues(patch)} mutableCopy];
    ChordMemory chord;
    if (ReadPresetPerformance(row, chord)) {
      entry[@"performance"] = @YES;
      entry[@"chord"] = ChordNotes(chord);
    }
    [value[@"user"] addObject:entry];
  }
  // Version 1 had no preference lists. IDs never depend on factory bank order.
  if (version >= 2) {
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
  if (![values isKindOfClass:NSArray.class]) return false;
  const auto count = [values count];
  if (!supportedParameterCount(count)) return false;
  Patch next;
  for (size_t index = 0; index < count; ++index) {
    id item = [values objectAtIndex:index];
    if (![item isKindOfClass:NSNumber.class] || CFGetTypeID((__bridge CFTypeRef)item) == CFBooleanGetTypeID())
      return false;
    const double v = [item doubleValue];
    if (!std::isfinite(v) || v < parameters[index].minimum || v > parameters[index].maximum ||
        v != std::trunc(v) || !next.set(index, static_cast<int>(v))) return false;
  }
  if (count == glideOnlyParameterCount) next.set(portamento, next.get(glide) > 0);
  patch = next;
  return true;
}

bool ReadPresetPerformance(NSDictionary* row, ChordMemory& chord) {
  chord = {};
  if (![row[@"performance"] isEqual:@YES]) return false;
  NSArray* notes = row[@"chord"];
  if (![notes isKindOfClass:NSArray.class] || notes.count > ChordMemory::maxNotes) return true;
  for (id note in notes)
    if ([note isKindOfClass:NSNumber.class] && [note intValue] >= 0 && [note intValue] <= 127)
      chord.add([note intValue]);
  chord.enabled = chord.count > 0;
  return true;
}

std::optional<BankProgram> PresetBank::program(const std::string& memoryToneId, int number) const {
  if (number < 0 || number > 127) return std::nullopt;
  constexpr int presetGroupStart = 64;
  if (number < presetGroupStart) {
    NSArray* rows = read()[@"user"];
    NSString* selected = [NSString stringWithUTF8String:memoryToneId.c_str()];
    NSString* group = @"personal";
    for (NSDictionary* row in rows)
      if ([row[@"id"] isEqual:selected]) { group = row[@"bank"]; break; }
    for (NSDictionary* row in rows) {
      if (![row[@"bank"] isEqual:group] || number-- != 0) continue;
      BankProgram preset;
      if (!ReadPresetValues(row[@"values"], preset.patch)) return std::nullopt;
      preset.performance = ReadPresetPerformance(row, preset.chord);
      preset.id = [row[@"id"] UTF8String];
      preset.name = [row[@"name"] UTF8String];
      preset.baseline = preset.patch;
      return preset;
    }
    return std::nullopt;
  }
  const auto slot = static_cast<size_t>(number - presetGroupStart);
  if (slot >= std::size(factoryPrograms)) return std::nullopt;
  const auto& program = factoryPrograms[slot];
  BankProgram preset;
  preset.id = program.id;
  preset.name = program.name;
  for (size_t id = 0; id < program.values.size(); ++id)
    preset.patch.set(id, program.values[id]);
  preset.baseline = preset.patch;
  return preset;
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

NSDictionary* PresetBank::edit(NSString* action, NSString* presetId, NSString* name, const Patch* patch, id ids) const {
  return update(action, presetId, name, patch, nullptr, ids);
}

NSDictionary* PresetBank::importTones(const std::vector<sysex::Tone>& tones, NSString* name) const {
  return update(nil, nil, name, nullptr, &tones, nil);
}

NSDictionary* PresetBank::update(NSString* action, NSString* presetId, NSString* name, const Patch* patch,
                                 const std::vector<sysex::Tone>* tones, id ids) const {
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
  NSMutableArray* banks = value[@"banks"];
  NSString* result = nil;
  NSDictionary* imported = nil;
  if (tones) {
    if (tones->empty() || tones->size() > sysex::maxTones) return nil;
    const auto existing = [&](NSString* signature) -> NSString* {
      for (NSDictionary* folder in banks) {
        if (![folder[@"sourceSignature"] isEqual:signature]) continue;
        for (NSDictionary* row in entries)
          if ([row[@"bank"] isEqual:folder[@"id"]]) return row[@"id"];
      }
      return nil;
    };
    // Earlier versions kept a larger file in one bank.
    if (NSString* saved = existing(SourceSignature(*tones)))
      return @{@"bank":value, @"saved":saved, @"duplicate":@YES};
    NSString* title = PresetName(name) ?: @"Imported SysEx";
    NSString* firstExisting = nil;
    size_t addedTones = 0, addedBanks = 0;
    for (size_t start = 0; start < tones->size(); start += tonesPerBank) {
      const size_t end = std::min(tones->size(), start + tonesPerBank);
      const std::vector<sysex::Tone> part(tones->begin() + start, tones->begin() + end);
      NSString* signature = SourceSignature(part);
      if (NSString* saved = existing(signature)) {
        if (!firstExisting) firstExisting = saved;
        continue;
      }
      if (part.size() > maxPresets - entries.count) return nil;
      NSString* group = [@"bank." stringByAppendingString:NSUUID.UUID.UUIDString.lowercaseString];
      NSString* bankName = tones->size() > tonesPerBank ? NumberedBankName(title, start / tonesPerBank + 1) : title;
      [banks addObject:@{@"id":group, @"name":bankName, @"sourceSignature":signature}];
      ++addedBanks;
      addedTones += part.size();
      for (size_t i = 0; i < part.size(); ++i) {
        const auto& tone = part[i];
        NSString* toneName = PresetName([NSString stringWithUTF8String:tone.name.c_str()]);
        if (!toneName) toneName = [NSString stringWithFormat:@"Imported Tone %zu", start + i + 1];
        NSString* importedId = [@"user." stringByAppendingString:NSUUID.UUID.UUIDString.lowercaseString];
        if (!result) result = importedId;
        NSMutableDictionary* entry = [@{@"id":importedId, @"name":toneName, @"bank":group,
                                         @"values":PresetValues(tone.patch)} mutableCopy];
        if (tone.performance) {
          entry[@"performance"] = @YES;
          entry[@"chord"] = ChordNotes(tone.chord);
        }
        [entries addObject:entry];
      }
    }
    if (!result) return @{@"bank":value, @"saved":firstExisting, @"duplicate":@YES};
    imported = @{@"tones":@(addedTones), @"banks":@(addedBanks)};
  } else if ([action isEqualToString:@"save"] && patch && (name = PresetName(name)) && entries.count < maxPresets) {
    result = [@"user." stringByAppendingString:NSUUID.UUID.UUIDString.lowercaseString];
    [entries addObject:@{@"id":result, @"name":name, @"bank":@"personal", @"values":PresetValues(*patch)}];
  } else if ([action isEqualToString:@"rename-bank"] && ImportedBankId(presetId) && (name = PresetName(name))) {
    const auto bankIndex = [banks indexOfObjectPassingTest:^BOOL(NSDictionary* row, NSUInteger, BOOL*) {
      return [row[@"id"] isEqual:presetId];
    }];
    if (bankIndex == NSNotFound) return nil;
    NSMutableDictionary* folder = [banks[bankIndex] mutableCopy];
    folder[@"name"] = name;
    banks[bankIndex] = folder;
  } else if ([action isEqualToString:@"delete"] || [action isEqualToString:@"delete-many"]) {
    if ([action isEqualToString:@"delete"]) {
      if (!UserId(presetId)) return nil;
      ids = @[presetId];
    }
    if (![ids isKindOfClass:NSArray.class] || ![ids count] || [ids count] > entries.count) return nil;
    NSMutableSet* removed = [NSMutableSet set];
    for (id key in ids) {
      if (!UserId(key) || [removed containsObject:key]) return nil;
      [removed addObject:key];
    }
    NSIndexSet* matches = [entries indexesOfObjectsPassingTest:^BOOL(NSDictionary* row, NSUInteger, BOOL*) {
      return [removed containsObject:row[@"id"]];
    }];
    if (matches.count != removed.count) return nil;
    [entries removeObjectsAtIndexes:matches];
    [value[@"favorites"] removeObjectsInArray:ids];
    [value[@"recent"] removeObjectsInArray:ids];
    NSSet* remaining = [NSSet setWithArray:[entries valueForKey:@"bank"]];
    [banks removeObjectsAtIndexes:[banks indexesOfObjectsPassingTest:^BOOL(NSDictionary* row, NSUInteger, BOOL*) {
      return ![remaining containsObject:row[@"id"]];
    }]];
  } else if ([action isEqualToString:@"favorite"] && PresetId(presetId) && (!UserId(presetId) || index != NSNotFound)) {
    NSMutableArray* favorites = value[@"favorites"];
    if ([favorites containsObject:presetId]) [favorites removeObject:presetId]; else [favorites addObject:presetId];
  } else if ([action isEqualToString:@"recent"] && PresetId(presetId) && (!UserId(presetId) || index != NSNotFound)) {
    NSMutableArray* recent = value[@"recent"];
    [recent removeObject:presetId];
    [recent insertObject:presetId atIndex:0];
    if (recent.count > 32) [recent removeLastObject];
  } else if (UserId(presetId) && index != NSNotFound) {
    NSMutableDictionary* entry = [entries[index] mutableCopy];
    if ([action isEqualToString:@"rename"] && (name = PresetName(name))) {
      entry[@"name"] = name;
    } else if ([action isEqualToString:@"overwrite"] && patch) {
      entry[@"values"] = PresetValues(*patch);
      result = presetId;
    } else return nil;
    entries[index] = entry;
  } else return nil;

  NSData* next = [NSJSONSerialization dataWithJSONObject:value options:0 error:nullptr];
  if (!next || next.length > maxBankBytes) return nil;
  if (hadPrimary && ![oldData writeToURL:backup options:NSDataWritingAtomic error:nullptr]) return nil;
  if (![next writeToURL:primary options:NSDataWritingAtomic error:nullptr]) return nil;
  if (!hadPrimary && !previous) [next writeToURL:backup options:NSDataWritingAtomic error:nullptr];
  return @{@"bank": value, @"saved": result ?: @"", @"imported": imported ?: @{}};
}
} // namespace juno
