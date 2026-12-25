#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef struct {
    DWORD rva, checkSize, writeSize;
    const char *before, *after;
} Patch;
static HANDLE logFile;
static WCHAR path[1024];
static BYTE *base;

static void logText(const char *s) {
    if (logFile && logFile!=INVALID_HANDLE_VALUE) {
        DWORD n=0, written;
        while (s[n]) ++n;
        WriteFile(logFile,s,n,&written,NULL);
    }
}
static void logHex(DWORD v) {
    char text[11]="0x00000000";
    for(int i=9;i>=2;--i,v>>=4) text[i]="0123456789ABCDEF"[v&15];
    logText(text);
}
static BOOL option(LPCWSTR section,LPCWSTR key, BOOL fallback) {
    WCHAR s[32];
    GetPrivateProfileStringW(section,key,fallback?L"true":L"false",s,32,path);
    for(int i=0;s[i];i++) if(s[i]>=L'A' && s[i]<=L'Z') s[i]+=32;
    if((s[0]=='1' && !s[1]) || (s[0]=='t' && s[1]=='r' && s[2]=='u' && s[3]=='e' && !s[4])) return TRUE;
    if((s[0]=='0' && !s[1]) || (s[0]=='f' && s[1]=='a' && s[2]=='l' && s[3]=='s' && s[4]=='e' && !s[5])) return FALSE;
    logText("Invalid option value, using default.\r\n");
    return fallback;
}
static void apply(const char *name,BOOL enabled,const Patch *p,unsigned count) {
    DWORD old[3],tmp;
    logText(name);
    if(!enabled){logText(" disabled\r\n");return;}
    if(count>sizeof(old)/sizeof(old[0])){logText(" too many patches\r\n");return;}
    for(unsigned i=0;i<count;i++) {
        for(unsigned j=0;j<p[i].checkSize;j++)
            if(base[p[i].rva+j]!=(BYTE)p[i].before[j]){
                logText(" skipped, unexpected bytes at RVA ");
                logHex(p[i].rva+j);logText("\r\n");return;
            }
    }
    // Acquire every region first. Reverse order restores shared pages correctly.
    unsigned n=0;
    for(;n<count;n++)
        if(!VirtualProtect(base+p[n].rva,p[n].writeSize,PAGE_EXECUTE_READWRITE,&old[n])) break;
    if(n==count){
        for(unsigned i=0;i<n;i++)
            for(unsigned j=0;j<p[i].writeSize;j++) base[p[i].rva+j]=(BYTE)p[i].after[j];
        logText(" applied\r\n");
    } else {
        logText(" skipped, VirtualProtect failed at RVA ");logHex(p[n].rva);logText("\r\n");
    }
    while(n){
        const Patch *q=p+(--n);
        if(!VirtualProtect(base+q->rva,q->writeSize,old[n],&tmp))
            logText("Warning, page protection restore failed\r\n");
        if(!FlushInstructionCache(GetCurrentProcess(),base+q->rva,q->writeSize))
            logText("Warning, cache flush failed\r\n");
    }
}
static void extension(DWORD pos,LPCWSTR ext) {
    for(int i=0;i<4;i++) path[pos+i]=ext[i];
}
static void relativeCall(char *dest,DWORD rva,void (*fn)(void)) {
    dest[0]=(char)0xe8;
    DWORD rel=(DWORD)fn-(DWORD)(base+rva+5);
    __builtin_memcpy(dest+1,&rel,4);
}
// The title menu still controls startup and its fade. Draw the existing
// loading splash during that menu only. Forward the two argument words of
// the game clock verbatim, including on x86 builds with x87 math.
typedef int (__attribute__((thiscall)) *DrawMenu)(void *,DWORD,DWORD,DWORD);
typedef void (__attribute__((thiscall)) *DrawSplash)(void *);
static int __attribute__((thiscall)) drawStartup(void *menu,DWORD lo,DWORD hi,DWORD layer) {
    BYTE *splash=base+0x47c3c60;
    if(menu==base+0x47b7fa8 && *(DWORD*)((BYTE*)menu+0x5c)==0x14 &&
       *(DWORD*)splash && *(DWORD*)(splash+4) &&
       *(DWORD*)(splash+8) && *(DWORD*)(splash+12)) {
        ((DrawSplash)(base+0x152230))(splash);
        return 0;
    }
    return ((DrawMenu)(base+0x1ba0e0))(menu,lo,hi,layer);
}

// Scan only the executable code section. A second match is ambiguous.
// A '?' in the mask ignores one byte of a relocated operand.
static DWORD textStart,textEnd;
static DWORD unique(const char *pattern,const char *mask,DWORD length) {
    DWORD match=0;
    for(DWORD i=textStart;i+length<=textEnd;i++){
        if(base[i]!=(BYTE)pattern[0]) continue;
        DWORD j=1;
        while(j<length && ((mask && mask[j]=='?') || base[i+j]==(BYTE)pattern[j])) ++j;
        if(j!=length) continue;
        if(match) return 0;
        match=i;
    }
    return match;
}
#define FIND(pattern) unique(pattern,NULL,sizeof(pattern)-1)

