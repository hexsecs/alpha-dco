// fm1-base compiles the panel and display into its platform unity translation unit.
#include "engine.h"
#include "fastmath.h"
#include "tables.h"
#include "readout.h"
#include "import-bank.h"

// A knob on the SYSTEM page that belongs to the instrument, not to a sound.
enum { TUNE = NP, MACRO_KNOB };
#if PLAT_SMK37
#include "smk37-pages.h"
#else
enum {
    HOME,
    OSC,
    MIX,
    PITCH,
    FILTER,
    MOD,
    ENV1,
    ENV2,
    LFO,
    PWM,
    CHORUS,
    AMP,
    VOICE,
    MIDI,
    SYSTEM,
    ARP,
    SEQ,
    MACRO,
    SAVE_AS
};
static const char *const title[] = {"PLAY",   "OSC", "MIX", "PITCH",  "FILTER", "VCF MOD", "ENV 1",
                                    "ENV 2",  "LFO", "PWM", "CHORUS", "AMP",    "VOICE",   "MIDI",
                                    "SYSTEM", "ARP", "SEQ", "MACRO",  "SAVE AS"};
static const int8_t mapping[][4] = {{36, 37, 38, 39},
                                    {3, 4, 5, 6},
                                    {7, 8, 14, 15},
                                    {0, 12, 11, 13},
                                    {16, 17, 19, 9},
                                    {1, 20, 18, 21},
                                    {26, 27, 28, 29},
                                    {30, 31, 32, 33},
                                    {24, 25, 11, 18},
                                    {14, 15, 3, 4},
                                    {10, 34, -1, -1},
                                    {22, 2, 23, 35},
                                    {MONO, 41, 40, 42},
                                    {CHANNEL, 35, 42, -1},
                                    {OCTAVE, TRANSPOSE, CHORD, TUNE},
                                    {TEMPO, DIRECTION, ARP_OCT, GATE},
                                    {STEP, NOTE, LENGTH, SPEED}};
#endif
static const char *const label[] = {
    "Pitch MD", "VCF MD",  "Amp MD",   "Pulse",    "Saw",     "Sub",      "Range", "Sub Lvl",
    "Noise",    "HPF",     "Chorus",   "Pitch LF", "Pitch E", "Pitch AT", "Width", "PWM",
    "Cutoff",   "Res",     "VCF LF",   "VCF E",    "Key",     "VCF AT",   "Level", "Amp AT",
    "Rate",     "Delay",   "T1",       "L1",       "T2",      "L2",       "T3",    "L3",
    "T4",       "Key",     "Ch Rate",  "Bend",     "Bright",  "Time",     "Rate",  "Depth",
    "Glide",    "Porta",   "Mod Sens", "Mono",     "Channel", "Octave",   "Semi",  "BPM",
    "Down",     "Octaves", "Gate",     "Length",   "Step",    "Note",     "Speed", "Chord",    "Tune"};
// Slots 0-63 are the factory bank and 64-79 the user bank. Browser banks follow the same order.
enum { FACTORY = sizeof names / sizeof *names, USERS = 16, SLOTS = FACTORY + USERS };
enum { BROWSE_FACTORY, BROWSE_USER, BROWSE_IMPORT, BROWSE_BANKS = BROWSE_IMPORT + IMPORT_BANKS };
// Saved patches store the factory patch they came from. Firmware 0.1.6 had 16 factory
// patches and used 16 for imported tones, so later factory patches start at 17.
enum { IMPORTED = 16 };
static int sourceOf(int factoryIndex) { return factoryIndex + (factoryIndex >= IMPORTED); }
static const char *sourceName(int source) {
    return source == IMPORTED ? "Imported tone" : names[source - (source > IMPORTED)];
}
typedef struct {
    int8_t id, lo, hi, curve;
} Route;
typedef struct {
    Sound sound;
    Route route[4];
    uint8_t pos, source;
} Program;
static struct {
    uint32_t magic;
    Program slot[USERS];
    uint8_t current; // 0-15 factory or 16-31 user, unchanged since 0.1.5
#if PLAT_SMK37
    int8_t tune; // Was reserved, always zero.
    uint8_t volume;
#else
    int8_t tune; // Was padding, always zero, so banks saved before 0.1.8 load at 440 Hz.
#endif
} bank;
_Static_assert(sizeof bank == 1560, "A different size would discard the saved user sounds");
static Program edit;
static ImportedBank imports[IMPORT_BANKS];
static char importedName[11];
static int browsing, browseBank, browseTone, discardPrompt, loadedBank = -1, loadedTone;
static Controls controlsUI;
static int page, slot, routeIndex, saveSlot, savedPos, dirty, recording, graph, recordIndex;
static uint32_t buttons, downAt[NB], consumed, blocked, lastHome, until, keysDown;
static uint32_t tunedAt; // When the tuning last changed, until it is stored.
static int previous[NB], focus = -1;
static const char *notice;
static char detail[18];

