// The SMK-37 Elite's screen: the sound and page on top, a graph, then all eight knobs.
// app.c includes this in place of the FM-1's lower half.
#pragma once

static int shownPage(void) { return (buttons & DOWN(B_PATCH)) && !browsing ? HOME : page; }
static const char *noteText(int note) {
    static const char *const pitch[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static char text[6];
    if (!note)
        return "Rest";
    const char *from = pitch[note % 12];
    char *to = text;
    while (*from)
        *to++ = *from++;
    int octave = note / 12 - 1;
    if (octave < 0) {
        *to++ = '-';
        octave = -octave;
    }
    *to++ = '0' + octave;
    *to = 0;
    return text;
}
static const char *valueText(int id, int v) {
    static const char *const ranges[] = {"4'", "8'", "16'", "32'"};
    if (id == 6)
        return ranges[v];
    if (id == NOTE)
        return noteText(v);
    if (id == DIRECTION)
        return v ? "Down" : "Up";
    if (id == CHANNEL && !v)
        return "All";
    if (id == SOUND)
        return slotCode(soundLibrary(), soundIndex());
    if (id == 10 || id == 41 || id == MONO)
        return v ? "On" : "Off";
    if (id == TUNE)
        return tuneText();
    return number(v);
}
static int valueOf(int id) {
    return id == VOLUME ? bank.volume : id == TUNE ? bank.tune : id == MACRO_KNOB ? edit.pos : id == SOUND ? soundIndex() : edit.sound.p[id];
}
static const char *nameOf(int id) {
    return id == DIRECTION ? "Order" : id == VOLUME ? "Volume" : id == SOUND ? "Sound" : id == MACRO_KNOB ? "Macro" : label[id];
}
static void drawMiddle(int page) {
    cv_begin(240, 116, PAPER);
    const int8_t *p = edit.sound.p;
    int temporary = (int32_t)(until - plat_ms()) > 0;
    int quickValue = temporary && !notice && focus >= 0;
    if (temporary && notice) {
        centered(120, noticeDetail ? 30 : 42, &FONT_M, notice, INK);
        if (noticeDetail)
            centered(120, 64, &FONT_B, noticeDetail, INK);
        cv_blit(0, 32);
        return;
    }
    if (page == MACRO)
        drawMacro();
    else if (page == SAVE_AS) {
        centered(120, 8, &FONT_B, "SAVE TO", INK);
        centered(120, 28, &FONT_L, slotCode(BROWSE_USER, saveSlot), INK);
        centered(120, 68, &FONT_B, soundName(BROWSE_USER, saveSlot), INK);
        centered(120, 90, &FONT_B, "BT saves   PATCH cancels", INK);
    } else if (page == SEQ) {
        for (int i = 0; i < 16; i++) {
            int h = 2 + edit.sound.sequence[i] * 70 / 127;
            cv_rect(9 + 14 * i, 82 - h, 10, h,
                    i >= p[LENGTH] ? RULE
                    : (controlsUI.play && monitor.step == i) || (!controlsUI.play && i == p[STEP] - 1) ? ORANGE
                                                                                                       : INK);
        }
        if (!quickValue)
            centered(120, 92, &FONT_B, recording ? "RECORD" : controlsUI.play ? "PLAY" : "STOP", INK);
    } else if (page == OSC)
        drawWaves();
    else if (page == FILTER)
        drawTrace(1, !quickValue);
    else if (page == HOME || page == ENV)
        drawEnvelope(!quickValue);
    else
        drawTrace(0, !quickValue);
    if (quickValue)
        drawQuickValue();
    cv_blit(0, 32);
}
static void drawKnob(int page, int k, int x, int y) {
    static const char *const fields[] = {"Target", "Min", "Max", "Curve"}, *const curves[] = {"Lin", "Exp", "Log"};
    int id = knobTarget(page, k), v = 0, lo = 0, hi = 127;
    const char *name, *value;
    if (page == MACRO) {
        Route r = edit.route[macroRoute(k)];
        int field = macroField(k);
        name = fields[field];
        if (field == 0) {
            v = r.id + 1;
            hi = 43;
            value = r.id < 0 ? "Off" : label[r.id];
        } else if (r.id < 0) {
            value = "-";
        } else if (field == 3) {
            v = r.curve;
            hi = 2;
            value = curves[v];
        } else {
            v = field == 1 ? r.lo : r.hi;
            lo = minimum(r.id);
            hi = maximum(r.id);
            value = number(v);
        }
    } else if (page == SAVE_AS && k == 0) {
        name = "Slot";
        v = saveSlot;
        hi = USERS - 1;
        value = slotCode(BROWSE_USER, saveSlot);
    } else if (id < 0)
        return;
    else {
        name = nameOf(id);
        v = valueOf(id);
        value = valueText(id, v);
        if (id == SOUND)
            hi = browseCount(soundLibrary()) - 1;
        else if (id <= TUNE) {
            lo = minimum(id);
            hi = maximum(id);
        }
    }
    int hot = id >= 0 && focus == id && !notice && (int32_t)(until - plat_ms()) > 0;
    centered(x, y, &FONT_XS, name, INK);
    centered(x, y + 14, &FONT_B, value, hot ? ORANGE : INK);
    cv_rect(x - 22, y + 33, 44, 3, RULE);
    if (hi > lo)
        cv_rect(x - 22, y + 33, 44 * (v - lo) / (hi - lo), 3, ORANGE);
}
static void drawPanel(void) {
    int page = shownPage();
    const char *patchName = loadedBank >= 0 ? importedName : sourceName(edit.source);
    cv_begin(240, 32, PAPER);
    cv_text(7, 9, &FONT_XS, slotCode(soundLibrary(), soundIndex()), INK);
    int w = text_w(&FONT_B, title[page]);
    int compact = text_w(&FONT_M, patchName) + w > 182;
    int end = cv_text(35, compact ? 8 : 6, compact ? &FONT_B : &FONT_M, patchName, INK);
    if (dirty)
        disc(end + 4, 11, 2, ORANGE);
    cv_text(232 - w, 8, &FONT_B, title[page], INK);
    cv_rect(8, 29, 224, 1, RULE);
    cv_rect(232 - w, 27, w, 3, ORANGE);
    cv_blit(0, 0);
    drawMiddle(page);
    cv_begin(240, 92, PAPER);
    cv_rect(8, 2, 224, 1, INK);
    for (int k = 0; k < KNOBS; k++) {
        int column = k % 4, x = 33 + 58 * column, y = k < 4 ? 7 : 50;
        if (column)
            cv_rect(x - 29, y + 2, 1, 34, RULE);
        drawKnob(page, k, x, y);
    }
    cv_blit(0, 148);
}
#ifdef PLAT_HOST
static int expectPanel(const char *what, int *got) {
    if (!strcmp(what, "pads_mode"))
        *got = padMode;
    else if (!strcmp(what, "fader_bank"))
        *got = faderBank;
    else if (!strcmp(what, "latch"))
        *got = controlsUI.latch;
    else if (!strcmp(what, "transpose"))
        *got = edit.sound.p[TRANSPOSE];
    else if (!strcmp(what, "octave"))
        *got = edit.sound.p[OCTAVE];
    else if (!strcmp(what, "library"))
        *got = library;
    else if (!strcmp(what, "group"))
        *got = group;
    else if (!strcmp(what, "asking"))
        *got = askLoad != NO_PAD || askClear;
    else if (!strcmp(what, "volume"))
        *got = bank.volume;
    else if (!strcmp(what, "chord_on"))
        *got = edit.sound.p[CHORD];
    else if (!strcmp(what, "bend_range"))
        *got = edit.sound.p[35];
    else if (!strncmp(what, "step", 4))
        *got = edit.sound.sequence[atoi(what + 4) - 1];
    else if (!strncmp(what, "param", 5))
        *got = edit.sound.p[atoi(what + 5)];
    else if (!strncmp(what, "route", 5))
        *got = edit.route[atoi(what + 5)].id;
    else
        return 0;
    return 1;
}
#endif
