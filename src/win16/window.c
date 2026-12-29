/* Built in the backend translation unit for access to Win16 handle tables. */
void USER_GETUPDATERECT(CPU *cpu) {
    RECT area={0};
    HWND w=get_hwnd(b_a16(cpu,6));
    cpu->ax=w && GetUpdateRect(w,&area,b_a16(cpu,0)!=0);
    if (b_a16(cpu,4)) b_rect_write(cpu,b_a16(cpu,4),b_a16(cpu,2),&area);
    b_ret(cpu,8);
}
void USER_GETKEYBOARDSTATE(CPU *cpu) {
    BYTE state[256]={0};
    uint16_t seg=b_a16(cpu,2), off=b_a16(cpu,0);
    cpu->ax=seg && GetKeyboardState(state);
    if (cpu->ax) for (int i=0;i<256;i++) mem_write8(cpu,seg,(uint16_t)(off+i),state[i]);
    b_ret(cpu,4);
}
void KEYBOARD_TOASCII(CPU *cpu) {
    uint16_t keys=b_a16(cpu,8), ko=b_a16(cpu,6);
    uint16_t out=b_a16(cpu,4), off=b_a16(cpu,2);
    BYTE state[256]={0};
    WORD chars[2]={0};
    if (keys) for (int i=0;i<256;i++) state[i]=mem_read8(cpu,keys,(uint16_t)(ko+i));
    int n=ToAscii(b_a16(cpu,12),b_a16(cpu,10),state,chars,b_a16(cpu,0));
    if (out && n) mem_write16(cpu,out,off,chars[0]);
    cpu->ax=(uint16_t)n;
    b_ret(cpu,14);
}
void USER_GETWINDOWTEXTLENGTH(CPU *cpu) {
    HWND w=get_hwnd(b_a16(cpu,0));
    cpu->ax=w ? (uint16_t)GetWindowTextLengthA(w) : 0;
    b_ret(cpu,2);
}
void USER_GETMENUSTRING(CPU *cpu) {
    char text[256]={0};
    HMENU menu=get_hmenu(b_a16(cpu,10));
    uint16_t seg=b_a16(cpu,6), off=b_a16(cpu,4);
    int size=(int16_t)b_a16(cpu,2);
    if (size>(int)sizeof(text)) size=(int)sizeof(text);
    int n=menu && seg && size>0 ?
        GetMenuStringA(menu,b_a16(cpu,8),text,size,b_a16(cpu,0)) : 0;
    if (seg && size>0)
        for (int i=0;i<=n;i++) mem_write8(cpu,seg,(uint16_t)(off+i),text[i]);
    cpu->ax=(uint16_t)n;
    b_ret(cpu,12);
}

/* This port offers keyboard and mouse control. */
void MMSYSTEM_JOYGETNUMDEVS(CPU *cpu) { cpu->ax=0; b_ret(cpu,0); }

/* This US edition stores single-byte Windows strings and DOS 8.3 names. */
void KERNEL_ISDBCSLEADBYTE(CPU *cpu) { cpu->ax=0; b_ret(cpu,2); }
void USER_ANSINEXT(CPU *cpu) {
    cpu->dx=b_a16(cpu,2); cpu->ax=b_a16(cpu,0);
    if (cpu->dx && mem_read8(cpu,cpu->dx,cpu->ax)) cpu->ax++;
    b_ret(cpu,4);
}
void USER_ANSILOWER(CPU *cpu) {
    cpu->dx=b_a16(cpu,2); cpu->ax=b_a16(cpu,0);
    if (!cpu->dx) {
        char c=(char)cpu->al;
        CharLowerBuffA(&c,1);
        cpu->ax=(unsigned char)c;
    } else {
        for (unsigned i=cpu->ax;i<65536;i++) {
            char c=(char)mem_read8(cpu,cpu->dx,(uint16_t)i);
            if (!c) break;
            CharLowerBuffA(&c,1);
            mem_write8(cpu,cpu->dx,(uint16_t)i,(unsigned char)c);
        }
    }
    b_ret(cpu,4);
}
void KEYBOARD_ANSITOOEM(CPU *cpu) {
    char in[260], out[260];
    b_asciiz(cpu,b_a16(cpu,6),b_a16(cpu,4),in,sizeof in);
    cpu->ax=CharToOemBuffA(in,out,(DWORD)strlen(in)+1);
    if (cpu->ax && b_a16(cpu,2))
        for (unsigned i=0;i<=strlen(in);i++)
            mem_write8(cpu,b_a16(cpu,2),(uint16_t)(b_a16(cpu,0)+i),out[i]);
    b_ret(cpu,8);
}