static int minimum(int id) {
    if (id >= 36 && id <= 39)
        return -32;
    if (id == OCTAVE)
        return -3;
    if (id == TRANSPOSE)
        return -12;
    if (id == TUNE)
        return -50; // 430 Hz
    if (id == TEMPO)
        return 40;
    if (id == GATE)
        return 10;
    return id == LENGTH || id == STEP || id == ARP_OCT;
}
static int maximum(int id) {
    static const int extra[] = {1, 16, 3, 12, 127, 1, 3, 95, 16, 16, 127, 3, 1, 70}; // TUNE ends at 454 Hz
    return id < 43 ? limits[id] : extra[id - 43];
}
static void publish(void) {
    controlsUI.sound = edit.sound;
    controlsUI.tune = bank.tune;
    unsigned next = published ^ 1;
    control[next] = controlsUI;
    published = next;
}
static void selectProgram(int index) {
    slot = index;
    loadedBank = -1;
    if (index >= FACTORY)
        edit = bank.slot[index - FACTORY];
    else {
        static const Program blank;
        edit = blank;
        edit.source = sourceOf(index);
        for (int i = 0; i < 43; i++)
            edit.sound.p[i] = factory[index][i];
        int8_t *p = edit.sound.p;
        p[TEMPO] = 120;
        p[ARP_OCT] = 1;
        p[GATE] = 75;
        p[LENGTH] = 16;
        p[STEP] = 1;
        p[SPEED] = 2;
        edit.route[0] = (Route){16, 0, 127, 0};
        for (int i = 1; i < 4; i++)
            edit.route[i].id = -1;
        edit.pos = p[16];
    }
    dirty = recording = controlsUI.play = controlsUI.arp = routeIndex = 0;
    controlsUI.reset++;
    savedPos = edit.pos;
    focus = -1;
    notice = 0;
}
static int validProgram(const Program *program) {
    const Sound *s = &program->sound;
    if (program->source > FACTORY || program->pos > 127 || s->count > 6)
        return 0;
    for (int i = 0; i < NP; i++)
        if (s->p[i] < minimum(i) || s->p[i] > maximum(i))
            return 0;
    for (int i = 0; i < 16; i++)
        if (s->sequence[i] > 127)
            return 0;
    for (int i = 0; i < s->count; i++)
        if (s->interval[i] < 0 || s->interval[i] > 26)
            return 0;
    for (int i = 0; i < 4; i++) {
        Route r = program->route[i];
        if (r.id == -1)
            continue;
        if (r.id < 0 || r.id >= 43 || r.curve < 0 || r.curve > 2)
            return 0;
        if (r.lo < minimum(r.id) || r.hi < minimum(r.id) || r.lo > maximum(r.id) || r.hi > maximum(r.id))
            return 0;
    }
    return 1;
}
static int printableName(const char *name, unsigned size) {
    if (!name[0])
        return 0;
    for (unsigned i = 0; i < size; i++) {
        unsigned c = (uint8_t)name[i];
        if (!c)
            return 1;
        if (c < 32 || c > 126)
            return 0;
    }
    return 0;
}

void app_file_changed(uint32_t obj) {
    if (obj < OBJ_IMPORT1 || obj >= OBJ_IMPORT1 + IMPORT_BANKS)
        return;
    ImportedBank *b = &imports[obj - OBJ_IMPORT1];
    int size = plat_store_load(obj, b, sizeof *b);
    int valid = size == sizeof *b && !memcmp(b->magic, "ADB1", 4) &&
                printableName(b->name, sizeof b->name) && b->count && b->count <= IMPORT_TONES;
    for (int i = 0; valid && i < b->count; i++) {
        valid = printableName(b->tones[i].name, sizeof b->tones[i].name);
        for (int j = 0; valid && j < IMPORT_PARAMS; j++)
            valid = b->tones[i].params[j] <= limits[j];
    }
    if (!valid)
        b->count = 0;
    if (browseBank == BROWSE_IMPORT + (int)(obj - OBJ_IMPORT1)) {
        browseTone = 0;
        discardPrompt = 0;
        if (!b->count)
            browseBank = BROWSE_FACTORY;
    }
}
int app_file_busy(void) { return monitor.active || controlsUI.play || recording; }

