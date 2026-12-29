/* Shadow lift for indexed pictures. Work on a copy of the display palette.
 * Keep black, bright highlights and fully saturated keys fixed. */
#ifndef SCHOOL_PICTURE_H
#define SCHOOL_PICTURE_H
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct SchoolTable {
    BITMAPINFOHEADER header;
    RGBQUAD colors[256];
} SchoolTable;

static int school_light(void) {
    const char *s = getenv("SCHOOL_COLOR");
    return s && !strcmp(s, "light");
}

static void school_colors(RGBQUAD *out, const RGBQUAD *in, UINT count) {
    static int reported;
    int changed = 0;
    for (UINT i = 0; i < count; ++i) {
        unsigned r = in[i].rgbRed, g = in[i].rgbGreen, b = in[i].rgbBlue;
        unsigned peak = r > g ? r : g;
        if (b > peak) peak = b;
        unsigned gain = 512 + (255 - peak);
        out[i].rgbRed = (BYTE)((r * gain + 256) / 512);
        out[i].rgbGreen = (BYTE)((g * gain + 256) / 512);
        out[i].rgbBlue = (BYTE)((b * gain + 256) / 512);
        out[i].rgbReserved = in[i].rgbReserved;
        changed |= (out[i].rgbRed != r || out[i].rgbGreen != g || out[i].rgbBlue != b);
    }
    if (changed && !reported) {
        reported = 1;
        fprintf(stderr, "[picture] shadow lift on %u palette entries\n", count);
    }
}

static const BITMAPINFO *school_table(SchoolTable *tmp, const BITMAPINFO *bi, UINT usage) {
    if (!bi || usage != DIB_RGB_COLORS || bi->bmiHeader.biSize != sizeof(BITMAPINFOHEADER))
        return bi;
    unsigned depth = bi->bmiHeader.biBitCount;
    if (depth != 4 && depth != 8) return bi;
    UINT count = bi->bmiHeader.biClrUsed ? bi->bmiHeader.biClrUsed : 1u << depth;
    if (count > 1u << depth) return bi;
    tmp->header = bi->bmiHeader;
    school_colors(tmp->colors, bi->bmiColors, count);
    return (const BITMAPINFO *)tmp;
}

#endif
