#include "engine.h"
#include "app.h"
#include "fastmath.h"
#include "tables.h"

volatile Controls control[2];
volatile unsigned published;
volatile Monitor monitor;
volatile int programRequest = -1;
typedef struct {
    float a, b;
} Pole;
typedef struct {
    int key, stage, held;
    float velocity, pos, start, env, gain, phase, age, pitch, hp, cutoff;
    Pole low[2];
} Voice;
static Voice voices[6];
static uint8_t midi[128], pressure[128], held[128], wanted[128], strength[128];
static int wheel, after, bend, channel, lastKey = -1;
static unsigned clockSample, tick, noise = 1, head, scopePos;
static float dc;
static float delay[1024], pwm, lfo, chorusPhase, volume;
static uint8_t generation;
// The UI is the only publisher. The render interrupt preempts it on the
// same core, so the published buffer stays stable until this block returns.

static unsigned order[128], serial;
static uint8_t latched[128], sustained[128], struck[128], strikes[KEYS], latchCount, midiPedal;
// Volume and expression outlast a panic, so a sound change can't jump to full level.
static uint8_t midiVolume = 127, expression = 127;
// MIDI glide settings, or -1 to follow the panel. Turning the panel control takes over again.
static int midiGlide = -1, midiPortamento = -1, panelGlide, panelPortamento, glides;
static float tuning = 440.f / 44100;
#if PLAT_SMK37
// The wheels on the panel join the ones coming in over MIDI.
static int panelWheel, panelBend;
static uint8_t unlatch;
#define MOD_WHEEL (wheel > panelWheel ? wheel : panelWheel)
#define PITCH_BEND bound(bend + panelBend, -8192, 8191)
#else
#define MOD_WHEEL wheel
#define PITCH_BEND bend
#endif
void app_panic(void) {
    for (int i = 0; i < 128; i++)
        order[i] = 0;
    for (int i = 0; i < 6; i++)
        voices[i] = (Voice){0};
    for (int i = 0; i < 128; i++)
        midi[i] = held[i] = pressure[i] = 0;
    for (int i = 0; i < 1024; i++)
        delay[i] = 0;
    for (int i = 0; i < 128; i++)
        latched[i] = sustained[i] = struck[i] = 0;
    latchCount = midiPedal = 0;
    wheel = after = bend = clockSample = tick = volume = dc = 0;
    lastKey = -1;
}

static void receive(int ch) {
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        int status = (pkt >> 8) & 255, key = (pkt >> 16) & 127, val = (pkt >> 24) & 127;
        if (ch && (status & 15) != ch - 1)
            continue;
        switch (status & 240) {
        case 128:
        case 144:
            midi[key] = (status & 240) == 144 ? val : 0;
            pressure[key] = 0;
            struck[key] |= midi[key] != 0;
            break;
        case 160:
            pressure[key] = val;
            break;
        case 176:
            if (key == 1)
                wheel = val;
            if (key == 5)
                midiGlide = val;
            if (key == 7)
                midiVolume = val;
            if (key == 11)
                expression = val;
            if (key == 64)
                midiPedal = val >= 64;
            if (key == 65)
                midiPortamento = val >= 64;
            if (key == 120 || key == 123)
                app_panic();
            if (key == 121) {
                wheel = after = bend = midiPedal = 0;
                expression = 127;
                midiGlide = midiPortamento = -1;
                for (int i = 0; i < 128; i++)
                    pressure[i] = 0;
            }
            break;
        case 192:
            programRequest = key;
            break;
        case 208:
            after = key;
            break;
        case 224:
            bend = val * 128 + key - 8192;
            break;
        }
    }
}

static void trigger(int k, int mono) {
    Voice *v = voices;
    if (!mono) {
        for (int i = 0; i < 6; i++) {
            Voice *candidate = voices + i;
            if (!candidate->stage) {
                v = candidate;
                break;
            }
            if (candidate->held < v->held || (candidate->held == v->held && candidate->age > v->age))
                v = candidate;
        }
    }
    *v = (Voice){.velocity = wanted[k] / 127.f,
                 .stage = 1,
                 .key = k,
                 .held = 1,
                 .pitch = glides && lastKey >= 0 ? lastKey : k};
    lastKey = k;
}

