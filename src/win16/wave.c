/* ATSND4 mixes to one PCM device. Keep native WAVEHDRs alive until the
   driver finishes, then deliver completions on the guest thread only. */
#include "school_sound.h"
extern uint16_t recomp_call_guest(uint16_t, uint16_t, const uint16_t *, int);
extern HWND recomp_real_hwnd(uint16_t);
typedef struct E2WaveBlock {
    struct E2WaveBlock *next;
    uint32_t guest;
    WAVEHDR native;
    unsigned char samples[];
} E2WaveBlock;

static struct {
    HWAVEOUT device;
    WAVEFORMATEX format;
    SchoolMix mix;
    uint32_t callback, context, mode, volume;
    E2WaveBlock *head, *tail;
    unsigned writes, completed, retired;
    int pumping, mute;
} e2_wave;

static void e2_wave_flags(CPU *cpu, uint32_t ptr, DWORD clear, DWORD set) {
    unsigned char *h=e2_ptr(cpu,ptr,32);
    if (!h) return;
    DWORD flags;
    memcpy(&flags,h+16,4);
    flags=(flags&~clear)|set;
    memcpy(h+16,&flags,4);
}
static void e2_wave_notify(uint32_t header) {
    uint32_t cb=e2_wave.callback, ctx=e2_wave.context;
    if (e2_wave.mode==CALLBACK_FUNCTION && cb) {
        uint16_t args[]={1,MM_WOM_DONE,(uint16_t)(ctx>>16),(uint16_t)ctx,
                        (uint16_t)(header>>16),(uint16_t)header,0,0};
        recomp_call_guest((uint16_t)(cb>>16),(uint16_t)cb,args,8);
    } else if (e2_wave.mode==CALLBACK_WINDOW) {
        HWND target=recomp_real_hwnd((uint16_t)cb);
        /* Already on the owner thread. Finish the guest notification before
           reset/close can destroy the callback window and free this header. */
        if (target && GetWindowThreadProcessId(target,NULL)==GetCurrentThreadId())
            SendMessageA(target,MM_WOM_DONE,1,header);
    }
}
static void e2_wave_drain(CPU *cpu, int notify) {
    /* Snapshot the tail. A completion can submit another block. */
    E2WaveBlock *last=e2_wave.tail;
    while (e2_wave.head && (e2_wave.head->native.dwFlags & WHDR_DONE)) {
        E2WaveBlock *b=e2_wave.head;
        uint32_t guest=b->guest;
        int done=b==last;
        if (waveOutUnprepareHeader(e2_wave.device,&b->native,sizeof(WAVEHDR))) break;
        e2_wave.head=b->next;
        if (!e2_wave.head) e2_wave.tail=NULL;
        free(b);
        e2_wave_flags(cpu,guest,WHDR_INQUEUE | (notify ? 0 : WHDR_PREPARED),WHDR_DONE);
        e2_wave.completed++;
        if (!notify) e2_wave.retired++;
        if (getenv("E2_TEST") && e2_wave.completed<=3)
            fprintf(stderr,"[audio] done %u\n",e2_wave.completed);
        if (notify) e2_wave_notify(guest);
        if (done) break;
    }
}
void e2_wave_poll(CPU *cpu) {
    if (!e2_wave.head || e2_wave.pumping) return;
    e2_wave.pumping=1;
    e2_wave_drain(cpu,1);
    e2_wave.pumping=0;
}
void MMSYSTEM_WAVEOUTGETNUMDEVS(CPU *cpu) {
    cpu->ax=waveOutGetNumDevs() ? 1 : 0;
    ret(cpu,0);
}
void MMSYSTEM_WAVEOUTOPEN(CPU *cpu) {
    unsigned char *fmt=e2_ptr(cpu,a32(cpu,12),16);
    unsigned char *out=e2_ptr(cpu,a32(cpu,18),2);
    uint32_t flags=a32(cpu,0);
    MMRESULT rc=MMSYSERR_INVALPARAM;
    WAVEFORMATEX w={0};
    if (fmt) memcpy(&w,fmt,16);
    if (e2_wave.device) rc=MMSYSERR_ALLOCATED;
    else if (out && w.wFormatTag==WAVE_FORMAT_PCM && w.nChannels && w.nChannels<=2 &&
             (w.wBitsPerSample==8 || w.wBitsPerSample==16)) {
        rc=waveOutOpen(&e2_wave.device,WAVE_MAPPER,&w,0,0,CALLBACK_NULL);
        if (!rc) {
            e2_wave.format=w;
            e2_wave.mix=(SchoolMix){school_mode(),{0,0},w.nChannels,w.nSamplesPerSec,w.wBitsPerSample};
            e2_wave.mode=flags&CALLBACK_TYPEMASK;
            e2_wave.context=a32(cpu,4);
            e2_wave.callback=a32(cpu,8);
            e2_wave.volume=0xffffffff;
            e2_wave.mute=getenv("PCRECOMP_MUTE") || getenv("E2_TEST");
            out[0]=1; out[1]=0;
        }
    }
    if (getenv("E2_TEST"))
        fprintf(stderr,"[audio] open %u %lu Hz %u bits x%u mode %08X result %u\n",
                w.wFormatTag,w.nSamplesPerSec,w.wBitsPerSample,w.nChannels,flags,rc);
    cpu->ax=(uint16_t)rc;
    ret(cpu,22);
}
void MMSYSTEM_WAVEOUTPREPAREHEADER(CPU *cpu) {
    uint32_t p=a32(cpu,2);
    cpu->ax=MMSYSERR_INVALPARAM;
    if (e2_wave.device && e2_ptr(cpu,p,32)) {
        e2_wave_flags(cpu,p,WHDR_DONE,WHDR_PREPARED);
        cpu->ax=0;
    }
    ret(cpu,8);
}
void MMSYSTEM_WAVEOUTUNPREPAREHEADER(CPU *cpu) {
    uint32_t p=a32(cpu,2);
    for (E2WaveBlock *b=e2_wave.head;b;b=b->next)
        if (b->guest==p) { cpu->ax=WAVERR_STILLPLAYING; ret(cpu,8); return; }
    e2_wave_flags(cpu,p,WHDR_PREPARED,0);
    cpu->ax=0;
    ret(cpu,8);
}
/* Scale the private copy only. Never change the Windows mixer or device volume. */
static int e2_copy_pcm(unsigned char *dst, const unsigned char *src, size_t n) {
    unsigned step=e2_wave.format.wBitsPerSample/8;
    int signal=0;
    for (size_t i=0;i<n;i+=step) {
        unsigned right=e2_wave.format.nChannels==2 && ((i/step)&1);
        unsigned gain=e2_wave.mute ? 0 : (e2_wave.volume>>(right*16))&0xffff;
        if (step==1) {
            int sample=(int)src[i]-128;
            signal|=sample!=0;
            dst[i]=(unsigned char)(128+sample*(int)gain/65535);
        } else {
            int16_t sample;
            memcpy(&sample,src+i,2);
            signal|=sample!=0;
            sample=(int16_t)(sample*(int)gain/65535);
            memcpy(dst+i,&sample,2);
        }
    }
    return signal;
}
static MMRESULT e2_wave_submit(CPU *cpu, uint32_t ptr) {
    unsigned char *hdr=e2_ptr(cpu,ptr,32);
    if (!e2_wave.device || !hdr) return MMSYSERR_INVALPARAM;
    uint32_t data, n, flags;
    memcpy(&data,hdr,4); memcpy(&n,hdr+4,4); memcpy(&flags,hdr+16,4);
    if (!(flags&WHDR_PREPARED)) return WAVERR_UNPREPARED;
    if (flags&WHDR_INQUEUE) return WAVERR_STILLPLAYING;
    unsigned char *src=e2_ptr(cpu,data,n);
    if (!src || !n || n>0x100000 || n%(e2_wave.format.wBitsPerSample/8)) return MMSYSERR_INVALPARAM;
    E2WaveBlock *b=calloc(1,sizeof(*b)+n);
    if (!b) return MMSYSERR_NOMEM;
    b->guest=ptr;
    b->native.lpData=(LPSTR)b->samples;
    b->native.dwBufferLength=n;
    /* Process a private block at its original level before applying local
       volume or test muting. No change to the guest's source or queue. */
    if (e2_wave.mix.mode) {
        memcpy(b->samples,src,n);
        school_report(&e2_wave.mix,school_pcm(&e2_wave.mix,b->samples,n));
        src=b->samples;
    }
    int signal=e2_copy_pcm(b->samples,src,n);
    MMRESULT rc=waveOutPrepareHeader(e2_wave.device,&b->native,sizeof(WAVEHDR));
    if (!rc) {
        rc=waveOutWrite(e2_wave.device,&b->native,sizeof(WAVEHDR));
        if (rc) waveOutUnprepareHeader(e2_wave.device,&b->native,sizeof(WAVEHDR));
    }
    if (rc) { free(b); return rc; }
    if (e2_wave.tail) e2_wave.tail->next=b;
    else e2_wave.head=b;
    e2_wave.tail=b;
    e2_wave_flags(cpu,ptr,WHDR_DONE,WHDR_INQUEUE);
    e2_wave.writes++;
    if (getenv("E2_TEST") && (e2_wave.writes<=10 || !(e2_wave.writes%24)))
        fprintf(stderr,"[audio] queued %u size %u signal %d muted %d\n",e2_wave.writes,n,signal,e2_wave.mute);
    return 0;
}
void MMSYSTEM_WAVEOUTWRITE(CPU *cpu) {
    cpu->ax=(uint16_t)e2_wave_submit(cpu,a32(cpu,2));
    ret(cpu,8);
}
void MMSYSTEM_WAVEOUTRESET(CPU *cpu) {
    MMRESULT rc=waveOutReset(e2_wave.device);
    /* ATSND4:5BA2 resets immediately before close under its mixer lock.
       Retire those headers here. A callback into the locked guest would
       be rejected, leaving it to recover the same header twice. */
    if (!rc) e2_wave_drain(cpu,0);
    cpu->ax=(uint16_t)rc;
    ret(cpu,2);
}
void MMSYSTEM_WAVEOUTCLOSE(CPU *cpu) {
    e2_wave_drain(cpu,0);
    MMRESULT rc=waveOutClose(e2_wave.device);
    if (!rc) e2_wave.device=NULL;
    if (getenv("E2_TEST")) fprintf(stderr,"[audio] close %u, %u written, %u returned, %u reset\n",rc,e2_wave.writes,e2_wave.completed,e2_wave.retired);
    cpu->ax=(uint16_t)rc;
    ret(cpu,2);
}
void MMSYSTEM_WAVEOUTGETID(CPU *cpu) {
    unsigned char *p=e2_ptr(cpu,a32(cpu,0),2);
    if (p) memset(p,0,2);
    cpu->ax=p ? 0 : MMSYSERR_INVALPARAM;
    ret(cpu,6);
}
void MMSYSTEM_WAVEOUTGETVOLUME(CPU *cpu) {
    unsigned char *p=e2_ptr(cpu,a32(cpu,0),4);
    if (p) memcpy(p,&e2_wave.volume,4);
    cpu->ax=p ? 0 : MMSYSERR_INVALPARAM;
    ret(cpu,6);
}
void MMSYSTEM_WAVEOUTSETVOLUME(CPU *cpu) {
    e2_wave.volume=a32(cpu,0);
    cpu->ax=0;
    ret(cpu,6);
}
void MMSYSTEM_WAVEOUTGETERRORTEXT(CPU *cpu) {
    unsigned n=a16(cpu,0);
    char *out=(char *)e2_ptr(cpu,a32(cpu,2),n);
    cpu->ax=out && n ? (uint16_t)waveOutGetErrorTextA(a16(cpu,6),out,n) : MMSYSERR_INVALPARAM;
    ret(cpu,8);
}
void MMSYSTEM_OUTPUTDEBUGSTR(CPU *cpu) {
    char text[256];
    read_asciiz(cpu,a16(cpu,2),a16(cpu,0),text,sizeof text);
    if (getenv("E2_TEST")) fprintf(stderr,"[atsnd] %s\n",text);
    ret(cpu,4);
}