static int browseCount(int index) {
    return index == BROWSE_FACTORY ? FACTORY : index == BROWSE_USER ? USERS : imports[index - BROWSE_IMPORT].count;
}
static void browseStep(int *index, int amount, int count) {
    *index = ((*index + amount) % count + count) % count;
}
static void browseMove(int role, int delta) {
    if (discardPrompt)
        return;
    if (role == EN_SELECT) {
        int step = delta < 0 ? -1 : 1;
        for (; delta; delta -= step) {
            do { browseStep(&browseBank, step, BROWSE_BANKS); } while (!browseCount(browseBank));
        }
        browseTone = 0;
    } else if (role == EN_PRESET)
        browseStep(&browseTone, delta, browseCount(browseBank));
}
static void loadImported(int source, int index) {
    const ImportedTone *tone = &imports[source - BROWSE_IMPORT].tones[index];
    selectProgram(0);
    for (int i = 0; i < IMPORT_PARAMS; i++)
        edit.sound.p[i] = tone->params[i];
    for (int i = IMPORT_PARAMS; i < 40; i++)
        edit.sound.p[i] = 0;
    edit.pos = savedPos = edit.sound.p[16];
    memcpy(importedName, tone->name, sizeof importedName);
    loadedBank = source;
    loadedTone = index;
    edit.source = IMPORTED;
}
static void browseLoad(void) {
    if (browseBank >= BROWSE_IMPORT)
        loadImported(browseBank, browseTone);
    else
        selectProgram((browseBank == BROWSE_USER ? FACTORY : 0) + browseTone);
    browsing = discardPrompt = 0;
}
// Factory A01-H08, User U01-U16, and Juno bank and tone digits 11-88 for imports.
static const char *slotCode(int source, int index) {
    static char code[4];
    char *out = code;
    if (source == BROWSE_USER) {
        *out++ = 'U';
        *out++ = '0' + (index + 1) / 10;
        *out++ = '0' + (index + 1) % 10;
    } else {
        if (source == BROWSE_FACTORY) {
            *out++ = 'A' + index / 8;
            *out++ = '0';
        } else
            *out++ = '1' + index / 8;
        *out++ = '1' + index % 8;
    }
    *out = 0;
    return code;
}
void app_init(void) {
    if (plat_store_load(OBJ_SETTINGS, &bank, sizeof bank) != sizeof bank || bank.magic != 0x41444331 ||
        bank.current >= 16 + USERS) {
        bank.magic = 0x41444331;
        bank.current = 0;
        bank.tune = 0;
#if PLAT_SMK37
        bank.volume = 96;
#endif
        for (int i = 0; i < USERS; i++) {
            selectProgram(i);
            bank.slot[i] = edit;
        }
    }
    for (int i = 0; i < USERS; i++)
        if (!validProgram(&bank.slot[i])) {
            selectProgram(i);
            bank.slot[i] = edit;
        }
    if (bank.tune < minimum(TUNE) || bank.tune > maximum(TUNE))
        bank.tune = 0;
    for (int i = 0; i < IMPORT_BANKS; i++)
        app_file_changed(OBJ_IMPORT1 + i);
    selectProgram(bank.current < 16 ? bank.current : FACTORY + bank.current - 16);
    publish();
}
void app_say(const char *a, const char *b) {
    (void)b;
    notice = a;
    until = plat_ms() + 900;
    focus = -1;
}
static void saveProgram(int dest) {
    Program old = bank.slot[dest];
    int prior = bank.current;
    bank.slot[dest] = edit;
    bank.current = 16 + dest;
    if (plat_store_save(OBJ_SETTINGS, &bank, sizeof bank)) {
        bank.slot[dest] = old;
        bank.current = prior;
        app_say("SAVE FAILED", "");
        return;
    }
    slot = FACTORY + dest;
    loadedBank = -1;
    dirty = 0;
    savedPos = edit.pos;
    page = HOME;
    app_say("SAVED", "");
}
// Tuning stores itself once the knob has rested and nothing is sounding.
static void saveTuning(void) {
    if (!tunedAt || plat_ms() - tunedAt < 1500 || monitor.active || controlsUI.play || app_file_busy())
        return;
    tunedAt = 0;
    if (plat_store_save(OBJ_SETTINGS, &bank, sizeof bank))
        app_say("SAVE FAILED", "");
}
// Program Change numbers follow the Juno. 0-63 pick from the imported bank in use, or
// from the user sounds. 64-127 pick a factory sound.
static int receiveProgram(void) {
    int number = programRequest;
    if (number < 0)
        return 0;
    programRequest = -1;
    int imported = loadedBank >= 0 && browseCount(loadedBank);
    if (number >= 64)
        selectProgram(number - 64);
    else if (imported && number < browseCount(loadedBank))
        loadImported(loadedBank, number);
    else if (!imported && number < USERS)
        selectProgram(FACTORY + number);
    else
        return 0;
    browsing = discardPrompt = 0;
    if (page == SAVE_AS)
        page = HOME;
    return 1;
}
static int routed(Route r, int pos) {
    int t = pos;
    if (r.curve == 1)
        t = t * t / 127;
    if (r.curve == 2)
        t = 127 - (127 - t) * (127 - t) / 127;
    return r.lo + (r.hi - r.lo) * t / 127;
}
static void macroSet(int pos) {
    edit.pos = bound(pos, 0, 127);
    for (int i = 0; i < 4; i++) {
        Route r = edit.route[i];
        if (r.id >= 0)
            edit.sound.p[r.id] = routed(r, edit.pos);
    }
    dirty = 1;
}
static void assignRoute(int id) {
    if (id < 0 || id >= 43)
        return;
    for (int j = 0; j < 4; j++)
        if (edit.route[j].id == id) {
            routeIndex = j;
            return;
        }
    int v = edit.sound.p[id];
    // Preserve the current value where possible. At a rail use full travel.
    int span = maximum(id) - minimum(id);
    if (edit.pos)
        span = bound(span, 0, (v - minimum(id)) * 127 / edit.pos);
    if (edit.pos < 127)
        span = bound(span, 0, (maximum(id) - v) * 127 / (127 - edit.pos));
    int lo = v - span * edit.pos / 127;
    if (!span)
        edit.route[routeIndex] = (Route){id, minimum(id), maximum(id), 0};
    else
        edit.route[routeIndex] = (Route){id, lo, lo + span, 0};
    dirty = 1;
}
static void adjust(int id, int delta) {
    int8_t *p = edit.sound.p;
    if (id < 0)
        return;
    if (id == TUNE) {
        int next = bound(bank.tune + delta, minimum(id), maximum(id));
        if (next != bank.tune)
            tunedAt = plat_ms() | 1;
        bank.tune = next;
        focus = id;
        notice = 0;
        until = plat_ms() + 680;
        return;
    }
    int next = bound(p[id] + delta, minimum(id), maximum(id));
    if (id == NOTE)
        edit.sound.sequence[p[STEP] - 1] = next;
    if (id == STEP)
        p[NOTE] = edit.sound.sequence[next - 1];
    if (id == MONO && next != p[id])
        controlsUI.reset++;
    p[id] = next;
    // Cutoff and the default macro share one value until the route is customized.
    Route r = edit.route[0];
    if (id == 16 && r.id == 16 && r.lo == 0 && r.hi == 127 && !r.curve && edit.route[1].id < 0 &&
        edit.route[2].id < 0 && edit.route[3].id < 0)
        edit.pos = next;
    if (id != STEP)
        dirty = 1;
    focus = id;
    notice = 0;
    until = plat_ms() + 680;
}
#define DOWN(b) (1u << (b))
#if PLAT_SMK37
#include "smk37-panel.h"
#else
static void encoder(int role, int delta, uint32_t btn) {
    if (!browsing && role == EN_PRESET && (btn & DOWN(B_HOME))) {
        consumed |= DOWN(B_HOME);
        browsing = 1;
        discardPrompt = 0;
        browseBank = loadedBank >= 0 && browseCount(loadedBank) > loadedTone ? loadedBank :
                     slot < FACTORY ? BROWSE_FACTORY : BROWSE_USER;
        browseTone = browseBank >= BROWSE_IMPORT ? loadedTone : slot % FACTORY;
        return;
    }
    if (browsing) {
        browseMove(role, delta);
        return;
    }
    int sel = btn & DOWN(B_SEL);
    // A slow shortcut still targets the page visible when SEL was pressed.
    if (sel && !(consumed & DOWN(B_SEL)) && (role == EN_ALGO || role >= EN_K1))
        page = previous[B_SEL];
    focus = -1;
    notice = 0;
    if (role == EN_SELECT) {
        page = ((page + delta) % MACRO + MACRO) % MACRO;
    } else if (role == EN_PRESET) {
        // An imported bank keeps the knob until another bank is chosen in the browser.
        int count = loadedBank >= 0 ? browseCount(loadedBank) : 0;
        int index = count ? loadedTone : slot;
        browseStep(&index, delta, count ? count : SLOTS);
        if (count)
            loadImported(loadedBank, index);
        else
            selectProgram(index);
        if (page == SAVE_AS)
            page = HOME;
    } else if (role == EN_ALGO) {
        if (sel) {
            consumed |= DOWN(B_SEL);
            if (page == MACRO)
                routeIndex = bound(routeIndex + delta, 0, 3);
            page = MACRO;
        } else if (btn & (DOWN(B_OCTDN) | DOWN(B_OCTUP))) {
            consumed |= btn & (DOWN(B_OCTDN) | DOWN(B_OCTUP));
            adjust(TRANSPOSE, delta);
        } else {
            macroSet(edit.pos + delta);
            focus = MACRO_KNOB;
            until = plat_ms() + 750;
        }
    } else {
        int k = role - EN_K1;
        if (page == SAVE_AS) {
            if (k == 0)
                saveSlot = bound(saveSlot + delta, 0, USERS - 1);
            return;
        }
        if (page == MACRO) {
            consumed |= sel;
            Route *r = &edit.route[routeIndex];
            if (k == 0) {
                int id = bound(r->id + delta, -1, 42);
                if (id < 0) {
                    r->id = -1;
                    dirty = 1;
                } else
                    assignRoute(id);
            } else if (r->id >= 0) {
                if (k == 1)
                    r->lo = bound(r->lo + delta, minimum(r->id), maximum(r->id));
                if (k == 2)
                    r->hi = bound(r->hi + delta, minimum(r->id), maximum(r->id));
                if (k == 3)
                    r->curve = bound(r->curve + delta, 0, 2);
                macroSet(edit.pos);
            }
        } else if (sel) {
            consumed |= DOWN(B_SEL);
            int id = mapping[page][k];
            if (id >= 0 && id < 43) {
                for (int i = 0; i < 4; i++)
                    if (edit.route[i].id < 0) {
                        routeIndex = i;
                        break;
                    }
                assignRoute(id);
                app_say("MACRO TARGET", "");
            }
        } else
            adjust(mapping[page][k], delta);
    }
}
static void capture(uint32_t keys) {
    int root = -1, n = 0;
    for (int i = 0; i < 27 && n < 6; i++)
        if (keys & DOWN(i)) {
            if (root < 0)
                root = i;
            edit.sound.interval[n++] = i - root;
        }
    edit.sound.count = n;
    edit.sound.p[CHORD] = n > 1;
    dirty = 1;
    app_say(n > 1 ? "CHORD SET" : "CHORD OFF", "");
}
static void handleButton(int b, int held, uint32_t keys) {
    uint32_t now = plat_ms();
    if (browsing) {
        if (b == B_HOME) {
            if (discardPrompt)
                discardPrompt = 0;
            else
                browsing = 0;
        } else if (b == B_PLAY && !held) {
            if (dirty && !discardPrompt)
                discardPrompt = 1;
            else
                browseLoad();
        }
        return;
    }
    if (b <= B_GLO) {
        if (held)
            page = previous[b];
        return;
    }
    switch (b) {
    case B_HOME:
        page = HOME;
        if (held)
            graph = (graph + 1) % 3;
        else if (lastHome && now - lastHome < 380) {
            macroSet(savedPos);
            lastHome = 0;
            app_say("MACRO RESET", "");
        } else
            lastHome = now;
        break;
    case B_SAVE:
        // A01-B08 save straight to U01-U16. Other sounds have no matching user slot, so ask.
        if (held || (page != SAVE_AS && (loadedBank >= 0 || (slot >= USERS && slot < FACTORY)))) {
            page = SAVE_AS;
            saveSlot = slot % USERS;
        } else
            saveProgram(page == SAVE_AS ? saveSlot : slot % USERS);
        break;
    case B_ARP:
        if (held)
            page = ARP;
        else
            controlsUI.arp ^= 1;
        break;
    case B_SEQ:
        page = SEQ;
        if (held)
            app_say("STEP EDIT", "");
        break;
    case B_PLAY:
        if (held) {
            controlsUI.reset++;
            recording = controlsUI.arp = controlsUI.play = 0;
            blocked |= keys;
            app_say("PANIC", "");
        } else
            controlsUI.play ^= 1;
        break;
    case B_REC:
        if (held)
            capture(keys);
        else {
            recording ^= 1;
            recordIndex = 0;
            page = SEQ;
        }
        break;
    case B_OCTDN:
    case B_OCTUP:
        adjust(OCTAVE, b == B_OCTDN ? -1 : 1);
        break;
    }
}
// Navigation and the latched LED share the same section boundaries.
static const struct {
    int first, last;
} sections[] = {
    [B_FX] = {CHORUS, AMP}, [B_SEL] = {FILTER, MOD}, [B_ENV] = {ENV1, ENV2},
    [B_LFO] = {LFO, PWM},   [B_EDIT] = {OSC, PITCH}, [B_GLO] = {VOICE, SYSTEM},
};

