/* SPDX-License-Identifier: GPL-3.0-only */
#include "synth.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int word(FILE *file, uint32_t value, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; i++) {
        if (fputc((int)(value & 255u), file) == EOF)
            return -1;
        value >>= 8;
    }
    return 0;
}

static int header(FILE *file, unsigned frames)
{
    return fwrite("RIFF", 1, 4, file) != 4 || word(file, frames * 4 + 36, 4)
        || fwrite("WAVEfmt ", 1, 8, file) != 8 || word(file, 16, 4) || word(file, 1, 2)
        || word(file, 2, 2) || word(file, PRISM_RATE, 4) || word(file, PRISM_RATE * 4, 4)
        || word(file, 4, 2) || word(file, 16, 2)
        || fwrite("data", 1, 4, file) != 4 || word(file, frames * 4, 4);
}

static enum prism_wave parse_wave(const char *name)
{
    static const struct { const char *name; enum prism_wave wave; } names[] = {
        {"sine", PRISM_SINE}, {"tri", PRISM_TRI}, {"saw", PRISM_SAW},
        {"square", PRISM_SQUARE}, {"pulse", PRISM_PULSE},
    };
    for (unsigned i = 0; i < sizeof names / sizeof *names; i++) {
        if (!strcmp(names[i].name, name))
            return names[i].wave;
    }
    return 0;
}

int main(int argc, char **argv)
{
    enum { BLOCK = 256, HOLD = PRISM_RATE, FRAMES = 2 * PRISM_RATE };
    if (argc < 4 || argc > 3 + (int)PRISM_VOICES) {
        fprintf(stderr, "Usage: %s FILE.wav sine|tri|saw|square|pulse NOTE [NOTE ...]\n", argv[0]);
        return 2;
    }
    enum prism_wave wave = parse_wave(argv[2]);
    if (!wave) {
        fprintf(stderr, "Unknown waveform %s\n", argv[2]);
        return 2;
    }
    int notes[PRISM_VOICES];
    for (int i = 3; i < argc; i++) {
        char *end;
        errno = 0;
        long note = strtol(argv[i], &end, 10);
        if (errno || end == argv[i] || *end || note < 0 || note > 127) {
            fprintf(stderr, "Invalid MIDI note %s\n", argv[i]);
            return 2;
        }
        notes[i - 3] = (int)note;
    }

    FILE *file = fopen(argv[1], "wb");
    if (!file) {
        perror(argv[1]);
        return 1;
    }
    struct prism_synth synth = {0};
    struct prism_controls patch = {
        .cutoff = 87, .resonance = 24, .sustain = 75, .decay = 31, .release = 40,
        .osc = {{wave, 0, 0, 65, 40}, {PRISM_SINE, -12, 0, 20, 50}, {PRISM_TRI, 7, 5, 15, 50}},
    };
    struct prism_render_params params;
    prism_prepare(&patch, &params);
    for (int i = 0; i < argc - 3; i++)
        prism_note_on(&synth, i, notes[i], 110, PRISM_VOICES);
    int error = header(file, FRAMES);
    float mix[BLOCK], zero[BLOCK] = {0};
    int32_t pcm[BLOCK * 2u];
    for (unsigned i = 0; i < FRAMES && !error;) {
        if (i == HOLD) {
            for (int j = 0; j < argc - 3; j++)
                prism_note_off(&synth, j, notes[j]);
        }
        unsigned remaining = (i < HOLD ? HOLD : FRAMES) - i;
        unsigned count = remaining < BLOCK ? remaining : BLOCK;
        prism_render_voices(synth.voice, PRISM_VOICES, &params, mix, count);
        prism_output(&synth, pcm, mix, zero, count, 4096, 30, 0);
        for (unsigned j = 0; j < 2u * count && !error; j++)
            error = word(file, (uint16_t)(pcm[j] / 256), 2);
        i += count;
    }
    if (fclose(file) || error) {
        fprintf(stderr, "Failed to write %s\n", argv[1]);
        return 1;
    }
    return 0;
}
