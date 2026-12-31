// Hands on the SMK-37 Elite: knobs, faders, pads, wheels, pedal, keys and buttons.
// app.c includes this in place of the FM-1's panel code.
#pragma once

// The buttons by their printed names. plat.h names them after the FM-1's.
enum {
    B_SCALE = B_SEL,
    B_CHORD = B_ENV,
    B_REPEAT = B_LFO,
    B_PARA = B_EDIT,
    B_GLOBE = B_GLO,
    B_PATCH = B_HOME,
    B_BT = B_SAVE
};
enum { HOLD_MS = 450, CONFIRM_MS = 3000, NO_PAD = -1, GROUP = 8 };

static int lastPage = OSC, padMode, faderBank, group, library, macroPair, volumeDue, started;
static int faderAt[4], faderSettled, faderHint;
static uint32_t faderMoved[4], volumeAt, confirmUntil, padAt[NPADS], padsDown, padUsed, startedAt;
static int askLoad = NO_PAD, askClear;
static uint64_t keysHeld, keysBlocked, learning;
static struct {
    uint8_t count;
    int8_t interval[6];
} learned;
static const char *noticeDetail;

static void say(const char *text, const char *more, int ms) {
    notice = text;
    noticeDetail = more;
    until = plat_ms() + ms;
    focus = -1;
}
static int confirming(void) { return (int32_t)(confirmUntil - plat_ms()) > 0; }
static void cancelPrompts(void) {
    if (askLoad != NO_PAD || askClear)
        notice = noticeDetail = 0;
    askLoad = NO_PAD;
    askClear = 0;
}

// ---------------------------------------------------------------- sounds
static int browseGroups(int source) { return (browseCount(source) + GROUP - 1) / GROUP; }
static int soundLibrary(void) {
    return loadedBank >= 0 ? loadedBank : slot < FACTORY ? BROWSE_FACTORY : BROWSE_USER;
}
static int soundIndex(void) { return loadedBank >= 0 ? loadedTone : slot < FACTORY ? slot : slot - FACTORY; }
static int matchShape(void) {
    const Sound *s = &edit.sound;
    for (int i = 0; i < SHAPES; i++)
        if (shape[i].count == s->count && !memcmp(shape[i].interval, s->interval, s->count))
            return i;
    return SHAPES;
}
// Pads follow the loaded sound, and a chord it was taught goes on the last chord pad.
static void soundLoaded(void) {
    library = soundLibrary();
    group = soundIndex() / GROUP;
    if (edit.sound.count > 1 && matchShape() == SHAPES) {
        learned.count = edit.sound.count;
        memcpy(learned.interval, edit.sound.interval, sizeof learned.interval);
    }
    if (page == SAVE_AS)
        page = HOME;
}
static void loadSound(int source, int index) {
    if (source >= BROWSE_IMPORT)
        loadImported(source, index);
    else
        selectProgram((source == BROWSE_USER ? FACTORY : 0) + index);
    soundLoaded();
}
static const char *libraryName(int source) {
    return source == BROWSE_FACTORY ? "Factory" : source == BROWSE_USER ? "User" : imports[source - BROWSE_IMPORT].name;
}
static const char *soundName(int source, int index) {
    return source == BROWSE_FACTORY ? names[index]
           : source == BROWSE_USER  ? sourceName(bank.slot[index].source)
                                    : imports[source - BROWSE_IMPORT].tones[index].name;
}
// A bank can shrink or go when a computer changes it.
static void checkLibrary(void) {
    if (!browseCount(library))
        library = BROWSE_FACTORY;
    if (group >= browseGroups(library))
        group = 0;
}

