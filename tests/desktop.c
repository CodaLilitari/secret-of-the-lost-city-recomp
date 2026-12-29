/* Start only this project's test binary on a new, non-interactive Windows desktop.
   Never switch the input desktop or read screen pixels. Only interact
   with the child process. Check renders inside the guest graphics code. */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static DWORD child;
static char seen[32][350];
static int count;
static unsigned frame;
static int click;
static void post_click(HWND w, int x, int y) {
    LPARAM lp=MAKELPARAM(x,y);
    fprintf(stderr,"[input] scene click %d,%d\n",x,y);
    PostMessageA(w,WM_MOUSEMOVE,0,lp);
    Sleep(100);
    PostMessageA(w,WM_LBUTTONDOWN,MK_LBUTTON,lp);
    Sleep(120);
    PostMessageA(w,WM_LBUTTONUP,0,lp);
}
static BOOL CALLBACK control(HWND w, LPARAM unused) {
    DWORD pid=0;
    char cls[64]={0}, title[96]={0};
    GetWindowThreadProcessId(w,&pid);
    if (pid!=child || !IsWindowVisible(w)) return TRUE;
    GetClassNameA(w,cls,sizeof(cls));
    GetWindowTextA(w,title,sizeof(title));
    RECT rc;
    GetWindowRect(w,&rc);
    MapWindowPoints(NULL,GetAncestor(w,GA_ROOT),(POINT*)&rc,2);
    fprintf(stderr,"[control] %d %s %d,%d %dx%d %s\n",GetDlgCtrlID(w),cls,
        (int)rc.left,(int)rc.top,(int)(rc.right-rc.left),(int)(rc.bottom-rc.top),title);
    return TRUE;
}
static BOOL CALLBACK inspect(HWND w, LPARAM arg) {
    DWORD pid=0;
    char cls[100] = "", text[160] = "", label[350];
    RECT r;
    GetWindowThreadProcessId(w, &pid);
    if (pid != child || !IsWindowVisible(w)) return TRUE;
    GetClassNameA(w, cls, sizeof(cls));
    const char *scene = getenv("E2_SCENE");
    if (!scene) scene="DaSceneWindow";
    if (!arg && click && !strcmp(cls,"DaControlWindow")) {
        const char *cmd=getenv("E2_SCRIPT");
        unsigned t, x, y;
        while (cmd && sscanf(cmd,"%u,%u,%u",&t,&x,&y)==3) {
            if (frame==t && x>=903 && x<=905) {
                HWND c=GetDlgItem(w,(int)y);
                DWORD p=0;
                if (c && GetWindowThreadProcessId(c,&p) && p==child && IsWindowVisible(c)) {
                    fprintf(stderr,"[input] control %u command %u\n",y,x);
                    if (x==903) PostMessageA(c,BM_CLICK,0,0);
                    else if (x==904) for(const char *a="TESTER";*a;a++) PostMessageA(c,WM_CHAR,*a,1);
                    else post_click(c,14,6);
                }
            }
            cmd=strchr(cmd,';');
            if(cmd) cmd++;
        }
    }
    if (!arg && click && !strcmp(cls,scene)) {
        if(frame==14 && GetMenu(w)) {
            HMENU menu=GetMenu(w);
            RECT view;
            GetClientRect(w,&view);
            fprintf(stderr,"[canvas] %ldx%ld\n",view.right,view.bottom);
            for(int i=0;i<GetMenuItemCount(menu);i++) {
                HMENU sub=GetSubMenu(menu,i);
                for(int j=0;j<GetMenuItemCount(sub);j++) {
                    char item[90]={0};
                    if(GetMenuStringA(sub,j,item,sizeof(item),MF_BYPOSITION))
                        fprintf(stderr,"[option] %u %s\n",GetMenuItemID(sub,j),item);
                }
            }
        }
        const char *cmd=getenv("E2_SCRIPT");
        if (cmd) {
            unsigned t, x, y;
            while (sscanf(cmd,"%u,%u,%u",&t,&x,&y)==3) {
                if (frame==t) {
                    if (x==902) {
                        GUITHREADINFO info={sizeof(info)};
                        DWORD pid=0;
                        HWND target=w;
                        if(GetGUIThreadInfo(GetWindowThreadProcessId(w,NULL),&info) && info.hwndFocus) {
                            GetWindowThreadProcessId(info.hwndFocus,&pid);
                            if(pid==child) target=info.hwndFocus;
                        }
                        char cl[80]={0};
                        GetClassNameA(target,cl,sizeof(cl));
                        fprintf(stderr,"[input] typing test player [%s]\n",cl);
                        for (const char *s="TESTER"; *s; ++s) {
                            LPARAM scan=MapVirtualKeyA(*s,MAPVK_VK_TO_VSC)<<16;
                            PostMessageA(target,WM_KEYDOWN,*s,scan|1);
                            PostMessageA(target,WM_KEYUP,*s,scan|0xc0000001);
                        }
                    } else if (x==906) {
                        fprintf(stderr,"[input] title bar close\n");
                        PostMessageA(w,WM_CLOSE,0,0);
                    } else if (x==907) {
                        fprintf(stderr,"[input] menu %u\n",y);
                        PostMessageA(w,WM_COMMAND,y,0);
                    } else if (x==908 || x==909) {
                        PostMessageA(w,x==908?WM_KEYDOWN:WM_KEYUP,y,1);
                    } else if (x==901) {
                        fprintf(stderr,"[input] key %u\n",y);
                        PostMessageA(w,WM_KEYDOWN,y,1);
                        PostMessageA(w,WM_KEYUP,y,0xc0000001);
                    } else if (x < 900) post_click(w,x,y);
                }
                if (!(cmd=strchr(cmd,';'))) break;
                ++cmd;
            }
        }
    }
    GetWindowTextA(w, text, sizeof(text));
    if (!GetWindowRect(w, &r)) return TRUE;
    snprintf(label, sizeof(label), "%p %s %ldx%ld %s", w, cls, r.right-r.left, r.bottom-r.top, text);
    if (arg) {
        PostMessageA(w,WM_CLOSE,0,0);
        return TRUE;
    }
    for (int k=0;k<count;k++) if (!strcmp(label,seen[k])) return TRUE;
    if (count < 32) {
        strcpy_s(seen[count++],sizeof(label),label);
        fprintf(stderr,"[window] %s\n",label);
        if (!strcmp(cls,"DaControlWindow")) EnumChildWindows(w,control,0);
    }
    return TRUE;
}