static void readStrikes(const volatile Controls *c) {
    for (int j = 0; j < KEYS; j++) {
        int k = FIRST_KEY + j + c->sound.p[OCTAVE] * 12 + c->sound.p[TRANSPOSE];
        if (strikes[j] != c->strike[j] && k >= 0 && k < 128)
            struck[k] = 1;
        strikes[j] = c->strike[j];
    }
}
// The arpeggiator keeps the last notes held while latched or while the pedal is down.
static void latchKeys(int on) {
    int count = 0;
    for (int k = 0; k < 128; k++)
        count += wanted[k] != 0;
    for (int k = 0; k < 128; k++) {
        if (!on || (count && !latchCount))
            latched[k] = 0;
        if (wanted[k])
            latched[k] = wanted[k];
        if (on)
            wanted[k] = latched[k];
    }
    latchCount = count;
}
// The pedal holds the notes played by hand, chords included. Sequencer steps keep their own length.
static void sustain(int on, int step, const volatile Sound *s) {
    for (int k = 0; k < 128; k++) {
        int sequenced = k == step;
        for (int i = 1; step > 0 && s->p[CHORD] && i < s->count; i++)
            sequenced |= k == step + s->interval[i];
        if (!on)
            sustained[k] = 0;
        else if (!sequenced) {
            if (wanted[k])
                sustained[k] = wanted[k];
            else
                wanted[k] = sustained[k];
        }
    }
}
// End a held note that was struck again, so trigger() starts it from the attack.
static void restrike(int arpeggio) {
    for (int k = 0; k < 128; k++) {
        if (struck[k] && !arpeggio && wanted[k] && held[k]) {
            for (int i = 0; i < 6; i++) {
                Voice *v = voices + i;
                if (v->held && v->key == k) {
                    v->stage = 5;
                    v->pos = 0;
                    v->start = v->env;
                    v->held = 0;
                }
            }
            held[k] = 0;
            order[k] = 0;
        }
        struck[k] = 0;
    }
}

static void keyboard(const volatile Controls *c, unsigned n) {
    const volatile Sound *s = &c->sound;
    const volatile int8_t *p = s->p;
    uint8_t keys[128];
    int count = 0, mono = -1;
    for (int k = 0; k < 128; k++) {
        int j = k - FIRST_KEY - p[OCTAVE] * 12 - p[TRANSPOSE];
        int local = j >= 0 && j < KEYS && c->velocity[j];
        wanted[k] = local ? c->velocity[j] : midi[k];
        strength[k] = local ? c->pressure[j] : pressure[k];
    }
    int pedal = midiPedal, playing = -1, latch = 0;
    readStrikes(c);
#if PLAT_SMK37
    pedal |= c->pedal;
    latch = c->latch;
    if (unlatch != c->unlatch) {
        unlatch = c->unlatch;
        for (int k = 0; k < 128; k++)
            latched[k] = 0;
    }
#endif
    latchKeys(c->arp && (latch || pedal));
    for (int k = 0; k < 128; k++)
        if (wanted[k])
            keys[count++] = k;
    unsigned period = 44100u * 60u / ((unsigned)p[TEMPO] * (1u << p[SPEED]));
    if (c->play || (c->arp && count)) {
        if (clockSample >= period) {
            clockSample %= period;
            tick++;
        }
        int open = clockSample < period * p[GATE] / 100u;
        if (c->arp && count) {
            int index = tick % (count * p[ARP_OCT]);
            if (p[DIRECTION])
                index = count * p[ARP_OCT] - 1 - index;
            int key = keys[index % count], velocity = wanted[key];
            for (int i = 0; i < count; i++)
                wanted[keys[i]] = 0;
            if (open)
                wanted[bound(key + 12 * (index / count), 0, 127)] = velocity;
        }
        monitor.step = tick % p[LENGTH];
        int step = s->sequence[monitor.step];
        if (c->play && open && step)
            wanted[step] = 105;
        if (c->play)
            playing = step;
        clockSample += n;
    } else
        clockSample = tick = 0;
    if (p[CHORD] && count && !c->arp && !p[MONO]) {
        int root = keys[0];
        for (int i = 0; i < s->count; i++) {
            int k = root + s->interval[i];
            if (k < 128) {
                wanted[k] = wanted[root];
                struck[k] |= struck[root];
            }
        }
    }
    sustain(pedal && !c->arp, playing, s);
    if (p[MONO]) {
        for (int k = 0; k < 128; k++) {
            if (!wanted[k])
                order[k] = 0;
            else {
                // A key struck again under the pedal is the newest note, though it never left.
                if (!order[k] || struck[k])
                    order[k] = ++serial;
                if (mono < 0 || order[k] > order[mono])
                    mono = k;
            }
        }
        for (int k = 0; k < 128; k++)
            if (k != mono)
                wanted[k] = 0;
    }
    restrike(c->arp);
    for (int i = 0; i < 6; i++) {
        Voice *v = voices + i;
        if (v->held && !wanted[v->key]) {
            v->stage = 5;
            v->pos = 0;
            v->start = v->env;
            v->held = 0;
        }
    }
    for (int k = 0; k < 128; k++) {
        if (wanted[k] && !held[k])
            trigger(k, p[MONO]);
        held[k] = wanted[k];
    }
}