// ---------------------------------------------------------------- values
static int knobTarget(int page, int k) { return mapping[page][k]; }
static int macroField(int k) { return k % 4; }
static int macroRoute(int k) { return macroPair * 2 + k / 4; }
static void turnMacroPage(int k, int delta) {
    routeIndex = macroRoute(k);
    Route *r = &edit.route[routeIndex];
    if (macroField(k) == 0) {
        int id = bound(r->id + delta, -1, 42);
        // A parameter can be on one route only, so step past those already used.
        for (int step = delta < 0 ? -1 : 1; id >= 0 && id < 43; id += step) {
            int used = 0;
            for (int i = 0; i < 4; i++)
                used |= i != routeIndex && edit.route[i].id == id;
            if (!used)
                break;
        }
        if (id >= 43)
            return;
        if (id < 0) {
            r->id = -1;
            dirty = 1;
        } else
            assignRoute(id);
    } else if (r->id >= 0) {
        if (macroField(k) == 1)
            r->lo = bound(r->lo + delta, minimum(r->id), maximum(r->id));
        else if (macroField(k) == 2)
            r->hi = bound(r->hi + delta, minimum(r->id), maximum(r->id));
        else
            r->curve = bound(r->curve + delta, 0, 2);
        macroSet(edit.pos);
    }
}
static void addToMacro(int id) {
    if (id < 0 || id >= 43)
        return;
    int free = -1;
    for (int i = 3; i >= 0; i--) {
        if (edit.route[i].id == id) {
            say("IN THE MACRO", label[id], 900);
            return;
        }
        if (edit.route[i].id < 0)
            free = i;
    }
    if (free < 0) {
        say("MACRO IS FULL", "PARA shows its four targets", 1500);
        return;
    }
    routeIndex = free;
    macroPair = free / 2;
    assignRoute(id);
    say("ADDED TO MACRO", label[id], 900);
}
static void turnKnob(int page, int k, int delta) {
    if (page == MACRO) {
        turnMacroPage(k, delta);
        return;
    }
    if (page == SAVE_AS) {
        if (k == 0)
            saveSlot = bound(saveSlot + delta, 0, USERS - 1);
        return;
    }
    int id = knobTarget(page, k);
    if (id < 0)
        return;
    if (id == VOLUME) {
        bank.volume = bound(bank.volume + delta, 0, 127);
        plat_master_set(bank.volume * 4096u / 127);
        volumeDue = 1;
        volumeAt = plat_ms();
    } else if (id == SOUND) {
        // An imported bank keeps the knob until another library is chosen on the pads.
        int count = loadedBank >= 0 ? browseCount(loadedBank) : 0;
        int index = count ? loadedTone : slot;
        browseStep(&index, delta, count ? count : SLOTS);
        if (count)
            loadSound(loadedBank, index);
        else
            loadSound(index < FACTORY ? BROWSE_FACTORY : BROWSE_USER, index < FACTORY ? index : index - FACTORY);
        return;
    } else if (id == MACRO_KNOB)
        macroSet(edit.pos + delta);
    else {
        if (id == NOTE && !edit.sound.p[NOTE] && delta > 0)
            delta += FIRST_KEY - 1; // a rest turns into the lowest key, not note 1
        adjust(id, delta);
        return;
    }
    focus = id;
    notice = 0;
    until = plat_ms() + 750;
}

// ---------------------------------------------------------------- faders
// A fader takes hold of its value when it meets it, so loading a sound never makes one jump.
static void readFaders(void) {
    uint32_t now = plat_ms();
    if (!faderSettled) {
        for (int i = 0; i < 4; i++)
            faderAt[i] = plat_fader(i);
        faderSettled = now - startedAt >= 600;
        return;
    }
    for (int i = 0; i < 4; i++) {
        int to = plat_fader(i), from = faderAt[i], id = faderMap[faderBank][i], value = edit.sound.p[id];
        int step = to > from ? to - from : from - to;
        // One count is noise unless the fader is already moving or reaches an end.
        if (!step || (step == 1 && now - faderMoved[i] > 300 && to != 0 && to != 127))
            continue;
        faderMoved[i] = now;
        faderAt[i] = to;
        int near = to > value ? to - value : value - to;
        if (from == value || near <= 3 || (from < value) == (to > value)) {
            faderHint = 0;
            if (to != value)
                adjust(id, to - value);
        } else
            faderHint = to < value ? 1 : -1;
        focus = id;
        notice = 0;
        until = now + 750;
    }
}