static uint32_t sectionLight(void) {
    for (int b = B_FX; b <= B_GLO; b++)
        if (page >= sections[b].first && page <= sections[b].last)
            return DOWN(b);
    switch (page) {
    case HOME: return DOWN(B_HOME);
    case ARP: return DOWN(B_ARP);
    case SEQ: return DOWN(B_SEQ);
    case MACRO: return DOWN(B_SEL);
    case SAVE_AS: return DOWN(B_SAVE);
    default: return 0;
    }
}

static void panelInput(void) {
    receiveProgram();
    uint32_t btn = plat_buttons(), now = plat_ms();
    touch_poll();
    uint32_t keys = touch_keys();
    for (int b = 0; b < NB; b++)
        if ((btn & ~buttons) & DOWN(b)) {
            downAt[b] = now;
            previous[b] = page;
            consumed &= ~DOWN(b);
            notice = 0;
            focus = -1;
            if (!browsing && b <= B_GLO && b != B_SEL) {
                int first = sections[b].first;
                page = page >= first && page < sections[b].last ? page + 1 : first;
            }
        }
    for (int i = 0; i < NE; i++) {
        int delta = plat_enc(i);
        if (delta)
            encoder(i, delta, btn);
    }
    blocked &= keys;
    if (!browsing && (btn & DOWN(B_SEL))) {
        static const int black[] = PLAT_BLACK_KEYS;
        static const int shortcut[] = {OSC, MIX, FILTER, AMP, ENV1, CHORUS, PITCH, VOICE, -1, -2, -3};
        for (int i = 0; i < 11; i++)
            if ((keys & ~keysDown) & DOWN(black[i])) {
                blocked |= DOWN(black[i]);
                consumed |= DOWN(B_SEL);
                if (shortcut[i] >= 0)
                    page = shortcut[i];
                else if (i == 10)
                    page = MACRO;
                else {
                    adjust(MONO, (i == 8) - edit.sound.p[MONO]);
                    page = VOICE;
                }
            }
        if (!(consumed & DOWN(B_SEL)) && now - downAt[B_SEL] >= 450)
            page = FILTER;
    }
    for (int b = 0; b < NB; b++)
        if ((buttons & ~btn & ~consumed) & DOWN(b)) {
            int held = now - downAt[b] >= 450;
            if (!browsing && b == B_SEL && !held)
                page = page == FILTER ? MOD : FILTER;
            else
                handleButton(b, held, keys);
        }
    for (int i = 0; i < 27; i++) {
        int play = (keys & ~blocked) & DOWN(i);
        if (play && !controlsUI.velocity[i] && recording) {
            int note = 53 + i + edit.sound.p[OCTAVE] * 12 + edit.sound.p[TRANSPOSE];
            edit.sound.sequence[recordIndex] = note;
            edit.sound.p[STEP] = ++recordIndex;
            edit.sound.p[NOTE] = note;
            edit.sound.p[LENGTH] = recordIndex;
            dirty = 1;
            if (recordIndex == 16)
                recording = 0;
        }
        controlsUI.strike[i] += play && !controlsUI.velocity[i];
        controlsUI.velocity[i] = play ? touch_vel(i) : 0;
        controlsUI.pressure[i] = play ? touch_pressure(i) : 0;
    }
    buttons = btn;
    keysDown = keys;
    publish();
    saveTuning();
    plat_glow(1);
    plat_leds(btn | (browsing ? DOWN(B_PLAY) : sectionLight()) | (dirty ? DOWN(B_SAVE) : 0) | (controlsUI.arp ? DOWN(B_ARP) : 0) |
                  (recording ? DOWN(B_REC) : 0) | (controlsUI.play ? DOWN(B_PLAY) : 0),
              keys);
}
#endif
void app_input_only(void) { panelInput(); }

