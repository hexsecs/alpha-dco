#include "ToneSysEx.h"
#include "import-bank.h"
#include <cstdio>
#include <cstring>

namespace {
uint8_t input[juno::sysex::maxFileBytes];
constexpr unsigned maxBanks = (juno::sysex::maxTones + IMPORT_TONES - 1) / IMPORT_TONES;
ImportedBank output[maxBanks];
}

extern "C" uint8_t* bank_input() { return input; }
extern "C" ImportedBank* bank_output() { return output; }
extern "C" int bank_size() { return sizeof(ImportedBank); }
// Returns the number of banks of up to 64 tones written to the output, or an error.
extern "C" int decode_bank(unsigned size) {
    std::vector<juno::sysex::Tone> tones;
    const auto status = juno::sysex::decode(input, size, tones);
    using juno::sysex::ReadResult;
    if (status == ReadResult::NoTones)
        return -1;
    if (status == ReadResult::TooLarge)
        return -3;
    if (status != ReadResult::Ok)
        return -2;
    std::memset(output, 0, sizeof output);
    for (unsigned i = 0; i < tones.size(); i++) {
        auto& bank = output[i / IMPORT_TONES];
        std::memcpy(bank.magic, "ADB1", 4);
        auto& entry = bank.tones[bank.count++];
        const auto& tone = tones[i];
        if (tone.name.empty())
            std::snprintf(entry.name, sizeof entry.name, "Tone %u", i + 1);
        else
            std::memcpy(entry.name, tone.name.data(), tone.name.size());
        for (unsigned j = 0; j < IMPORT_PARAMS; j++)
            entry.params[j] = tone.patch.get(j);
    }
    return (tones.size() + IMPORT_TONES - 1) / IMPORT_TONES;
}