// ---------------------------------------------------------------- chords and steps
static void useChord(int index) {
    Sound *s = &edit.sound;
    if (index == SHAPES && learned.count < 2) {
        say("NO CHORD YET", "Hold CHORD and play one", 1500);
        return;
    }
    s->count = index == SHAPES ? learned.count : shape[index].count;
    memcpy(s->interval, index == SHAPES ? learned.interval : shape[index].interval, sizeof s->interval);
    s->p[CHORD] = 1;
    dirty = 1;
    say(index == SHAPES ? "Learned" : shape[index].name, s->p[MONO] ? "Turn Mono off to hear chords" : 0, 900);
}
static void learnChord(void) {
    int n = 0, root = -1;
    for (int k = 0; k < KEYS && n < 6; k++)
        if (learning >> k & 1) {
            if (root < 0)
                root = k;
            if (k - root > 26)
                break;
            learned.interval[n++] = k - root;
        }
    for (int i = n; i < 6; i++)
        learned.interval[i] = 0;
    learned.count = n;
    if (n > 1) {
        useChord(SHAPES);
        padMode = PADS_CHORDS;
        say("CHORD LEARNED", 0, 900);
    } else {
        edit.sound.p[CHORD] = 0;
        dirty = 1;
        say("CHORD OFF", 0, 900);
    }
}
static void setStep(int step, int note) {
    edit.sound.sequence[step] = note;
    edit.sound.p[STEP] = step + 1;
    edit.sound.p[NOTE] = note;
    dirty = 1;
}
static void clearSteps(void) {
    memset(edit.sound.sequence, 0, sizeof edit.sound.sequence);
    edit.sound.p[NOTE] = 0;
    dirty = 1;
    say("STEPS CLEARED", 0, 900);
}
static int keyNote(int k) { return bound(FIRST_KEY + k + edit.sound.p[OCTAVE] * 12 + edit.sound.p[TRANSPOSE], 1, 127); }
static void panic(void) {
    controlsUI.reset++;
    recording = controlsUI.arp = controlsUI.play = controlsUI.latch = 0;
    keysBlocked |= keysHeld;
    say("ALL NOTES OFF", 0, 900);
}

// ---------------------------------------------------------------- pads
static void padLoad(int pad) {
    int index = group * GROUP + pad - GROUP;
    if (index >= browseCount(library))
        return;
    if (dirty && askLoad != pad) {
        cancelPrompts();
        askLoad = pad;
        confirmUntil = plat_ms() + CONFIRM_MS;
        say("Discard edits?", "Press the pad again to load", CONFIRM_MS);
        return;
    }
    cancelPrompts();
    loadSound(library, index);
}
static void padDown(int pad) {
    if (page == SAVE_AS) {
        saveSlot = pad;
        return;
    }
    if (padMode == PADS_STEPS) {
        edit.sound.p[STEP] = pad + 1;
        edit.sound.p[NOTE] = edit.sound.sequence[pad];
        page = SEQ;
        return;
    }
    if (padMode == PADS_CHORDS) {
        useChord(pad);
        return;
    }
    if (pad >= GROUP) {
        padLoad(pad);
        return;
    }
    cancelPrompts();
    if (padMode == PADS_BANKS) {
        if (pad < browseGroups(library))
            group = pad;
    } else {
        page = pad;
        if (page != HOME)
            lastPage = page;
        focus = -1;
    }
}
static void readPads(void) {
    uint32_t now = plat_ms(), down = plat_pads(), hits = plat_pads_pressed() | (down & ~padsDown);
    for (int i = 0; i < NPADS; i++) {
        uint32_t bit = 1u << i;
        if (hits & bit) {
            padAt[i] = now;
            padUsed &= ~bit;
            padDown(i);
        }
        // Holding a step pad without playing a key turns the step into a rest.
        if (padMode == PADS_STEPS && page != SAVE_AS && (down & bit) && !(padUsed & bit) && now - padAt[i] >= 800) {
            padUsed |= bit;
            setStep(i, 0);
            say("REST", 0, 700);
        }
    }
    padsDown = down;
}