#define PAPER RGB(245, 244, 236)
#define INK RGB(34, 38, 33)
#define RULE RGB(208, 207, 198)
#define ORANGE RGB(238, 75, 32)
static const char *number(int n) {
    char *t = detail + sizeof detail - 1;
    *t = 0;
    int v = n < 0 ? -n : n;
    do {
        *--t = '0' + v % 10;
        v /= 10;
    } while (v);
    if (n < 0)
        *--t = '-';
    return t;
}
// Master tuning in hertz with one decimal, such as 442.0.
static const char *tuneText(void) {
    static char text[6];
    int tenths = 4400 + 2 * bank.tune;
    for (int i = 4; i >= 0; i--)
        if (i != 3) {
            text[i] = '0' + tenths % 10;
            tenths /= 10;
        }
    text[3] = '.';
    return text;
}
static void centered(int x, int y, const felucca_font_t *font, const char *text, uint16_t color) {
    cv_text(x - text_w(font, text) / 2, y, font, text, color);
}
static void disc(int x, int y, int radius, uint16_t color) {
    for (int j = -radius; j <= radius; j++)
        for (int i = -radius; i <= radius; i++)
            if (i * i + j * j <= radius * radius)
                cv_pset(x + i, y + j, color);
}
static void plotGrid(void) {
    for (int i = 0; i <= 16; i++)
        cv_rect(9 + 222 * i / 16, 10, 1, 87, RULE);
    for (int i = 0; i <= 4; i++)
        cv_rect(9, 10 + i * 86 / 4, 223, 1, RULE);
}
static void drawEnvelope(int showLabels) {
    int8_t *p = edit.sound.p;
    int x[] = {9, 0, 0, 0, 0, 231},
        y[] = {
            96, 96 - 86 * p[27] / 127, 96 - 86 * p[29] / 127, 96 - 86 * p[31] / 127, 96 - 86 * p[31] / 127,
            96};
    static const char *const stages[] = {"T1", "T2", "T3", "Hold", "T4"};
    int total = p[26] + p[28] + p[30] + p[32] + 52;
    for (int i = 1; i < 5; i++)
        x[i] = x[i - 1] + 18 + 132 * (i == 4 ? 52 : p[24 + 2 * i]) / total;
    plotGrid();
    for (int i = 0; i < 5; i++) {
        for (int j = x[i]; j < x[i + 1]; j++) {
            int h = y[i] + (y[i + 1] - y[i]) * (j - x[i]) / (x[i + 1] - x[i]);
            cv_rect(j, h, 1, 96 - h, RGB(230, 230, 221));
        }
        for (int j = y[i]; j < 96; j += 4)
            cv_rect(x[i], j, 1, 2, RGB(140, 140, 130));
        cv_line(x[i], y[i], x[i + 1], y[i + 1], INK);
        cv_line(x[i], y[i] - 1, x[i + 1], y[i + 1] - 1, INK);
        if (showLabels)
            centered((x[i] + x[i + 1]) / 2, 99, &FONT_XS, stages[i], INK);
    }
    for (int i = 1; i < 5; i++) {
        disc(x[i], y[i], 4, INK);
        disc(x[i], y[i], 2, PAPER);
    }
    for (int i = 0; i < 6; i++) {
        int s = monitor.stage[i];
        if (s < 1 || s > 5)
            continue;
        int progress = s == 4 ? 64 : monitor.progress[i];
        int px = x[s - 1] + (x[s] - x[s - 1]) * progress / 127;
        // Audio releases from the instantaneous level. The drawn T4 always starts at L3.
        int py = s == 5 ? y[4] + (y[5] - y[4]) * progress / 127
                        : 96 - 86 * monitor.level[i] / 127;
        disc(px, py, 4, PAPER);
        disc(px, py, 3, ORANGE);
    }
}
static void drawMacro(void) {
    cv_text(10, 3, &FONT_B, PLAT_SMK37 ? "MACRO" : "ALGORITHM", INK);
    cv_rect(99, 8, 100, 6, RULE);
    cv_rect(99, 8, 100 * edit.pos / 127, 6, ORANGE);
    centered(218, 3, &FONT_B, number(edit.pos), INK);
    for (int i = 0; i < 4; i++) {
        Route r = edit.route[i];
        int y = 25 + 22 * i;
        if (PLAT_SMK37 ? i / 2 == routeIndex / 2 : i == routeIndex)
            cv_rect(3, y, 3, 17, ORANGE);
        cv_text(11, y, &FONT_B, number(i + 1), INK);
        cv_text(33, y, &FONT_B, r.id < 0 ? "Empty" : label[r.id], INK);
        if (r.id < 0)
            continue;
        centered(112, y, &FONT_B, number(r.lo), INK);
        centered(137, y, &FONT_B, ">", INK);
        centered(162, y, &FONT_B, number(r.hi), INK);
        centered(208, y, &FONT_XS, r.curve == 0 ? "LIN" : r.curve == 1 ? "EXP" : "LOG", INK);
    }
}
// 256-point Hann-windowed FFT, exclusively on the UI side of the monitor.
static void spectrum(unsigned end) {
    static float re[256], im[256], peak[128];
    int j = 0;
    for (int i = 0; i < 256; i++) {
        re[j] = monitor.scope[(end - 256 + i) & 511] * (.5f - .5f * fm_cosf(FM_TWO_PI * i / 255));
        im[j] = 0;
        int bit = 128;
        while (j & bit) {
            j ^= bit;
            bit >>= 1;
        }
        j |= bit;
    }
    for (int size = 2; size <= 256; size *= 2) {
        for (int k = 0; k < size / 2; k++) {
            float a = fm_cosf(FM_TWO_PI * k / size), b = -fm_sinf(FM_TWO_PI * k / size);
            for (int i = k; i < 256; i += size) {
                int t = i + size / 2;
                float x = a * re[t] - b * im[t], y = a * im[t] + b * re[t];
                re[t] = re[i] - x;
                im[t] = im[i] - y;
                re[i] += x;
                im[i] += y;
            }
        }
    }
    for (int i = 1; i <= 116; i++) {
        float db = fm_log2f(1 + re[i] * re[i] + im[i] * im[i]);
        peak[i] = fm_maxf(peak[i] * .88f, db * 3);
        int x = 9 + (int)(22.27f * fm_log2f(i * 8.6133f));
        int h = bound((int)peak[i], 0, 85);
        cv_rect(x, 96 - h, 2, h, RGB(165, 169, 157));
    }
}
static void drawWaves(void) {
    int8_t *p = edit.sound.p;
    for (int row = 0; row < 3; row++) {
        int y = 5 + 38 * row, mode = p[3 + row], last = y + 26;
        cv_rect(8, y, 224, 34, RGB(233, 233, 224));
        cv_text(15, y + 9, &FONT_B, label[3 + row], INK);
        char digits[] = {'0', '0' + mode, 0};
        cv_text(70, y + 9, &FONT_S, digits, INK);
        for (int i = 0; i < 124; i++) {
            float phase = (i % 62) / 62.f;
            int v = 26;
            if (row == 0 && mode) {
                float threshold = mode == 1 ? .5f : mode == 2 ? .75f : .5f + .5f * p[14] / 127;
                if (phase >= threshold)
                    v = 6;
                if (mode == 3 && i % 62 == 31)
                    for (int t = 6; t < 26; t += 3)
                        cv_pset(97 + i, y + t, INK);
            }
            if (row == 1 && mode) {
                float sub = phase * 2 - (int)(phase * 2);
                if (mode == 1 || (mode == 2 && sub >= .5f) ||
                    (mode == 3 && sub >= .5f + .5f * p[14] / 127) ||
                    (mode >= 4 && phase * 8 - (int)(phase * 8) >= .5f &&
                     (mode == 4 || ((int)(phase * 8) & 2))))
                    v -= 20 * phase;
            }
            if (row == 2) {
                static const int bits[] = {0xff00, 0xf000, 0xcc00, 0xaa00, 0xf00f, 0xf000};
                int idx = mode >= 4 ? i * 16 / 124 : (int)(phase * 16);
                if ((bits[mode] >> idx) & 1)
                    v = 6;
            }
            if (i) {
                cv_line(96 + i, last, 97 + i, y + v, INK);
                cv_line(96 + i, last - 1, 97 + i, y + v - 1, INK);
            }
            last = y + v;
        }
    }
}
static void drawTrace(int filter, int showLabels) {
    plotGrid();
    unsigned end = monitor.writePos;
    if (filter)
        spectrum(end);
    int last = 53;
    int cutoff = bound(edit.sound.p[16] + edit.sound.p[36], 0, 127);
    int edge = bound(9 + (int)(22.27f * fm_log2f(cutoffHz[cutoff] / 20)), 9, 231);
    for (int i = 0; i < 96; i++) {
        int x = 9 + 222 * i / 95, y = 53 - monitor.scope[(end - 384 + 4 * i) & 511] * 42 / 127;
        if (filter) {
            int d = x - edge;
            y = bound(42 + (d > 0 ? 2 * d : 0) - edit.sound.p[17] * 4 / (16 + d * d / 4), 10, 96);
        }
        if (i) {
            cv_line(9 + 222 * (i - 1) / 95, last, x, y, INK);
            cv_line(9 + 222 * (i - 1) / 95, last - 1, x, y - 1, INK);
        }
        last = y;
    }
    if (filter)
        disc(edge, bound(42 - edit.sound.p[17] / 4, 10, 96), 4, ORANGE);
    if (!showLabels)
        return;
    if (filter) {
        cv_text(8, 99, &FONT_XS, "20", INK);
        centered(83, 99, &FONT_XS, "200", INK);
        centered(157, 99, &FONT_XS, "2k", INK);
        centered(221, 99, &FONT_XS, "20k", INK);
    } else
        centered(120, 100, &FONT_XS, "SCOPE", INK);
}
#if PLAT_SMK37
static int valueOf(int id);
static const char *nameOf(int id), *valueText(int id, int v);
#endif
static void drawQuickValue(void) {
    // Keep the live panel at 3/8 contrast under the readout. The canvas is
    // big-endian RGB565, so mix its channels separately before drawing text.
    for (uint32_t i = 0; i < cv_w * cv_h; ++i) {
        if (cv_px[i] == swap16(PAPER))
            continue;
        uint16_t pixel = swap16(cv_px[i]);
        unsigned r = (3 * (pixel >> 11) + 5 * (PAPER >> 11) + 4) / 8;
        unsigned g = (3 * ((pixel >> 5) & 63) + 5 * ((PAPER >> 5) & 63) + 4) / 8;
        unsigned b = (3 * (pixel & 31) + 5 * (PAPER & 31) + 4) / 8;
        cv_px[i] = swap16((r << 11) | (g << 5) | b);
    }

#if PLAT_SMK37
    int v = valueOf(focus);
#else
    int v = focus == MACRO_KNOB ? edit.pos : focus == TUNE ? 0 : edit.sound.p[focus];
#endif
    const float *curve = focus == 26   ? attackSec
                         : focus == 28 ? breakSec
                         : focus == 30 ? decaySec
                         : focus == 32 ? releaseSec
                         : focus == 25 ? delaySec
                         : focus == 24 ? lfoHz
                         : focus == 34 ? chorusHz
                                       : 0;
#if PLAT_SMK37
    centered(120, curve || faderHint ? 2 : 7, &FONT_M, nameOf(focus), INK);
    // The large font has digits only.
    if (*valueText(focus, v) > '9' || focus == 6)
        centered(120, 42, &FONT_L, valueText(focus, v), ORANGE);
    else
        centered(120, curve || faderHint ? 22 : 31, &FONT_VALUE, focus == TUNE ? tuneText() : number(v), ORANGE);
    if (faderHint) {
        centered(120, 98, &FONT_B, faderHint > 0 ? "Move the fader up" : "Move the fader down", INK);
        return;
    }
#else
    centered(120, curve ? 2 : 7, &FONT_M, focus == MACRO_KNOB ? "MACRO" : label[focus], INK);
    centered(120, curve ? 22 : 31, &FONT_VALUE, focus == TUNE ? tuneText() : number(v), ORANGE);
#endif
    if (curve) {
        const char *unit = focus == 24 || focus == 34 ? "mHz" : "ms";
        const char *amount = number((int)(curve[v] * 1000 + .5f));
        int x = (240 - text_w(&FONT_B, amount) - 4 - text_w(&FONT_B, unit)) / 2;
        x = cv_text(x, 100, &FONT_B, amount, INK);
        cv_text(x + 4, 100, &FONT_B, unit, INK);
    }
}

