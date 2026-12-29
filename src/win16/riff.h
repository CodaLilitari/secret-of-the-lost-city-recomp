#ifndef E2_RIFF_H
#define E2_RIFF_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ATSND4 borrows DOS file handles already positioned inside E2CD.RES.
   Keep file-relative MMCKINFO offsets and a private, bounded cursor per sound.
   Both the native host and this release of the game are little endian. */
typedef struct {
    FILE *file;
    long start, pos, limit;
    uint16_t owner, buffer, capacity;
    const unsigned char *memory;
} E2Stream;

static int e2_riff_memory(E2Stream *s, const unsigned char *data, size_t length) {
    uint32_t size;
    if (!data || length<12 || memcmp(data,"RIFF",4) || memcmp(data+8,"WAVE",4)) return 0;
    memcpy(&size,data+4,4);
    if (size<4 || size>length-8 || size>INT32_MAX-8) return 0;
    *s=(E2Stream){.limit=(long)(size+8),.memory=data};
    return 1;
}

static int e2_riff_open(E2Stream *s, FILE *f) {
    uint32_t header[3];
    long base=f ? ftell(f) : -1;
    if (base<0) return 0;
    size_t got=fread(header,1,sizeof(header),f);
    int seek=fseek(f,0,SEEK_END);
    long end=ftell(f);
    if (fseek(f,base,SEEK_SET) || seek || got!=12 || end-base<12 ||
        header[0]!=0x46464952 || header[2]!=0x45564157 || header[1]<4 ||
        header[1]>(uint32_t)(end-base-8)) return 0;
    *s=(E2Stream){f,base,base,base+8+header[1]};
    return 1;
}

static long e2_seek(E2Stream *s, int32_t delta, int whence) {
    if (!s || whence<0 || whence>2) return -1;
    int64_t p=(int64_t)delta+(whence==SEEK_SET ? 0 : whence==SEEK_CUR ? s->pos : s->limit);
    if (p<s->start || p>s->limit) return -1;
    return s->pos=(long)p;
}

static size_t e2_read(E2Stream *s, void *out, size_t n) {
    if (!out) return 0;
    if (n>(size_t)(s->limit-s->pos)) n=(size_t)(s->limit-s->pos);
    if (s->memory) {
        memmove(out,s->memory+s->pos,n);
        s->pos+=(long)n;
        return n;
    }
    long prev=ftell(s->file);
    if (prev<0 || fseek(s->file,s->pos,SEEK_SET)) return 0;
    n=fread(out,1,n,s->file);
    if (fseek(s->file,prev,SEEK_SET)) return 0;
    s->pos+=(long)n;
    return n;
}

/* ckid, cksize, fccType, dwDataOffset, dwFlags */
static int e2_chunk(E2Stream *s, uint32_t *ck, const uint32_t *parent, unsigned flags) {
    if (!s || !ck) return 0;
    long limit=s->limit;
    if (parent) {
        uint64_t end=(uint64_t)parent[3]+parent[1];
        if (end>(uint32_t)limit || s->pos<(long)parent[3]) return 0;
        limit=(long)end;
    }
    while (limit-s->pos>=8) {
        uint32_t item[5]={0};
        if (e2_read(s,item,8)!=8 || item[1]>(uint32_t)(limit-s->pos)) break;
        item[3]=(uint32_t)s->pos;
        if (item[0]==0x46464952 || item[0]==0x5453494c) {
            if (item[1]<4 || e2_read(s,&item[2],4)!=4) break;
        }
        if (!flags || (flags==0x10 && ck[0]==item[0]) ||
            (flags==0x20 && item[0]==0x46464952 && ck[2]==item[2]) ||
            (flags==0x40 && item[0]==0x5453494c && ck[2]==item[2])) {
            memcpy(ck,item,sizeof(item));
            return 1;
        }
        uint32_t next=item[3]+item[1]+(item[1]&1);
        if (next>(uint32_t)limit) break;
        s->pos=(long)next;
    }
    return 0;
}
#endif