// ---------------------------------------------------------------- keys
static void keyPressed(int k, uint32_t held) {
    if (held & DOWN(B_SCALE)) {
        // C4 is no transpose.
        edit.sound.p[TRANSPOSE] = bound(k - 12, -12, 12);
        dirty = 1;
        focus = TRANSPOSE;
        notice = 0;
        until = plat_ms() + 900;
        consumed |= DOWN(B_SCALE);
        keysBlocked |= 1ull << k;
        return;
    }
    if (held & DOWN(B_CHORD)) {
        learning |= 1ull << k;
        consumed |= DOWN(B_CHORD);
    }
    if (padMode == PADS_STEPS && page != SAVE_AS && padsDown) {
        int step = 0;
        while (!(padsDown >> step & 1))
            step++;
        padUsed |= 1u << step;
        setStep(step, keyNote(k));
        return;
    }
    if (recording) {
        setStep(recordIndex, keyNote(k));
        edit.sound.p[LENGTH] = ++recordIndex;
        if (recordIndex == 16)
            recording = 0;
    }
}
static void readKeys(uint32_t held) {
    uint64_t down = plat_keys37(), hits = plat_keys37_pressed() | plat_keys37_retrig() | (down & ~keysHeld);
    keysBlocked &= down;
    for (int k = 0; k < KEYS; k++) {
        uint64_t bit = 1ull << k;
        if (hits & bit) {
            keyPressed(k, held);
            controlsUI.strike[k]++;
        }
        int play = (down & bit) && !(keysBlocked & bit);
        // The velocity belongs to the press. The keys have no aftertouch, so amp and filter touch follow it.
        controlsUI.velocity[k] = !play ? 0 : (hits & bit) || !controlsUI.velocity[k] ? bound(plat_key_vel(k), 1, 127)
                                                                                    : controlsUI.velocity[k];
        controlsUI.pressure[k] = 0;
    }
    keysHeld = down;
}