#if PLAT_SMK37
#include "smk37-screen.h"
#else
static void drawMiddle(void) {
    cv_begin(240, 120, PAPER);
    int8_t *p = edit.sound.p;
    int temporary = (int32_t)(until - plat_ms()) > 0;
    int quickValue = temporary && !notice && focus >= 0;
    if (temporary && notice)
        centered(120, 44, &FONT_M, notice, INK);
    else if (page == MACRO)
        drawMacro();
    else if (page == SAVE_AS) {
        centered(120, 17, &FONT_B, "USER SLOT", INK);
        centered(120, 39, &FONT_L, number(saveSlot + 1), INK);
        centered(120, 85, &FONT_B, "SAVE TO REPLACE", INK);
    } else if (page == SEQ || page == ARP) {
        for (int i = 0; i < 16; i++) {
            int h = 2 + edit.sound.sequence[i] * 70 / 127;
            cv_rect(9 + 14 * i, 82 - h, 10, h,
                    (controlsUI.play && monitor.step == i) || (!controlsUI.play && i == p[STEP] - 1)
                        ? ORANGE
                        : INK);
        }
        if (!quickValue)
            centered(120, 92, &FONT_B, recording ? "RECORD" : controlsUI.play ? "PLAY" : "STOP", INK);
    } else if (page == OSC || page == MIX || page == PWM)
        drawWaves();
    else if (page == FILTER || page == MOD || (page == HOME && graph == 1))
        drawTrace(1, !quickValue);
    else if ((page == HOME && graph == 0) || page == ENV1 || page == ENV2)
        drawEnvelope(!quickValue);
    else
        drawTrace(0, !quickValue);
    if (quickValue)
        drawQuickValue();
    cv_blit(0, 32);
}
static void drawBrowser(void) {
    const char *name = browseBank == BROWSE_FACTORY ? "Factory" : browseBank == BROWSE_USER ? "User" :
                       imports[browseBank - BROWSE_IMPORT].name;
    cv_begin(240, 32, PAPER);
    cv_text(8, 6, &FONT_M, "PRESETS", INK);
    cv_rect(8, 28, 224, 2, ORANGE);
    cv_blit(0, 0);
    cv_begin(240, 120, PAPER);
    if (discardPrompt) {
        centered(120, 30, &FONT_M, "Discard edits?", INK);
        centered(120, 65, &FONT_B, "Current patch has unsaved changes", INK);
    } else {
        cv_text(8, 2, &FONT_B, name, INK);
        int count = browseCount(browseBank);
        int start = bound(browseTone - 2, 0, count > 5 ? count - 5 : 0);
        for (int i = start; i < count && i < start + 5; i++) {
            int y = 22 + 19 * (i - start);
            const char *tone = browseBank == BROWSE_FACTORY ? names[i] :
                               browseBank == BROWSE_USER ? sourceName(bank.slot[i].source) :
                               imports[browseBank - BROWSE_IMPORT].tones[i].name;
            cv_rect(8, y, 224, 1, RULE);
            if (browseTone == i) {
                cv_rect(8, y + 1, 224, 18, RGB(236, 224, 211));
                cv_rect(8, y + 1, 3, 18, ORANGE);
            }
            cv_text(13, y + 1, &FONT_B, slotCode(browseBank, i), INK);
            cv_text(45, y + 1, &FONT_B, tone, INK);
        }
    }
    cv_blit(0, 32);
    cv_begin(240, 88, PAPER);
    cv_rect(8, 2, 224, 1, RULE);
    centered(120, 12, &FONT_B, discardPrompt ? "PLAY  Discard & load" : "PLAY  Load patch", INK);
    centered(120, 34, &FONT_B, discardPrompt ? "HOME  Keep editing" : "SELECT  Bank    PRESETS  Browse", INK);
    if (!discardPrompt)
        centered(120, 58, &FONT_B, "HOME  Close", INK);
    cv_blit(0, 152);
}
static void drawPanel(void) {
    if (browsing) {
        drawBrowser();
        return;
    }
    const char *patchName = loadedBank >= 0 ? importedName : sourceName(edit.source);
    const char *code = loadedBank >= 0 ? slotCode(loadedBank, loadedTone) :
                       slot < FACTORY ? slotCode(BROWSE_FACTORY, slot) : slotCode(BROWSE_USER, slot - FACTORY);
    cv_begin(240, 32, PAPER);
    cv_text(7, 9, &FONT_XS, code, INK);
    int w = text_w(&FONT_B, title[page]);
    int compact = text_w(&FONT_M, patchName) + w > 182;
    int end = cv_text(35, compact ? 8 : 6, compact ? &FONT_B : &FONT_M, patchName, INK);
    if (dirty)
        disc(end + 4, 11, 2, ORANGE);
    cv_text(232 - w, 8, &FONT_B, title[page], INK);
    cv_rect(8, 29, 224, 1, RULE);
    cv_rect(232 - w, 27, w, 3, ORANGE);
    cv_blit(0, 0);
    drawMiddle();
    cv_begin(240, 88, PAPER);
    cv_rect(8, 2, 224, 1, INK);
    for (int i = 0; i < 4; i++) {
        static const char *const macroLabels[] = {"Target", "Min", "Max", "Curve"};
        int x = 33 + 58 * i, id = page < MACRO ? mapping[page][i] : -1;
        int v = 0, lo = 0, hi = 127;
        const char *name = "", *value = 0;
        if (page == MACRO) {
            Route r = edit.route[routeIndex];
            name = macroLabels[i];
            if (i == 0) {
                value = r.id < 0 ? "Off" : label[r.id];
                hi = 43;
                v = r.id + 1;
            } else if (i == 3) {
                hi = 2;
                v = r.curve;
                value = v == 0 ? "Lin" : v == 1 ? "Exp" : "Log";
            } else if (r.id >= 0) {
                v = i == 1 ? r.lo : r.hi;
                lo = minimum(r.id);
                hi = maximum(r.id);
            }
        } else if (page == SAVE_AS && i == 0) {
            name = "Slot";
            v = saveSlot + 1;
            lo = 1;
            hi = 16;
        } else if (id < 0)
            continue;
        else {
            name = label[id];
            v = id == TUNE ? bank.tune : edit.sound.p[id];
            lo = minimum(id);
            hi = maximum(id);
            if (hi == 1)
                value = v ? "On" : "Off";
            if (id == TUNE)
                value = tuneText();
            if (id == 6) {
                static const char *const ranges[] = {"4'", "8'", "16'", "32'"};
                value = ranges[v];
            }
        }
        if (i)
            cv_rect(x - 29, 11, 1, 68, RULE);
        centered(x, 9, &FONT_B, name, INK);
        disc(x, 44, 16, RULE);
        disc(x, 44, 14, PAPER);
        disc(x, 44, 12, INK);
        float angle = 4.7f * ((float)(v - lo) / (hi - lo) - .5f);
        cv_line(x, 44, x + (int)(11 * fm_sinf(angle)), 44 - (int)(11 * fm_cosf(angle)), PAPER);
        centered(x, 62, &FONT_B, value ? value : number(v), INK);
    }
    cv_blit(0, 152);
}
#endif
void app_ui_init(void) {
#if PLAT_SMK37
    plat_master_set(bank.volume * 4096u / 127);
#else
    touch_on(1);
#endif
    drawPanel();
}
void app_frame(void) {
    static uint32_t last;
    panelInput();
    if (plat_ms() - last >= 33) {
        drawPanel();
        last = plat_ms();
    }
}
#ifdef PLAT_HOST
int app_expect(const char *what, int *got) {
    if (!strcmp(what, "tune"))
        *got = bank.tune;
    else if (!strcmp(what, "pitch"))
        *got = voicePitch();
    else if (!strcmp(what, "level"))
        *got = outputLevel();
    else if (!strcmp(what, "page"))
        *got = page;
    else if (!strcmp(what, "browse"))
        *got = browsing;
    else if (!strcmp(what, "prompt"))
        *got = discardPrompt;
    else if (!strcmp(what, "imported"))
        *got = loadedBank;
    else if (!strcmp(what, "lights"))
        *got = (int)lit_btn;
    else if (!strcmp(what, "macro"))
        *got = edit.pos;
    else if (!strcmp(what, "tone"))
        *got = loadedTone;
    else if (!strcmp(what, "slot"))
        *got = slot;
    else if (!strcmp(what, "target"))
        *got = edit.route[routeIndex].id;
    else if (!strcmp(what, "mono"))
        *got = edit.sound.p[MONO];
    else if (!strcmp(what, "arp"))
        *got = controlsUI.arp;
    else if (!strcmp(what, "active"))
        *got = monitor.active;
    else if (!strcmp(what, "dirty"))
        *got = dirty;
    else if (!strcmp(what, "cutoff"))
        *got = edit.sound.p[16];
    else if (!strcmp(what, "res"))
        *got = edit.sound.p[17];
    else if (!strcmp(what, "chord"))
        *got = edit.sound.count;
    else if (!strcmp(what, "length"))
        *got = edit.sound.p[LENGTH];
    else if (!strcmp(what, "step"))
        *got = monitor.step;
#if PLAT_SMK37
    else
        return expectPanel(what, got);
#else
    else
        return 0;
#endif
    return 1;
}
#endif
