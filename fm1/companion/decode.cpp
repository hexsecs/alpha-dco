#include "ToneSysEx.h"
#include "import-bank.h"
#include <cstdio>
#include <cstring>

namespace {
uint8_t input[juno::sysex::maxFileBytes];
ImportedBank output;
}

extern "C" uint8_t* bank_input() { return input; }
extern "C" ImportedBank* bank_output() { return &output; }
extern "C" int decode_bank(unsigned size) {
    std::vector<juno::sysex::Tone> tones;
    const auto status = juno::sysex::decode(input, size, tones);
    using juno::sysex::ReadResult;
    if (status == ReadResult::NoTones)
        return -1;
    if (status != ReadResult::Ok)
        return -2;
    if (tones.size() > IMPORT_TONES)
        return -3;
    output = {};
    std::memcpy(output.magic, "ADB1", 4);
    output.count = tones.size();
    for (unsigned i = 0; i < tones.size(); i++) {
        auto& entry = output.tones[i];
        const auto& tone = tones[i];
        if (tone.name.empty())
            std::snprintf(entry.name, sizeof entry.name, "Tone %u", i + 1);
        else
            std::memcpy(entry.name, tone.name.data(), tone.name.size());
        for (unsigned j = 0; j < IMPORT_PARAMS; j++)
            entry.params[j] = tone.patch.get(j);
    }
    return sizeof output;
}