static void health(void){
    if(!option(L"Patches",L"NoHealthDamage",TRUE)){
        logText("NoHealthDamage disabled\r\n"); return;
    }
    // Preserve the type 3 player check and the original damage sign test.
    // Only the conditional jump after the game-mode comparison changes.
    static const char sig[]="\x83\xf8\x03\x75\x1e\x83\x3d\0\0\0\0\x09"
                            "\x75\x15\x0f\x57\xc0\x66\x0f\x13\x45\x0c\x8b\x4d\xb4\xc7\x81\x8c\x01\0\0\0\0\0\0";
    DWORD site=unique(sig,"xxxxxxx????xxxxxxxxxxxxxxxxxxxxxxxx",sizeof(sig)-1);
    if(!site){logText("NoHealthDamage skipped, missing or ambiguous signature\r\n");return;}
    const Patch patch={site+12,2,2,"\x75\x15","\x90\x90"};
    apply("NoHealthDamage",TRUE,&patch,1);
}

static void intro(const IMAGE_NT_HEADERS32 *nt){
    if(!option(L"Patches",L"SkipIntro",FALSE)){
        logText("SkipIntro disabled\r\n");return;
    }
    // This renderer depends on the checked build's object layout.
    if(nt->FileHeader.TimeDateStamp!=0x625b4ec5 || nt->OptionalHeader.SizeOfImage!=0x47fb000 ||
       textEnd<=0x29a690 || textStart>0x152230){
        logText("SkipIntro skipped, unsupported renderer build\r\n");return;
    }
    static const char title[]="\x83\xf8\x14\x75\x39\x0f\xb6\x85\xcb\xf7\xff\xff\x85\xc0\x74\x2e\x0f\xb6\x0d";
    static const char movie[]="\xc6\x85\x96\xd5\xff\xff\0\x0f\xb6\x85\x96\xd5\xff\xff\x85\xc0\x75\x16\x6a\x01\xe8\x78\xa1\x08\0\x83\xc4\x04";
    static const char draw[]="\xe8\x5c\xfa\xf1\xff\x89\x85\x4c\xf9\xff\xff";
    DWORD t=FIND(title),m=FIND(movie),d=FIND(draw);
    if(!t || !m || d!=0x29a67f || base[d-5]!=0xb9 ||
       *(DWORD*)(base+d-4)!=(DWORD)(base+0x47b7fa8) ||
       *(DWORD*)(base+0x28e4f1)!=(DWORD)(base+0x47c3c60) ||
       base[0x28e4f5]!=0xe8 || *(DWORD*)(base+0x28e4f6)!=0xffec3d36 ||
       base[0x152230]!=0x55 || base[0x1ba0e0]!=0x55){
        logText("SkipIntro skipped, missing, ambiguous or changed renderer signature\r\n");return;
    }
    char call[5];
    relativeCall(call,d,(void (*)(void))drawStartup);
    const Patch group[]={{t+14,5,2,title+14,"\x90\x90"},
                         {m+16,12,2,movie+16,"\xeb\x16"},
                         {d,sizeof(draw)-1,5,draw,call}};
    apply("SkipIntro",TRUE,group,3);
}

static void install(HINSTANCE dll) {
    DWORD n=GetModuleFileNameW(dll,path,1024);
    if(n<5 || n>=1024 || path[n-4]!='.') return;
    extension(n-3,L"ini");
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES){
        static const char defaults[]="[Patches]\r\nNoHealthDamage=true\r\nSkipIntro=false\r\n\r\n[Misc]\r\nLogFile=false\r\n";
        HANDLE ini=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(ini!=INVALID_HANDLE_VALUE){
            DWORD written;
            WriteFile(ini,defaults,sizeof(defaults)-1,&written,NULL);
            CloseHandle(ini);
        }
    }
    if(option(L"Misc",L"LogFile",FALSE)){
        extension(n-3,L"log");
        logFile=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        extension(n-3,L"ini");
    }
    logText("20XX - No Health Damage 1.0.0\r\nLogFile enabled\r\n");
    base=(BYTE*)GetModuleHandleW(NULL);
    if(base){
        IMAGE_NT_HEADERS32 *nt=(void*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
        logText("EXE timestamp ");logHex(nt->FileHeader.TimeDateStamp);
        logText(" image size ");logHex(nt->OptionalHeader.SizeOfImage);logText("\r\n");
        IMAGE_SECTION_HEADER *sec=IMAGE_FIRST_SECTION(nt);
        for(unsigned i=0;i<nt->FileHeader.NumberOfSections;i++,sec++){
            if(!(sec->Characteristics&IMAGE_SCN_MEM_EXECUTE) ||
               !(sec->Characteristics&IMAGE_SCN_MEM_READ) ||
               *(DWORD*)sec->Name!=0x7865742e || sec->Name[4]!='t' || sec->Name[5]) continue;
            textStart=sec->VirtualAddress;
            textEnd=textStart+sec->Misc.VirtualSize;
            if(textStart && textEnd>textStart && textEnd<=nt->OptionalHeader.SizeOfImage){
                health();
                intro(nt);
            }
            break;
        }
    }
    if(logFile && logFile!=INVALID_HANDLE_VALUE) CloseHandle(logFile);
}
BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID reserved){
    (void)reserved;
    if(reason==DLL_PROCESS_ATTACH) install(dll);
    return TRUE;
}
