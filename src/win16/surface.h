#include "school_picture.h"

/* GDI_STRETCHDIBITS owns this temporary host BITMAPINFO, released after
   this blit. Only change the display palette of the indexed scene.
   No pixel indices, guest memory, draw-to-bitmap operations or files change. */
static void e2_light(BITMAPINFO *bi, UINT usage) {
    if (!bi || !school_light()) return;
    BITMAPINFOHEADER *h=&bi->bmiHeader;
    if (h->biWidth!=640 || (h->biHeight!=480 && h->biHeight!=-480) ||
        h->biBitCount!=8 || h->biCompression!=BI_RGB ||
        (h->biClrUsed && h->biClrUsed!=256)) return;
    SchoolTable output;
    if (school_table(&output, bi, usage)!=bi)
        memcpy(bi->bmiColors, output.colors, sizeof output.colors);
}

/* Diagnostic probe. Read only the guest's own 8-bit DIB at submission.
   No desktop, screen or other process is a source of pixels. */
static void e2_surface(const BITMAPINFO *bi, const void *pixels, UINT usage) {
    static int last, n;
    static ULONGLONG base;
    if (!getenv("E2_TEST") || !bi || !pixels) return;
    const BITMAPINFOHEADER *h = &bi->bmiHeader;
    if (n++ < 5)
        fprintf(stderr, "[surface] game %ldx%ld depth %u colours %lu type %lu usage %u\n",
                h->biWidth,h->biHeight,h->biBitCount,h->biClrUsed,h->biCompression,usage);
    if (h->biSize!=40 || h->biBitCount!=8 || h->biCompression!=BI_RGB ||
        (h->biClrUsed && h->biClrUsed!=256) || usage!=DIB_RGB_COLORS ||
        (h->biWidth < 320 || h->biWidth > 800) || (h->biHeight!=480 && h->biHeight!=-480)) return;
    if (!base) base = GetTickCount64();
    int frame = (int)((GetTickCount64()-base)/500) + 1;
    if (frame==last) return;
    last=frame;
    int used[256]={0}, distinct=0;
    const uint8_t *p = pixels;
    unsigned length = ((h->biWidth+3)&~3u)*480;
    for (unsigned j=0;j<length;j++) if(!used[p[j]]++) distinct++;
    /* Fingerprint only the operator and level fields in the status bar. */
    uint32_t status=2166136261u;
    if (h->biWidth==640) for (int y=0;y<17;y++) {
        unsigned start=640*(h->biHeight>0 ? y : 479-y);
        for (unsigned x=0;x<153;x++) status=(status^p[start+x])*16777619u;
    }
    fprintf(stderr, "[surface] sample %d distinct %d status %08X\n",frame,distinct,status);
    const char *dir=getenv("E2_CAPTURE_DIR"), *list=getenv("E2_FRAMES");
    if (!dir || !list) return;
    while (atoi(list)!=frame) {
        if (!(list=strchr(list,','))) return;
        list++;
    }
    char file[MAX_PATH];
    int len=snprintf(file,sizeof(file),"%s\\%03d-guest.bmp",dir,frame);
    FILE *out=len>0 && len<MAX_PATH ? fopen(file,"wbx") : NULL;
    if (!out) return;
    BITMAPFILEHEADER meta={0};
    meta.bfType=0x4d42;
    meta.bfOffBits=sizeof(meta)+40+1024;
    meta.bfSize=meta.bfOffBits+length;
    fwrite(&meta,sizeof(meta),1,out); fwrite(bi,40+1024,1,out);
    fwrite(pixels,length,1,out);
    fclose(out);
}
