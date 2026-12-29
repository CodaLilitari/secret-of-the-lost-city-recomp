/* Pure palette tests. No display or original artwork needed. */
#define SCHOOL_NE
#include "school_picture.h"

#define CHECK(test) do { if (!(test)) return __LINE__; } while (0)
int main(void) {
    SchoolTable input = {0}, output = {0};
    input.header.biSize = sizeof(BITMAPINFOHEADER);
    input.header.biBitCount = 4;
    input.colors[1].rgbRed = 255;
    input.colors[1].rgbGreen = 80;
    input.colors[2].rgbRed = 127;
    input.colors[2].rgbGreen = 64;
    input.colors[2].rgbReserved = 42;
    const BITMAPINFO *source = (const BITMAPINFO *)&input;
    CHECK(school_table(&output, source, DIB_PAL_COLORS) == source);
    CHECK(school_table(&output, source, DIB_RGB_COLORS) != source);
    CHECK(output.colors[0].rgbBlue == 0);
    CHECK(output.colors[1].rgbRed == 255 && output.colors[1].rgbGreen == 80);
    CHECK(output.colors[2].rgbRed == 159 && output.colors[2].rgbGreen == 80);
    CHECK(output.colors[2].rgbReserved == 42);
    CHECK(input.colors[2].rgbRed == 127);
    input.header.biClrUsed = 17;
    CHECK(school_table(&output, source, DIB_RGB_COLORS) == source);
    input.header.biBitCount = 24;
    CHECK(school_table(&output, source, DIB_RGB_COLORS) == source);
    input.header.biBitCount = 8;
    input.header.biClrUsed = 0;
    for (int i = 0; i < 256; ++i) input.colors[i].rgbBlue = (BYTE)i;
    CHECK(school_table(&output, source, DIB_RGB_COLORS) != source);
    for (int i = 0; i < 256; ++i) {
        CHECK(output.colors[i].rgbBlue >= i);
        if (i) CHECK(output.colors[i].rgbBlue >= output.colors[i-1].rgbBlue);
    }
    return 0;
}
