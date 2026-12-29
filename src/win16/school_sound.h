/* Optional processing of the game's own PCM, just before playback.
 * The original path never touches this code. Keep frame count, loop timing
 * and format intact. All arithmetic is bounded to signed 32-bit integers. */
#ifndef SCHOOL_SOUND_H
#define SCHOOL_SOUND_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct SchoolMix {
    int mode, low[2];
    unsigned channels, rate, bits;
} SchoolMix;

static int school_mode(void) {
    const char *mode = getenv("SCHOOL_SOUND");
    if (mode && !strcmp(mode, "speech")) return 1;
    if (mode && !strcmp(mode, "night")) return 2;
    return 0;
}

static int school_pcm(SchoolMix *s, void *buffer, size_t bytes) {
    unsigned step = s->bits / 8;
    if (!buffer || !bytes || (s->mode != 1 && s->mode != 2) ||
        (s->bits != 8 && s->bits != 16) || !s->channels || s->channels > 2 ||
        s->rate < 8000 || s->rate > 96000 || bytes % (s->channels * step))
        return 0;
    uint8_t *b = (uint8_t *)buffer;
    int alpha = (int)(6400u * 4096u / (6400u + s->rate));
    unsigned c = 0;
    int changed = 0;
    for (size_t i = 0; i < bytes; i += step) {
        int x;
        if (step == 1) x = ((int)b[i] - 128) * 256;
        else {
            int16_t sample;
            memcpy(&sample, b + i, 2);
            x = sample;
        }
        int y;
        if (s->mode == 1) {
            /* Mild presence shelf above the low-pass band, then a soft knee. */
            s->low[c] += (x - s->low[c]) * alpha / 4096;
            y = x + (x - s->low[c]) * 3 / 8;
            int peak = abs(y);
            if (peak > 24576) {
                int over = peak - 24576;
                peak = 24576 + over * 8191 / (over + 8191);
                y = y < 0 ? -peak : peak;
            }
        } else {
            /* Reduce loud effects more than soft dialogue. */
            y = x * 16000 / (11500 + abs(x));
        }
        if (step == 1) {
            int v = (y + 32768 + 128) / 256;
            if (v > 255) v = 255;
            changed |= b[i] != v;
            b[i] = (uint8_t)v;
        } else {
            int16_t sample = (int16_t)y;
            changed |= x != y;
            memcpy(b + i, &sample, 2);
        }
        if (++c == s->channels) c = 0;
    }
    return changed;
}

static void school_report(const SchoolMix *s, int changed) {
    static int reported;
    if (changed && !reported) {
        reported = 1;
        fprintf(stderr, "[mix] %s applied to %u Hz %u-bit PCM (%u channels)\n",
                s->mode == 1 ? "speech" : "night", s->rate, s->bits, s->channels);
    }
}
#endif