int main(int argc, char **argv) {
    HDESK desk;
    STARTUPINFOA si = {sizeof(si)};
    PROCESS_INFORMATION pi = {0};
    char name[100];
    DWORD rc=0;
    DWORD limit=argc>1 ? (DWORD)atoi(argv[1]) : 5500;
    if (limit<100 || limit>900000) return 30;
    setvbuf(stderr,NULL,_IONBF,0);
    if (GetFileAttributesA(".disposable-test") == INVALID_FILE_ATTRIBUTES) {
        fprintf(stderr,"[test] use tools/smoke.py to make a disposable game folder\n");
        return 33;
    }
    snprintf(name,sizeof(name),"CityTest-%08lX-%016llX",GetCurrentProcessId(),GetTickCount64());
    desk=CreateDesktopA(name,NULL,NULL,0,GENERIC_ALL,NULL);
    if (!desk || !SetThreadDesktop(desk)) {
        fprintf(stderr,"[test] private desktop failed (%lu)\n",GetLastError());
        return 31;
    }
    if (getenv("E2_NATIVE_PIXELS")) SetProcessDPIAware();
    si.lpDesktop=name;
    si.dwFlags=STARTF_USESTDHANDLES;
    si.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput=GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError=GetStdHandle(STD_ERROR_HANDLE);
    SetHandleInformation(si.hStdError,HANDLE_FLAG_INHERIT,HANDLE_FLAG_INHERIT);
    SetHandleInformation(si.hStdOutput,HANDLE_FLAG_INHERIT,HANDLE_FLAG_INHERIT);
    SetEnvironmentVariableA("E2_TEST","1");
    SetEnvironmentVariableA("PCRECOMP_MUTE","1");

    if (!CreateProcessA(".\\LostCity.exe",NULL,
                        NULL,NULL,TRUE,CREATE_NO_WINDOW,
                        NULL,NULL,&si,&pi)) {
        fprintf(stderr,"[test] could not start game (%lu)\n",GetLastError()); return 32;
    }
    child=pi.dwProcessId;
    ULONGLONG start=GetTickCount64(), next=start+350;
    while (WaitForSingleObject(pi.hProcess,100)==WAIT_TIMEOUT) {
        if (GetTickCount64() >= next) {
            ++frame; next+=500;
            if (getenv("E2_CLICK")) click=1;
        }
        EnumDesktopWindows(desk,inspect,0);
        click=0;
        if (GetTickCount64()-start>limit) {
            fprintf(stderr,"[test] timed interval complete\n");
            EnumDesktopWindows(desk,inspect,1);
            if (WaitForSingleObject(pi.hProcess,950)==WAIT_TIMEOUT) {
                fprintf(stderr,"[test] closing timed test process\n");
                TerminateProcess(pi.hProcess,124);
                WaitForSingleObject(pi.hProcess,2000);
            }
            break;
        }
    }
    GetExitCodeProcess(pi.hProcess,&rc);
    fprintf(stderr,"[test] exit %08lX at %llu ms\n",rc,GetTickCount64()-start);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)rc;
}
