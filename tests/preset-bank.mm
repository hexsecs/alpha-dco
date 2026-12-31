#import <Foundation/Foundation.h>
#include "../ios/PresetBank.h"

#include <cassert>
#include <cstdio>
#include <thread>

using namespace juno;

int main() {
  @autoreleasepool {
    auto* root = [[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES]
      URLByAppendingPathComponent:NSUUID.UUID.UUIDString isDirectory:YES];
    PresetBank bank(root);
    const auto factoryA = bank.program("", 65);
    const auto factoryB = bank.program("", 72);
    assert(factoryA && factoryA->id == "factory.sub-transit" && factoryA->patch.get(cutoff) == 44);
    assert(factoryB && factoryB->id == "factory.night-bus" && factoryB->patch.get(cutoff) == 73);
    const auto lastFactory = bank.program("", 127);
    assert(lastFactory && lastFactory->id == "factory.turbine");
    assert(!bank.program("", 0) && !bank.program("", 63) && !bank.program("", 128));
    auto* primary = [root URLByAppendingPathComponent:@"bank.json"];
    Patch patch;
    assert(patch.set(cutoff, 44) && patch.set(brilliance, 12) && patch.set(glide, 61));
    Patch legacyPatch;
    assert(ReadPresetValues([PresetValues(patch) subarrayWithRange:NSMakeRange(0, legacyParameterCount)],
                            legacyPatch));
    assert(legacyPatch.get(glide) == 0 && legacyPatch.get(cutoff) == 44);
    assert(!bank.edit(@"rename", @"factory.soft-focus", @"Another name", nullptr));
    assert(!bank.edit(@"overwrite", @"factory.soft-focus", nil, &patch));
    assert(!bank.edit(@"delete", @"factory.soft-focus", nil, nullptr));
    assert(!bank.edit(@"save", nil, @"  ", &patch));

    auto* result = bank.edit(@"save", nil, @"  Night <Glass>  ", &patch);
    NSString* stableId = result[@"saved"];
    assert([stableId hasPrefix:@"user."]);
    const auto personal = bank.program("", 0);
    assert(personal && personal->id == stableId.UTF8String && !bank.program("", 1));
    PresetBank reopened(root);
    NSDictionary* entry = [reopened.read()[@"user"] firstObject];
    assert([entry[@"name"] isEqual:@"Night <Glass>"] && [entry[@"id"] isEqual:stableId]);
    Patch readBack;
    assert(ReadPresetValues(entry[@"values"], readBack) && readBack == patch);

    assert(bank.edit(@"favorite", stableId, nil, nullptr));
    assert(bank.edit(@"favorite", @"factory.soft-focus", nil, nullptr));
    assert([reopened.read()[@"favorites"] count] == 2);
    assert(bank.edit(@"recent", stableId, nil, nullptr));
    assert([reopened.read()[@"recent"] containsObject:stableId]);

    PresetSession session;
    session.id = stableId.UTF8String;
    session.name = "Night <Glass>";
    session.baseline = patch;
    session.patch = patch;
    assert(session.patch.set(cutoff, 91));
    const auto state = session.save();

    assert(bank.edit(@"rename", stableId, @"New title", nullptr));
    assert(patch.set(cutoff, 73));
    assert(bank.edit(@"overwrite", stableId, nil, &patch));
    entry = [reopened.read()[@"user"] firstObject];
    assert([entry[@"name"] isEqual:@"New title"] && [entry[@"id"] isEqual:stableId]);
    assert(ReadPresetValues(entry[@"values"], readBack) && readBack == patch);
    assert(bank.edit(@"delete", stableId, nil, nullptr));
    assert([reopened.read()[@"user"] count] == 0);
    assert([reopened.read()[@"favorites"] count] == 1);
    assert([reopened.read()[@"recent"] count] == 0);

    PresetSession restored;
    assert(restored.restore(state.data(), state.size()));
    assert(restored.id == session.id && restored.name == session.name);
    assert(restored.patch.get(cutoff) == 91 && restored.baseline.get(cutoff) == 44);
    assert(restored.patch.get(brilliance) == 12);

    // Concurrent instance writes are serialized. A fresh reader sees both.
    std::thread first([&]{ @autoreleasepool { assert(bank.edit(@"save", nil, @"One", &patch)); } });
    std::thread second([&]{ @autoreleasepool { assert(reopened.edit(@"save", nil, @"Two", &patch)); } });
    first.join();
    second.join();
    assert([PresetBank(root).read()[@"user"] count] == 2);
    // Preserve both saved tones in a recovery generation.
    assert(bank.edit(@"favorite", @"factory.soft-focus", nil, nullptr));
    assert([@"{broken" writeToURL:primary atomically:YES encoding:NSUTF8StringEncoding error:nullptr]);
    assert([PresetBank(root).read()[@"user"] count] == 2);
    assert(bank.edit(@"save", nil, @"Recovered", &patch));
    assert([PresetBank(root).read()[@"user"] count] == 3);

    NSArray* original = PresetBank(root).read()[@"user"];
    NSData* legacy = [NSJSONSerialization dataWithJSONObject:@{@"version":@1, @"user":original}
                                                     options:0 error:nullptr];
    assert([legacy writeToURL:primary options:NSDataWritingAtomic error:nullptr]);
    assert([PresetBank(root).read()[@"user"] count] == 3);
    assert(bank.edit(@"favorite", @"factory.soft-focus", nil, nullptr));
    assert([PresetBank(root).read()[@"version"] isEqual:@4]);

    // A v2 library retains its stable IDs and preferences when grouped.
    NSString* existingId = original[0][@"id"];
    legacy = [NSJSONSerialization dataWithJSONObject:@{
      @"version":@2, @"user":original,
      @"favorites":@[@"factory.soft-focus", existingId], @"recent":@[existingId]
    } options:0 error:nullptr];
    assert([legacy writeToURL:primary options:NSDataWritingAtomic error:nullptr]);
    assert([reopened.read()[@"user"][0][@"bank"] isEqual:@"existing"]);
    assert([reopened.read()[@"recent"] isEqual:@[existingId]]);

    std::vector<sysex::Tone> tones{{"One", patch}, {"Two", patch}};
    result = bank.importTones(tones, @"Factory A");
    NSString* importedId = result[@"saved"];
    const auto program = reopened.program(importedId.UTF8String, 1);
    assert(program && program->name == "Two" && program->patch.get(cutoff) == 73);
    assert(!reopened.program(importedId.UTF8String, 2));
    const auto presetFromMemory = reopened.program(importedId.UTF8String, 65);
    assert(presetFromMemory && presetFromMemory->id == "factory.sub-transit");
    NSArray* folders = result[@"bank"][@"banks"];
    NSString* folder = folders[0][@"id"];
    assert([folders[0][@"name"] isEqual:@"Factory A"]);
    assert([result[@"bank"][@"user"][3][@"bank"] isEqual:folder]);
    assert([result[@"bank"][@"user"][4][@"bank"] isEqual:folder]);
    assert(bank.edit(@"rename-bank", folder, @"Hardware", nullptr));
    assert(bank.edit(@"overwrite", importedId, nil, &patch));
    NSData* beforeDuplicate = [NSData dataWithContentsOfURL:primary];
    result = bank.importTones(tones, @"renamed-copy");
    assert([result[@"duplicate"] boolValue] && [result[@"saved"] isEqual:importedId]);
    assert([result[@"bank"][@"banks"][0][@"name"] isEqual:@"Hardware"]);
    assert([[NSData dataWithContentsOfURL:primary] isEqual:beforeDuplicate]);

    tones[1].patch.set(cutoff, 17);
    result = bank.importTones(tones, @"Factory A");
    assert(result && !result[@"duplicate"] && [result[@"bank"][@"banks"] count] == 2);
    assert([result[@"bank"][@"user"] count] == 7);
    assert(!bank.edit(@"delete-many", nil, nil, nullptr, @[existingId, @"factory.soft-focus"]));
    assert(!bank.edit(@"delete-many", nil, nil, nullptr, @[existingId, stableId]));
    assert([reopened.read()[@"user"] count] == 7);
    NSArray* allIds = [reopened.read()[@"user"] valueForKey:@"id"];
    assert(bank.edit(@"delete-many", nil, nil, nullptr, allIds));
    assert([reopened.read()[@"user"] count] == 0 && [reopened.read()[@"banks"] count] == 0);
    assert([reopened.read()[@"favorites"] isEqual:@[@"factory.soft-focus"]]);
    assert([reopened.read()[@"recent"] count] == 0);
    assert(bank.importTones(tones, @"Factory A"));

    // Files with more than 64 tones become banks of 64, each reachable by Program Change.
    std::vector<sysex::Tone> large(130, {"Many", patch});
    for (size_t i = 0; i < large.size(); ++i) assert(large[i].patch.set(resonance, int(i % 128)));
    large[129].name = "Final";
    result = bank.importTones(large, @"A bank name that takes up all forty places");
    assert([result[@"imported"][@"tones"] isEqual:@130] && [result[@"imported"][@"banks"] isEqual:@3]);
    folders = result[@"bank"][@"banks"];
    const auto added = folders.count;
    assert([folders[added - 3][@"name"] isEqual:@"Imported SysEx 1"]);
    assert([folders[added - 1][@"name"] isEqual:@"Imported SysEx 3"]);
    NSDictionary* lastTone = [result[@"bank"][@"user"] lastObject];
    assert([lastTone[@"bank"] isEqual:folders[added - 1][@"id"]]);
    assert(reopened.program([lastTone[@"id"] UTF8String], 1)->name == "Final");
    assert(!reopened.program([lastTone[@"id"] UTF8String], 2));
    assert(reopened.program([result[@"saved"] UTF8String], 63)->patch.get(resonance) == 63);
    assert([bank.importTones(large, @"Again")[@"duplicate"] boolValue]);
    // Only the part that is missing comes back.
    NSArray* finalPair = [[result[@"bank"][@"user"] valueForKey:@"id"] subarrayWithRange:
      NSMakeRange([result[@"bank"][@"user"] count] - 2, 2)];
    assert(bank.edit(@"delete-many", nil, nil, nullptr, finalPair));
    result = bank.importTones(large, @"0123456789012345678901234567890123456789");
    assert(!result[@"duplicate"] && [result[@"bank"][@"banks"] count] == added);
    assert([result[@"imported"][@"tones"] isEqual:@2]);
    assert([[result[@"bank"][@"banks"] lastObject][@"name"] isEqual:@"01234567890123456789012345678901234567 3"]);

    // An MKS-50 patch keeps its settings and chord through a rename and a fresh read.
    sysex::Tone memory{"Stab", patch};
    memory.performance = true;
    assert(memory.patch.set(glide, 40) && memory.patch.set(keyShift, -12));
    for (int note : {60, 63, 67}) memory.chord.add(note);
    result = bank.importTones({memory}, @"Patches");
    NSString* patchId = result[@"saved"];
    assert(bank.edit(@"rename", patchId, @"Rave Stab", nullptr));
    const auto recalled = PresetBank(root).program(patchId.UTF8String, 0);
    assert(recalled && recalled->performance && recalled->chord.state() == ChordMemory::On && recalled->chord.count == 3);
    assert(recalled->patch.get(glide) == 40 && recalled->patch.get(keyShift) == -12);
    memory.chord = {};
    assert(![bank.importTones({memory}, @"Patches")[@"duplicate"] boolValue]);
    memory.performance = false;
    result = bank.importTones({memory}, @"Tone");
    assert(!bank.program([result[@"saved"] UTF8String], 0)->performance);

    assert([@"{\"version\":99,\"user\":[]}" writeToURL:primary atomically:YES
                                                 encoding:NSUTF8StringEncoding error:nullptr]);
    assert(!bank.edit(@"save", nil, @"Future", &patch));
    assert([[NSString stringWithContentsOfURL:primary encoding:NSUTF8StringEncoding error:nullptr]
            containsString:@"99"]);

    [[NSFileManager defaultManager] removeItemAtURL:root error:nullptr];
    std::puts("Preset bank passed persistence, concurrent saves, migration, recovery and session restore.");
  }
}
