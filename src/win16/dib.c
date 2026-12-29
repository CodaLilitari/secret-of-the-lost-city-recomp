/* Atlas uses Win3.x's DIB driver to draw labels on packed, bottom-up
   bitmaps. A DC borrows the dib pixels. The guest owns the allocation. */
void GDI_CREATEDC(CPU *cpu) {
    char name[64]={0};
    read_asciiz(cpu,a16(cpu,14),a16(cpu,12),name,sizeof name);
    uint16_t sg=a16(cpu,2), off=a16(cpu,0);
    uint32_t addr=seg_off(cpu,sg,off);
    cpu->ax=0;
    ret(cpu,16);
    if (_stricmp(name,"DIB") || !sg || addr>cpu->mem_size-sizeof(BITMAPINFOHEADER)) return;
    BITMAPINFOHEADER h;
    memcpy(&h,cpu->mem+addr,sizeof h);
    if (getenv("E2_TEST")) {
        static unsigned n;
        if (n++<6) fprintf(stderr,"[dibdc] %lux%ld bpp=%u palette=%lu header=%lu\n",
                           (unsigned long)h.biWidth,h.biHeight,h.biBitCount,h.biClrUsed,h.biSize);
    }
    if (h.biSize!=40 || h.biWidth<1 || h.biWidth>4096 ||
        !h.biHeight || h.biHeight < -4096 || h.biHeight>4096 ||
        h.biBitCount!=8 || h.biPlanes!=1 || h.biCompression!=BI_RGB ||
        h.biClrUsed>256) return;
    int w=h.biWidth, height=abs(h.biHeight), colors=h.biClrUsed ? h.biClrUsed : 256;
    uint32_t pixel=addr+40+colors*4;
    if (pixel>cpu->mem_size || ((w+3)&~3u)*height>cpu->mem_size-pixel) return;
    int d=0, i=0;
    while (d<WING_DC_MAX && g_wingdc_used[d]) d++;
    while (i<g_nwing && g_wing[i].hbm) i++;
    if (d==WING_DC_MAX || i>=64) return;
    if (i>=g_nwing) g_nwing=i+1;
    g_wing[i].hbm=(uint16_t)(0x3100+i);
    g_wing[i].dib=pixel;
    g_wing[i].w=w; g_wing[i].h=height; g_wing[i].bpp=8;
    g_wing[i].topdown=h.biHeight<0;
    memcpy(g_wing[i].pal,cpu->mem+addr+40,colors*4);
    g_wingdc_used[d]=1;
    cpu->ax=(uint16_t)(WING_DC_HANDLE+d);
    wing_select(cpu->ax,g_wing[i].hbm);
}
