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
    auto* primary = [root URLByAppendingPathComponent:@"bank.json"];
    Patch patch;
    assert(patch.set(cutoff, 44) && patch.set(brilliance, 12));
    assert(!bank.edit(@"rename", @"factory.soft-focus", @"Another name", nullptr));
    assert(!bank.edit(@"overwrite", @"factory.soft-focus", nil, &patch));
    assert(!bank.edit(@"delete", @"factory.soft-focus", nil, nullptr));
    assert(!bank.edit(@"save", nil, @"  ", &patch));

    auto* result = bank.edit(@"save", nil, @"  Night <Glass>  ", &patch);
    NSString* stableId = result[@"saved"];
    assert([stableId hasPrefix:@"user."]);
    PresetBank reopened(root);
    auto* entry = [reopened.read()[@"user"] firstObject];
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

    auto* original = PresetBank(root).read()[@"user"];
    NSData* legacy = [NSJSONSerialization dataWithJSONObject:@{@"version":@1, @"user":original}
                                                     options:0 error:nullptr];
    assert([legacy writeToURL:primary options:NSDataWritingAtomic error:nullptr]);
    assert([PresetBank(root).read()[@"user"] count] == 3);
    assert(bank.edit(@"favorite", @"factory.soft-focus", nil, nullptr));
    assert([PresetBank(root).read()[@"version"] isEqual:@2]);

    assert([@"{\"version\":99,\"user\":[]}" writeToURL:primary atomically:YES
                                                 encoding:NSUTF8StringEncoding error:nullptr]);
    assert(!bank.edit(@"save", nil, @"Future", &patch));
    assert([[NSString stringWithContentsOfURL:primary encoding:NSUTF8StringEncoding error:nullptr]
            containsString:@"99"]);

    [[NSFileManager defaultManager] removeItemAtURL:root error:nullptr];
    std::puts("Preset bank passed persistence, concurrent saves, migration, recovery and session restore.");
  }
}
