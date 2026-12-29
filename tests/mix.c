/* Build with any C11 compiler and -Iwin32 (or -Isrc/win16).
 * No game, device or WAV files are needed. */
#include "school_sound.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "failed at %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void) {
    int16_t original[] = {0, 0, 4096, 0, 0, 0, -32768, 0, 32767, 0, 0, 0};
    int16_t whole[12], split[12];
    SchoolMix left = {1, {0, 0}, 2, 22050, 16}, right = left;
    memcpy(whole, original, sizeof whole);
    memcpy(split, original, sizeof split);
    CHECK(school_pcm(&left, whole, sizeof whole));
    CHECK(school_pcm(&right, split, 3 * 4));
    CHECK(school_pcm(&right, split + 6, 3 * 4));
    CHECK(!memcmp(split, whole, sizeof whole));
    CHECK(whole[2] > 4096 && whole[6] > -32768 && whole[8] < 32767);
    for (int i = 1; i < 12; i += 2) CHECK(!whole[i]);

    SchoolMix night = {2, {0, 0}, 1, 44100, 16};
    int16_t peaks[] = {-32768, -1000, 0, 1000, 32767};
    CHECK(school_pcm(&night, peaks, sizeof peaks));
    CHECK(peaks[0] > -12000 && peaks[4] < 12000 && peaks[2] == 0);
    CHECK(peaks[3] > 1000 && peaks[1] == -peaks[3]);

    uint8_t wave[] = {128, 16, 255, 82, 0, 128};
    uint8_t copy[sizeof wave];
    SchoolMix mono = {0, {0,0}, 1, 11025, 8};
    memcpy(copy, wave, sizeof wave);
    CHECK(!school_pcm(&mono, copy, sizeof wave));
    CHECK(!memcmp(wave, copy, sizeof wave));
    mono.mode = 1;
    CHECK(school_pcm(&mono, copy, sizeof wave));
    CHECK(copy[0] == 128 && memcmp(wave, copy, sizeof wave));
    memcpy(copy, wave, sizeof wave);
    mono.mode = 2;
    CHECK(school_pcm(&mono, copy, sizeof wave));
    CHECK(copy[0] == 128 && copy[2] < 200 && copy[4] > 70);
    SchoolMix bad = {1, {0, 0}, 1, 22050, 24};
    CHECK(!school_pcm(&bad, wave, 6));
    CHECK(!school_pcm(&night, wave, 5));
    puts("Original, speech and night PCM checks passed");
    return 0;
}