// ---------------------------------------------------------------- buttons
static void openPage(int to) {
    page = to;
    notice = 0;
    if (to != HOME && to < PAD_PAGES)
        lastPage = to;
    focus = -1;
}
static void stepLibrary(int direction) {
    if (page == MACRO)
        routeIndex = (macroPair ^= 1) * 2;
    else if (padMode == PADS_BANKS) {
        do
            browseStep(&library, direction, BROWSE_BANKS);
        while (!browseCount(library));
        group = 0;
        say(libraryName(library), "Pads choose the bank and sound", 900);
    } else {
        browseStep(&group, direction, browseGroups(library));
        if (padMode == PADS_HOME) {
            static char text[] = "BANK A";
            text[5] = (library == BROWSE_FACTORY ? 'A' : '1') + group;
            say(text, libraryName(library), 900);
        }
    }
}
static void tapButton(int b) {
    int clear = askClear;
    cancelPrompts();
    switch (b) {
    case B_KBANK:
        openPage(page == HOME ? lastPage : HOME);
        break;
    case B_FBANK:
        faderBank = (faderBank + 1) % FADER_BANKS;
        say(faderBankName[faderBank], 0, 900);
        break;
    case B_LEFT:
    case B_RIGHT:
        stepLibrary(b == B_LEFT ? -1 : 1);
        break;
    case B_OCTDN:
    case B_OCTUP:
        adjust(OCTAVE, b == B_OCTDN ? -1 : 1);
        break;
    case B_ARP:
        controlsUI.arp ^= 1;
        break;
    case B_REPEAT:
        controlsUI.latch ^= 1;
        if (controlsUI.latch)
            controlsUI.arp = 1;
        say(controlsUI.latch ? "ARP LATCH ON" : "ARP LATCH OFF", 0, 900);
        break;
    case B_SCALE:
        adjust(TRANSPOSE, -edit.sound.p[TRANSPOSE]);
        break;
    case B_CHORD:
        if (edit.sound.p[CHORD]) {
            edit.sound.p[CHORD] = 0;
            dirty = 1;
            if (padMode == PADS_CHORDS)
                padMode = PADS_HOME;
            say("CHORD OFF", 0, 900);
        } else {
            if (edit.sound.count > 1) {
                edit.sound.p[CHORD] = 1;
                dirty = 1;
                say("CHORD ON", edit.sound.p[MONO] ? "Turn Mono off to hear chords" : 0, 900);
            } else
                useChord(0);
            padMode = PADS_CHORDS;
        }
        break;
    case B_GLOBE:
        openPage(SYSTEM);
        break;
    case B_BT:
        // The first 16 factory sounds save straight to U01-U16. Others have no matching slot, so ask.
        if (page == SAVE_AS)
            saveProgram(saveSlot);
        else if (loadedBank >= 0 || (slot >= USERS && slot < FACTORY)) {
            openPage(SAVE_AS);
            saveSlot = slot % USERS;
            break;
        } else
            saveProgram(slot % USERS);
        library = soundLibrary();
        group = soundIndex() / GROUP;
        break;
    case B_PATCH:
        if (page == SAVE_AS)
            page = HOME;
        else if (padMode == PADS_HOME && page == HOME)
            padMode = PADS_BANKS;
        else
            padMode = PADS_HOME;
        openPage(HOME);
        break;
    case B_PARA:
        openPage(MACRO);
        break;
    case B_FX:
        openPage(AMP);
        break;
    case B_SEQ:
        if (clear) {
            clearSteps();
            break;
        }
        padMode = PADS_STEPS;
        openPage(SEQ);
        break;
    case B_PLAY:
        controlsUI.play ^= 1;
        break;
    case B_REC:
        recording ^= 1;
        recordIndex = 0;
        padMode = PADS_STEPS;
        openPage(SEQ);
        break;
    }
}
static void holdButton(int b) {
    cancelPrompts();
    switch (b) {
    case B_KBANK:
        padMode = PADS_HOME;
        if (page == SAVE_AS)
            page = HOME;
        break;
    case B_ARP:
        openPage(SEQ);
        break;
    case B_REPEAT:
        controlsUI.unlatch++;
        say("LATCH CLEARED", 0, 900);
        break;
    case B_GLOBE:
    case B_PLAY:
        panic();
        break;
    case B_BT:
        openPage(SAVE_AS);
        saveSlot = slot % USERS;
        break;
    case B_FX:
        adjust(10, edit.sound.p[10] ? -1 : 1);
        break;
    case B_SEQ:
        askClear = 1;
        confirmUntil = plat_ms() + CONFIRM_MS;
        say("Clear all steps?", "Press SEQ to clear", CONFIRM_MS);
        break;
    default: // PATCH, PARA, SCALE and CHORD act together with a knob or a key
        break;
    }
}
static void readButtons(uint32_t held) {
    uint32_t now = plat_ms(), octaves = DOWN(B_OCTDN) | DOWN(B_OCTUP);
    for (int b = 0; b < NB; b++) {
        if ((held & ~buttons) & DOWN(b)) {
            downAt[b] = now;
            consumed &= ~DOWN(b);
            if (b == B_CHORD)
                learning = 0;
        }
        // Holds act while the button is down, so the result shows before it is let go.
        if ((held & ~consumed) & DOWN(b) && now - downAt[b] >= HOLD_MS && b != B_PATCH && b != B_PARA &&
            b != B_SCALE && b != B_CHORD && b != B_FBANK && !(DOWN(b) & octaves)) {
            consumed |= DOWN(b);
            holdButton(b);
        }
    }
    if ((held & octaves) == octaves && (buttons & octaves) != octaves) {
        consumed |= octaves;
        adjust(OCTAVE, -edit.sound.p[OCTAVE]);
    }
    for (int b = 0; b < NB; b++)
        if ((buttons & ~held) & DOWN(b)) {
            if (b == B_CHORD && learning)
                learnChord();
            else if (!(consumed & DOWN(b)) && (now - downAt[b] < HOLD_MS || (DOWN(b) & (octaves | DOWN(B_FBANK)))))
                tapButton(b);
        }
    buttons = held;
}