// The SDK software exp2 fallback shifts a signed exponent. Keep its input positive.
static float ratio(float x) { return x < 0 ? 1.f / fm_exp2f(-x) : fm_exp2f(x); }
static float wrap(float phase) { return phase >= 1 ? phase - 1 : phase; }
static float tri(float phase) { return 4 * fm_fabsf(phase - .5f) - 1; }
static float wave(float sub, float width, const int8_t *p) {
    float x = sub * (p[5] >= 4 ? 4 : 2);
    x -= (int)x;
    int slot = (int)(x * 8);
    float saw = 2 * x - 1;
    switch (p[4]) {
    case 0:
        saw = 0;
        break;
    case 2:
    case 3:
        if (x * 2 - (int)(x * 2) < (p[4] == 2 ? .5f : width))
            saw = 0;
        break;
    case 4:
    case 5:
        if (x * 8 - slot < .5f || (p[4] == 5 && !(slot & 2)))
            saw = 0;
        break;
    }
    float threshold = p[3] == 1 ? .5f : p[3] == 2 ? .75f : width;
    if (p[3])
        saw += 2 * ((x >= threshold) - (1 - threshold));
    int bit = (int)(sub * 16);
    static const unsigned mask[] = {0xff00, 0xf000, 0xcc00, 0xaa00, 0xf00f, 0xf000};
    noise = noise * 1664525u + 1013904223u;
    return saw + .25f * p[7] * ((mask[p[5]] >> bit & 1) ? 1 : -1) +
           .21f * p[8] * ((int32_t)noise / 2147483648.f);
}
static float lowpass(Pole *q, float x, float g, float damping) {
    float b = (q->a + g * (x - q->b)) / (1 + g * (g + damping));
    float y = q->b + g * b;
    q->a = 2 * b - q->a;
    q->b = 2 * y - q->b;
    return y;
}
static void renderVoice(Voice *v, const int8_t *p, float *out, int n, float mod, float width) {
    const float dt = n / 44100.f;
    int k = v->key, r = p[17], stage = v->stage;
    float velocity = v->velocity;
    if (stage != 4) {
        float seconds = stage == 1   ? attackSec[p[26]]
                        : stage == 2 ? breakSec[p[28]]
                        : stage == 3 ? decaySec[p[30]]
                                     : releaseSec[p[32]];
        float target = stage == 5 ? 0 : p[25 + stage * 2] / 127.f;
        v->pos = fm_minf(1, v->pos + dt * ratio((k - 60) * p[33] / 1524.f - p[37] / 16.f) /
                                         fm_maxf(.0001f, seconds));
        v->env = v->start + (target - v->start) * v->pos;
        if (v->pos >= 1 && stage != 5) {
            v->stage++;
            v->pos = 0;
            v->start = target;
        }
    }
    float pressureValue = fm_maxf(after, strength[k]) / 127.f;
    float amp = (p[2] & 1 ? v->held : v->env) * (p[2] & 2 ? velocity : 1) *
                fm_minf(1, (p[22] + .5f * p[23] * pressureValue) / 127.f);
    float delayed = mod * fm_clampf(8 * (v->age - delaySec[p[25]]), 0, 1);
    float depth = bound(p[11] + p[39], 0, 127) / 127.f;
    float pitch = pitchDepth[p[12]] * v->env * (p[0] & 1 ? -1 : 1) * (p[0] & 2 ? velocity : 1) +
                  depth * (.8f + 3.2f * depth) * delayed + 4 * MOD_WHEEL * p[42] * mod / 16129.f +
                  2 * p[13] * pressureValue / 127.f + PITCH_BEND * p[35] / 8192.f;
    float glideTime = .005f * fm_exp2f(p[40] / 13.f);
    v->pitch += (k - v->pitch) * (p[41] ? fm_minf(1, dt / glideTime) : 1);
    float step = fm_minf(.45f, tuning * ratio((v->pitch - 69 + pitch) / 12 + 1 - p[6])) *
                 (p[5] >= 4 ? .25f : .5f);
    float env = p[1] == 3 ? velocity : v->env * (p[1] == 1 ? -1 : p[1] == 2 ? velocity : 1);
    float cutoff = p[16] + p[36] + .965f * p[19] * env + .378f * p[21] * pressureValue +
                   .252f * bound(p[18] + p[39], 0, 127) * delayed + .9f * (k - 60) * p[20] / 127;
    v->cutoff += (cutoff - v->cutoff) * (v->age == 0 ? 1 : .22f);
    float g = filterG[bound((int)v->cutoff, 0, 127)];
    v->age += dt;
    float change = (amp - v->gain) / n;
    for (int i = 0; i < n; i++) {
        v->phase = wrap(v->phase + step);
        float x = wave(v->phase, width, p);
        v->hp += (x - v->hp) * (p[9] == 3 ? .108f : .028f);
        x -= v->hp * (p[9] == 0 ? -.5f : p[9] == 1 ? 0 : 1);
        x = lowpass(v->low, x, g, damp1[r]);
        v->gain += change;
        out[i] += lowpass(v->low + 1, x, g, damp2[r]) * filterGain[r] * v->gain;
    }
    if (stage == 5 && amp == 0)
        v->stage = 0;
}
void app_render(int32_t *lr, uint32_t n, uint32_t master) {
    const volatile Controls *c = control + published;
    int8_t p[NP];
    for (int i = 0; i < NP; i++)
        p[i] = c->sound.p[i];
    if (c->reset != generation || channel != p[CHANNEL]) {
        app_panic();
        generation = c->reset;
        channel = p[CHANNEL];
    }
    receive(channel);
    if (panelGlide != p[40])
        midiGlide = -1;
    if (panelPortamento != p[41])
        midiPortamento = -1;
    panelGlide = p[40];
    panelPortamento = p[41];
    if (midiGlide >= 0)
        p[40] = midiGlide;
    if (midiPortamento >= 0)
        p[41] = midiPortamento;
    glides = p[41];
    tuning = (440 + .2f * c->tune) / 44100;
    float level = midiVolume * expression / 16129.f;
    level *= level * master / 4096.f;
#if PLAT_SMK37
    panelWheel = c->wheel;
    panelBend = c->bend;
#endif
    keyboard(c, n);
    unsigned active = 0;
    for (unsigned base = 0; base < n; base += 32) {
        int size = n - base < 32 ? n - base : 32;
        float mix[32] = {0};
        lfo = wrap(lfo + size * lfoHz[bound(p[24] + p[38], 0, 127)] / 44100);
        pwm = wrap(pwm + size * .017f * fm_exp2f(p[15] / 12.45f) / 44100);
        float width = .5f + .5f * p[14] / 127 * (p[15] ? .5f + .5f * tri(pwm) : 1);
        active = 0;
        for (int j = 0; j < 6; j++) {
            Voice *v = voices + j;
            if (v->stage)
                renderVoice(v, p, mix, size, tri(lfo), width);
            monitor.stage[j] = v->stage;
            monitor.progress[j] = v->pos * 127;
            monitor.level[j] = v->env * 127;
            active += v->held;
        }
        for (int i = 0; i < size; i++) {
            dc += .0023f * (mix[i] - dc);
            float dry = (mix[i] - dc) * .058f;
            delay[head & 1023] = dry;
            chorusPhase = wrap(chorusPhase + chorusHz[p[34]] / 44100);
            float sweep = tri(chorusPhase) * 85;
            volume += (level - volume) * .004f;
            for (int side = 0; side < 2; side++) {
                float d = 410 + (side ? sweep : -sweep);
                unsigned index = head - (unsigned)d;
                float wet =
                    delay[index & 1023] + (delay[(index - 1) & 1023] - delay[index & 1023]) * (d - (int)d);
                float y = fm_clampf((dry + (p[10] ? .55f * wet : 0)) * volume, -1, 1);
                lr[2 * (base + i) + side] = (int32_t)(y * 8300000);
            }
            monitor.scope[scopePos++ & 511] = fm_clampf(dry * 320, -127, 127);
            head++;
        }
    }
    monitor.writePos = scopePos;
    monitor.active = active;
}
#ifdef PLAT_HOST
// The newest held voice, in cents above MIDI note 0 with the master tuning included.
int voicePitch(void) {
    const Voice *newest = 0;
    for (int i = 0; i < 6; i++)
        if (voices[i].held && (!newest || voices[i].age < newest->age))
            newest = voices + i;
    return newest ? (int)(100 * newest->pitch + 1200 * fm_log2f(tuning * 44100 / 440) + .5f) : -1;
}
int outputLevel(void) { return (int)(1000 * volume + .5f); }
#endif
