/* Synthetic RIFF with an odd-sized chunk, embedded in another file. */
#include <assert.h>
#include "../src/win16/riff.h"

int main(void) {
    static const unsigned char file[] = {
        'B','A','P','!',
        'R','I','F','F',26,0,0,0,'W','A','V','E',
        'J','U','N','K',1,0,0,0,1,0,
        'd','a','t','a',4,0,0,0,128,128,128,128,
        'd','a','t','a',1,0,0,0,7,0
    };
    FILE *f=tmpfile();
    assert(f && fwrite(file,1,sizeof(file),f)==sizeof(file));
    E2Stream stream={0};
    assert(!e2_riff_open(&stream,f));
    assert(!fseek(f,4,SEEK_SET));
    assert(e2_riff_open(&stream,f));
    assert(ftell(f)==4 && stream.limit==38);
    uint32_t riff[5]={0,0,0x45564157}, data[5]={0x61746164};
    assert(e2_chunk(&stream,riff,NULL,0x20));
    assert(riff[3]==12 && stream.pos==16);
    assert(e2_chunk(&stream,data,riff,0x10));
    assert(data[1]==4 && data[3]==34 && stream.pos==34);
    unsigned char out[8]={0};
    assert(e2_read(&stream,out,8)==4 && out[0]==128 && !out[4]);
    assert(ftell(f)==4 && !e2_chunk(&stream,data,riff,0x10));
    assert(e2_seek(&stream,-4,SEEK_CUR)==34);
    assert(e2_seek(&stream,3,SEEK_SET)==-1);
    assert(e2_seek(&stream,0,SEEK_END)==38);
    assert(!e2_riff_memory(&stream,file+4,33));
    assert(e2_riff_memory(&stream,file+4,sizeof(file)-4));
    assert(e2_chunk(&stream,riff,NULL,0x20));
    assert(e2_chunk(&stream,data,riff,0x10));
    assert(data[3]==30 && e2_read(&stream,out,5)==4);
    assert(!fseek(f,8,SEEK_SET));
    fputc(200,f);
    assert(!fseek(f,4,SEEK_SET));
    assert(!e2_riff_open(&stream,f));
    fclose(f);
    puts("RIFF window, padding, truncation and shared file cursor OK");
}