// ---------------------------------------------------------------- lights
// Every colour stays well under full brightness: 16 pads can draw more than the screen and speaker together.
#define PAD_OFF 0x000000u
#define PAD_PAGE 0x0C0A07u
#define PAD_PAGE_ON 0x601400u
#define PAD_SOUND 0x00030Cu
#define PAD_SOUND_ON 0x001870u
#define PAD_STEP 0x180600u
#define PAD_REST 0x060403u
#define PAD_PLAYING 0x505050u
#define PAD_ASK 0x600000u
static uint32_t padLight(int pad) {
    if (page == SAVE_AS)
        return pad == saveSlot ? PAD_PAGE_ON : PAD_PAGE;
    if (padMode == PADS_STEPS) {
        if (controlsUI.play && monitor.step == pad)
            return PAD_PLAYING;
        if (pad >= edit.sound.p[LENGTH])
            return PAD_OFF;
        if (recording ? pad == recordIndex : pad == edit.sound.p[STEP] - 1)
            return PAD_PAGE_ON;
        return edit.sound.sequence[pad] ? PAD_STEP : PAD_REST;
    }
    if (padMode == PADS_CHORDS)
        return edit.sound.p[CHORD] && matchShape() == pad ? PAD_SOUND_ON
               : pad == SHAPES && learned.count < 2       ? PAD_OFF
                                                          : PAD_SOUND;
    if (pad >= GROUP) {
        int index = group * GROUP + pad - GROUP;
        return index >= browseCount(library)                             ? PAD_OFF
               : askLoad == pad                                          ? PAD_ASK
               : library == soundLibrary() && index == soundIndex()      ? PAD_SOUND_ON
                                                                         : PAD_SOUND;
    }
    if (padMode == PADS_BANKS)
        return pad >= browseGroups(library) ? PAD_OFF : pad == group ? PAD_SOUND_ON : PAD_SOUND;
    return pad == page ? PAD_PAGE_ON : PAD_PAGE;
}
static void showLights(uint32_t held) {
    uint32_t on = held;
    on |= controlsUI.arp ? DOWN(B_ARP) : 0;
    on |= controlsUI.latch ? DOWN(B_REPEAT) : 0;
    on |= edit.sound.p[CHORD] ? DOWN(B_CHORD) : 0;
    on |= edit.sound.p[TRANSPOSE] ? DOWN(B_SCALE) : 0;
    on |= controlsUI.play ? DOWN(B_PLAY) : 0;
    on |= recording ? DOWN(B_REC) : 0;
    on |= dirty || page == SAVE_AS ? DOWN(B_BT) : 0;
    on |= padMode == PADS_STEPS ? DOWN(B_SEQ) : 0;
    on |= padMode == PADS_BANKS ? DOWN(B_PATCH) : 0;
    on |= page == MACRO ? DOWN(B_PARA) : 0;
    on |= page == SYSTEM ? DOWN(B_GLOBE) : 0;
    on |= page == AMP ? DOWN(B_FX) : 0;
    on |= faderBank != TONE ? DOWN(B_FBANK) : 0;
    on |= page != HOME ? DOWN(B_KBANK) : 0;
    on |= edit.sound.p[OCTAVE] < 0 ? DOWN(B_OCTDN) : edit.sound.p[OCTAVE] > 0 ? DOWN(B_OCTUP) : 0;
    plat_glow(1);
    plat_leds(on, 0);
    for (int i = 0; i < NPADS; i++)
        plat_pad_rgb(i, padLight(i));
}

static void saveVolume(void) {
    // A flash write pauses the sound, so wait for the last turn and for silence.
    if (!volumeDue || plat_ms() - volumeAt < 2000 || monitor.active || controlsUI.play)
        return;
    volumeDue = 0;
    if (plat_store_save(OBJ_SETTINGS, &bank, sizeof bank))
        say("SAVE FAILED", 0, 900);
}
static void panelInput(void) {
    uint32_t held = plat_buttons();
    if (!started) {
        started = 1;
        startedAt = plat_ms();
        soundLoaded();
    }
    if (receiveProgram()) {
        cancelPrompts();
        soundLoaded();
    }
    checkLibrary();
    if ((askLoad != NO_PAD || askClear) && !confirming())
        cancelPrompts();
    readButtons(held);
    // PATCH brings the PLAY knobs to any page. PARA adds the knob's parameter to the macro.
    int knobs = (held & DOWN(B_PATCH)) ? HOME : page;
    for (int k = 0; k < KNOBS; k++) {
        int delta = plat_enc(EN_K1 + k);
        if (!delta)
            continue;
        faderHint = 0;
        if (held & DOWN(B_PARA) && page != MACRO && page != SAVE_AS) {
            consumed |= DOWN(B_PARA);
            addToMacro(knobTarget(knobs, k));
        } else {
            if (held & DOWN(B_PATCH))
                consumed |= DOWN(B_PATCH);
            turnKnob(knobs, k, delta);
        }
    }
    readPads();
    readKeys(held);
    readFaders();
    controlsUI.wheel = plat_wheel(PLAT_WHEEL_MOD);
    controlsUI.bend = plat_wheel(PLAT_WHEEL_PITCH);
    controlsUI.pedal = plat_pedal();
    publish();
    showLights(held);
    saveVolume();
    saveTuning();
}
