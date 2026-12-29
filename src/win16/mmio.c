/* Compiled in win16_impl.c. Access only the game's already-open DOS handle.
   Never pass a Win16 pointer, structure or file handle directly to WinMM. */
#include "riff.h"
#include <mmsystem.h>

static E2Stream e2_files[64];
static unsigned char *e2_ptr(CPU *cpu, uint32_t ptr, size_t size) {
    uint16_t sel=(uint16_t)(ptr>>16);
    if (!sel || cpu->sel_base[sel]==RECOMP_GUARD_BASE) return NULL;
    uint64_t addr=(uint64_t)cpu->sel_base[sel]+(uint16_t)ptr;
    return addr<=cpu->mem_size && size<=cpu->mem_size-addr ? cpu->mem+addr : NULL;
}
static void e2_long(CPU *cpu, int32_t value, int pop) {
    cpu->ax=(uint16_t)value;
    cpu->dx=(uint16_t)((uint32_t)value>>16);
    ret(cpu,pop);
}
void KERNEL_ISBADREADPTR(CPU *cpu) {
    cpu->ax=e2_ptr(cpu,a32(cpu,2),a16(cpu,0))==NULL;
    ret(cpu,6);
}
static E2Stream *e2_file(uint16_t index) {
    E2Stream *s=index && index<64 ? &e2_files[index] : NULL;
    return s && (s->memory || (s->file && lfile(s->owner)==s->file)) ? s : NULL;
}
static unsigned e2_audio_log;
void MMSYSTEM_MMIOOPEN(CPU *cpu) {
    uint16_t result=0;
    unsigned char *info=e2_ptr(cpu,a32(cpu,4),66);
    if (info && !a32(cpu,8) && !(a32(cpu,0)&3)) {
        uint16_t owner;
        uint32_t size, ptr;
        memcpy(&owner,info+44,2);
        memcpy(&size,info+16,4);
        memcpy(&ptr,info+20,4);
        for (int i=1;i<64;i++) {
            E2Stream *s=&e2_files[i];
            if (s->file || s->memory) continue;
            if (!memcmp(info+4,"MEM ",4)) {
                if (!e2_riff_memory(s,e2_ptr(cpu,ptr,size),size)) break;
            } else if (memcmp(info+4,"DOS ",4) || !e2_riff_open(s,lfile(owner))) break;
            s->owner=owner;
            s->capacity=size && size<=0xf000 ? (uint16_t)size : 0xf000;
            result=(uint16_t)i;
            if (getenv("E2_TEST") && e2_audio_log++<12)
                fprintf(stderr,"[audio] RIFF %ld bytes at %ld\n",s->limit-s->start,s->start);
            break;
        }
    }
    if (info) {
        uint16_t error=result ? 0 : MMIOERR_CANNOTOPEN;
        memcpy(info+12,&error,2);
    }
    cpu->ax=result;
    ret(cpu,12);
}
void MMSYSTEM_MMIOCLOSE(CPU *cpu) {
    uint16_t index=a16(cpu,2);
    E2Stream *s=index && index<64 ? &e2_files[index] : NULL;
    cpu->ax=MMSYSERR_INVALHANDLE;
    if (s && (s->file || s->memory)) {
        if (s->buffer) gfree(cpu,s->buffer);
        memset(s,0,sizeof(*s));
        cpu->ax=0;
    }
    ret(cpu,4);
}
void MMSYSTEM_MMIOSEEK(CPU *cpu) {
    E2Stream *s=e2_file(a16(cpu,6));
    e2_long(cpu,e2_seek(s,(int32_t)a32(cpu,2),a16(cpu,0)),8);
}
void MMSYSTEM_MMIOREAD(CPU *cpu) {
    E2Stream *s=e2_file(a16(cpu,8));
    uint32_t n=a32(cpu,0);
    unsigned char *buf=e2_ptr(cpu,a32(cpu,4),n);
    e2_long(cpu,s && buf ? (int32_t)e2_read(s,buf,n) : -1,10);
}
void MMSYSTEM_MMIODESCEND(CPU *cpu) {
    E2Stream *s=e2_file(a16(cpu,10));
    unsigned char *dst=e2_ptr(cpu,a32(cpu,6),20);
    unsigned char *src=e2_ptr(cpu,a32(cpu,2),20);
    uint32_t chunk[5], parent[5];
    cpu->ax=MMIOERR_CHUNKNOTFOUND;
    if (dst && (!a32(cpu,2) || src)) {
        memcpy(chunk,dst,20);
        if (src) memcpy(parent,src,20);
        if (e2_chunk(s,chunk,src ? parent : NULL,a16(cpu,0))) {
            memcpy(dst,chunk,20);
            cpu->ax=0;
        }
    }
    ret(cpu,12);
}
void MMSYSTEM_MMIOASCEND(CPU *cpu) {
    E2Stream *s=e2_file(a16(cpu,6));
    unsigned char *src=e2_ptr(cpu,a32(cpu,2),20);
    cpu->ax=MMIOERR_CANNOTSEEK;
    if (s && src) {
        uint32_t ck[5];
        memcpy(ck,src,20);
        uint64_t end=(uint64_t)ck[3]+ck[1]+(ck[1]&1);
        if (end<=(uint32_t)s->limit && e2_seek(s,(int32_t)end,SEEK_SET)>=0) cpu->ax=0;
    }
    ret(cpu,8);
}
/* ATSND4 compares pchNext and pchEndRead before requesting the next block.
   Materialize a window in guest memory only when that direct access is used. */
static void e2_info(CPU *cpu, int advance) {
    uint16_t id=a16(cpu,6);
    E2Stream *s=e2_file(id);
    unsigned char *info=e2_ptr(cpu,a32(cpu,2),66);
    cpu->ax=MMIOERR_CANNOTREAD;
    if (s && info && !a16(cpu,0)) {
        if (!s->buffer) s->buffer=galloc(cpu,s->capacity);
        uint32_t buf=(uint32_t)s->buffer<<16;
        unsigned char *out=e2_ptr(cpu,buf,s->capacity);
        if (out) {
            if (advance) {
                uint32_t base, next;
                memcpy(&base,info+36,4);
                memcpy(&next,info+24,4);
                if (next>=buf && next-buf<=s->capacity && base<=(uint32_t)s->limit)
                    e2_seek(s,(int32_t)(base+(next-buf)),SEEK_SET);
            }
            long pos=s->pos;
            uint32_t end=buf+(uint32_t)e2_read(s,out,s->capacity);
            uint32_t view[]={s->capacity,buf,buf,end,buf+s->capacity,(uint32_t)pos,(uint32_t)s->pos};
            s->pos=pos;
            memset(info,0,66);
            memcpy(info+4,s->memory ? "MEM " : "DOS ",4);
            memcpy(info+16,view,sizeof(view));
            memcpy(info+44,&s->owner,2);
            memcpy(info+64,&id,2);
            cpu->ax=0;
        }
    }
    ret(cpu,8);
}
void MMSYSTEM_MMIOGETINFO(CPU *cpu) { e2_info(cpu,0); }
void MMSYSTEM_MMIOADVANCE(CPU *cpu) { e2_info(cpu,1); }
