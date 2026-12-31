// Generate C data from the same programs and calibration curves as the iOS target.
#include "Envelope.h"
#include "SignalPath.h"
#include "factory.h"
#include <cstdio>
using namespace juno;
template <class Function> void table(const char *name, Function f) {
    std::printf("static const float %s[128]={", name);
    for (int i = 0; i < 128; i++)
        std::printf("%.8ef,", f(i));
    std::puts("};");
}
int main() {
    // The FM-1 stores its tuning separately and has no patch volume, key shift or detune.
    constexpr size_t count = untunedParameterCount;
    static_assert(count == 43 && std::size(factoryPrograms) == 64);
    std::puts("static const char *const names[]={");
    for (auto &p : factoryPrograms)
        std::printf("\"%s\",", p.name);
    std::puts("};\nstatic const int8_t factory[][43]={");
    for (auto &p : factoryPrograms) {
        std::printf("{");
        for (auto v : p.values)
            std::printf("%d,", v);
        for (size_t i = p.values.size(); i < count; ++i)
            std::printf("%d,", parameters[i].initial);
        std::puts("},");
    }
    std::puts("};\nstatic const int8_t limits[]={");
    for (size_t i = 0; i < count; ++i)
        std::printf("%d,", parameters[i].maximum);
    std::puts("};");
    table("attackSec", [](int i) { return envelopeTimeSeconds(i); });
    table("breakSec", [](int i) { return envelopeTimeSeconds(i, EnvelopeTime::Break); });
    table("decaySec", [](int i) { return envelopeTimeSeconds(i, EnvelopeTime::Decay); });
    table("releaseSec", [](int i) { return envelopeTimeSeconds(i, EnvelopeTime::Release); });
    table("lfoHz", lfoRateHz);
    table("delaySec", lfoDelayTimeSeconds);
    table("chorusHz", chorusRateHz);
    table("pitchDepth", dcoEnvelopeSemitones);
    table("cutoffHz", filterCutoffHz);
    table("filterG", [](int i) { return std::tan(pi * std::min(.45, filterCutoffHz(i) / 44100)); });
    table("damp1", [](int i) { return filterResonance(i).firstDamping; });
    table("damp2", [](int i) { return filterResonance(i).secondDamping; });
    table("filterGain", [](int i) { return filterResonance(i).gain; });
}
