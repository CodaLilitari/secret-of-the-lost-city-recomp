/* Included from win16_impl.c to use the host's selector-based heap.
   Size and pointer arguments are DWORDs. The callee pops the arguments.
   Only the nine imports of this edition are needed. */
static uint32_t e2_allocated[65536];

static uint16_t e2_alloc(CPU *cpu, uint32_t size) {
    if (size > 0x1000000u) return 0;
    uint16_t sel = galloc(cpu, size ? size : 1);
    if (sel) e2_allocated[sel] = size ? size : 1;
    return sel;
}
static void e2_release(CPU *cpu, uint16_t sel) {
    if (sel && e2_allocated[sel]) {
        e2_allocated[sel] = 0;
        gfree(cpu,sel);
    }
}
void SH30W16_MEMPOOLINIT(CPU *cpu) { cpu->dx=0; cpu->ax=1; ret(cpu,2); }
void SH30W16_MEMPOOLSETPAGESIZE(CPU *cpu) { cpu->ax=1; ret(cpu,6); }
void SH30W16_MEMPOOLSETBLOCKSIZEFS(CPU *cpu) { cpu->ax=1; ret(cpu,6); }
void SH30W16_MEMPOOLCHECK(CPU *cpu) { cpu->ax=1; ret(cpu,4); }
void SH30W16__SHI_ENTERCRITICALSECTION(CPU *cpu) { cpu->ax=1; ret(cpu,0); }
void SH30W16__SHI_LEAVECRITICALSECTION(CPU *cpu) { cpu->ax=1; ret(cpu,0); }
void SH30W16_MEMALLOCPTR(CPU *cpu) {
    cpu->dx=e2_alloc(cpu,a32(cpu,2)); cpu->ax=0; ret(cpu,10);
}
void SH30W16_MEMFREEPTR(CPU *cpu) {
    e2_release(cpu,a16(cpu,2)); cpu->ax=1; ret(cpu,4);
}
void SH30W16_MEMREALLOCPTR(CPU *cpu) {
    uint32_t size = a32(cpu,2);
    uint16_t old = a16(cpu,8);
    uint16_t next = e2_alloc(cpu,size);
    if (next && old && e2_allocated[old]) {
        uint32_t kept = e2_allocated[old] < size ? e2_allocated[old] : size;
        memcpy(cpu->mem+cpu->sel_base[next],cpu->mem+cpu->sel_base[old],kept);
        e2_release(cpu,old);
    }
    cpu->dx=next; cpu->ax=0; ret(cpu,10);
}
static void e2_stop(CPU *cpu, char *text) {
    fprintf(stderr,"[fatal] %s ss=%04X sp=%04X ds=%04X cs=%04X ax=%04X\n",text,cpu->ss,cpu->sp,cpu->ds,cpu->cs,cpu->ax);
    if (getenv("E2_TEST")) {
        extern void dump_fn_ring(int n);
        dump_fn_ring(42);
    }
    exit(35);
}
void KERNEL_FATALAPPEXIT(CPU *cpu) {
    char text[256]; read_asciiz(cpu,a16(cpu,2),a16(cpu,0),text,sizeof text);
    e2_stop(cpu,text);
}
void KERNEL_FATALEXIT(CPU *cpu) { e2_stop(cpu,"FatalExit"); }

#include "dib.c"
#include "mmio.c"
#include "wave.c"
