/* ============================================================================
 *  HTflash.exe  -  NAND dump/write tool chay TREN MAN  (brand: HT / HCF)
 *  Target : WinCE 6.0 ARM  (TeleChips TCC88x)  -  build bang cegcc/mingw32ce
 *  Monitor: Doosan DX140W-ACE Plus clone  (U9/U10)
 *
 *  >>> Ban nay chi #include <windows.h> (co san trong mingw32ce).
 *      Store API (OpenStore/OpenPartition/DSK read) + FWUP deu nap LUC CHAY
 *      bang GetProcAddress -> build duoc voi cegcc ma khong can header CE6. <<<
 *
 *  DUMP  : doc partition -> file .bin tren USB   (AN TOAN, chi doc)
 *  WRITE : FWUP.dll ghi bootloader/OS/uCOM       (NGUY HIEM, chua kiem chung)
 *  PROBE : liet ke store/partition/sector-size   (chay dau tien de hoc may)
 * ==========================================================================*/
#include <windows.h>

/* ---------- Store API: khai bao tay (khong can storemgr.h) ---------------- */
typedef ULONGLONG SECTORNUM;
typedef struct _SG_BUF { PBYTE sb_buf; DWORD sb_len; } SG_BUF;
typedef struct _SG_REQ {
    SECTORNUM sr_start; DWORD sr_num_sec; DWORD sr_num_sg; DWORD sr_status;
    SG_BUF sr_sglist[1];
} SG_REQ;
#define STORENAMESIZE 64
typedef struct _STOREINFO {
    DWORD cbSize; WCHAR szDeviceName[STORENAMESIZE]; WCHAR szStoreName[STORENAMESIZE];
    DWORD dwDeviceClass; DWORD dwDeviceType; BYTE  sdi[128];
    DWORD dwDeviceFlags; SECTORNUM snNumSectors; DWORD dwBytesPerSector;
    SECTORNUM snFreeSectors; SECTORNUM snBiggestPartCreatable;
    FILETIME ftCreated; FILETIME ftLastModified; DWORD dwAttributes;
    DWORD dwPartitionCount; DWORD dwMountCount;
} STOREINFO;
typedef struct _PARTINFO {
    DWORD cbSize; WCHAR szPartitionName[STORENAMESIZE]; WCHAR szFileSys[STORENAMESIZE];
    SECTORNUM snNumSectors; DWORD dwAttributes; FILETIME ftCreated; FILETIME ftLastModified;
    BYTE bPartType;
} PARTINFO;

#ifndef CTL_CODE
#define CTL_CODE(t,f,m,a) (((t)<<16)|((a)<<14)|((f)<<2)|(m))
#endif
#define FILE_DEVICE_DISK 0x00000007
#define METHOD_BUFFERED  0
#define FILE_ANY_ACCESS  0
#define IOCTL_DISK_READ  CTL_CODE(FILE_DEVICE_DISK,0x0300,METHOD_BUFFERED,FILE_ANY_ACCESS)
#define DISK_IOCTL_READ  CTL_CODE(FILE_DEVICE_DISK,0x0004,METHOD_BUFFERED,FILE_ANY_ACCESS)

/* con tro ham nap tu coredll luc chay */
typedef HANDLE (*pfn_OpenStore)(LPCWSTR);
typedef HANDLE (*pfn_FindFirstStore)(STOREINFO*);
typedef BOOL   (*pfn_FindNextStore)(HANDLE,STOREINFO*);
typedef BOOL   (*pfn_FindCloseStore)(HANDLE);
typedef BOOL   (*pfn_GetStoreInfo)(HANDLE,STOREINFO*);
typedef HANDLE (*pfn_OpenPartition)(HANDLE,LPCWSTR);
typedef HANDLE (*pfn_FindFirstPartition)(HANDLE,PARTINFO*);
typedef BOOL   (*pfn_FindNextPartition)(HANDLE,PARTINFO*);
static pfn_OpenStore          p_OpenStore;
static pfn_FindFirstStore     p_FindFirstStore;
static pfn_FindCloseStore     p_FindCloseStore;
static pfn_GetStoreInfo       p_GetStoreInfo;
static pfn_OpenPartition      p_OpenPartition;
static pfn_FindFirstPartition p_FindFirstPartition;
static pfn_FindNextPartition  p_FindNextPartition;

static int load_store_api(void)
{
    HMODULE c = GetModuleHandle(TEXT("coredll.dll"));
    if(!c) c = LoadLibrary(TEXT("coredll.dll"));
    if(!c) return 0;
    p_OpenStore          =(pfn_OpenStore)         GetProcAddress(c,TEXT("OpenStore"));
    p_FindFirstStore     =(pfn_FindFirstStore)    GetProcAddress(c,TEXT("FindFirstStore"));
    p_FindCloseStore     =(pfn_FindCloseStore)    GetProcAddress(c,TEXT("FindCloseStore"));
    p_GetStoreInfo       =(pfn_GetStoreInfo)      GetProcAddress(c,TEXT("GetStoreInfo"));
    p_OpenPartition      =(pfn_OpenPartition)     GetProcAddress(c,TEXT("OpenPartition"));
    p_FindFirstPartition =(pfn_FindFirstPartition)GetProcAddress(c,TEXT("FindFirstPartition"));
    p_FindNextPartition  =(pfn_FindNextPartition) GetProcAddress(c,TEXT("FindNextPartition"));
    return p_OpenStore && p_FindFirstPartition;
}

/* ======================= trang thai UI (toan cuc) ======================== */
#define MAXLOG 80
static HWND     g_hwnd;
static WCHAR    g_log[MAXLOG][96];
static COLORREF g_col[MAXLOG];
static int      g_nlog=0, g_pct=-1, g_sel=0, g_state=0, g_scrW=800, g_scrH=480;
#define C_INFO RGB(0x1f,0x9d,0x4d)
#define C_HIT  RGB(0xF7,0xA8,0x00)
#define C_ERR  RGB(0xe1,0x19,0x1f)
#define C_DIM  RGB(0x8c,0x9a,0xaa)
static HFONT g_fMono,g_fBig;
static DWORD g_secsz=512;

/* WinCE coredll KHONG co TextOut/CreateFont -> dung ExtTextOutW/CreateFontIndirect */
static void htout(HDC h,int x,int y,const WCHAR* s,int n){ ExtTextOutW(h,x,y,0,NULL,s,n,NULL); }
static HFONT htfont(int ht,int weight,int pitch,const WCHAR* face){
    LOGFONT lf; memset(&lf,0,sizeof(lf));
    lf.lfHeight=ht; lf.lfWeight=weight; lf.lfCharSet=DEFAULT_CHARSET; lf.lfPitchAndFamily=(BYTE)pitch;
    lstrcpyn(lf.lfFaceName,face,LF_FACESIZE);
    return CreateFontIndirect(&lf);
}

static void paint(HDC hdc){
    RECT rc; HBRUSH bg; int i,y; HFONT old;
    rc.left=0;rc.top=0;rc.right=g_scrW;rc.bottom=g_scrH;
    bg=CreateSolidBrush(RGB(0x0a,0x0e,0x12));FillRect(hdc,&rc,bg);DeleteObject(bg);
    SetBkMode(hdc,TRANSPARENT);
    {RECT tb=rc;tb.bottom=40;bg=CreateSolidBrush(RGB(0x12,0x16,0x1c));FillRect(hdc,&tb,bg);DeleteObject(bg);}
    old=(HFONT)SelectObject(hdc,g_fBig);
    SetTextColor(hdc,RGB(0xF7,0xA8,0x00));htout(hdc,12,8,TEXT("HT FLASH TOOL  v1.0"),19);
    SetTextColor(hdc,C_DIM);htout(hdc,g_scrW-230,12,TEXT("DX140W-ACE  U9/U10"),18);
    SelectObject(hdc,g_fMono);
    y=52;
    for(i=0;i<g_nlog;++i){SetTextColor(hdc,g_col[i]);htout(hdc,14,y,g_log[i],lstrlen(g_log[i]));y+=20;}
    if(g_pct>=0){RECT b;int w;b.left=14;b.top=g_scrH-54;b.right=g_scrW-80;b.bottom=g_scrH-34;
        bg=CreateSolidBrush(RGB(0x20,0x28,0x32));FillRect(hdc,&b,bg);DeleteObject(bg);
        w=(b.right-b.left)*(g_pct>100?100:g_pct)/100;
        {RECT f=b;f.right=b.left+w;bg=CreateSolidBrush(g_pct>=100?RGB(0x2d,0xc8,0x6e):RGB(0xF7,0xA8,0x00));
         FillRect(hdc,&f,bg);DeleteObject(bg);}
        {WCHAR s[8];int n=wsprintf(s,TEXT("%d%%"),g_pct>100?100:g_pct);
         SetTextColor(hdc,RGB(0xde,0xe6,0xee));htout(hdc,g_scrW-64,g_scrH-54,s,n);}}
    if(g_state==0){const WCHAR* it[3]={TEXT("[1] PROBE  liet ke store/partition  (chay dau tien)"),
                                        TEXT("[2] DUMP   doc U9/U10 -> USB   (AN TOAN)"),
                                        TEXT("[3] WRITE  ghi USB -> U9/U10  (NGUY HIEM)")};
        int k;SetTextColor(hdc,RGB(0xde,0xe6,0xee));
        htout(hdc,14,g_scrH-158,TEXT("[<][>] chon   [Enter] chay   [Esc/Menu] thoat"),44);
        for(k=0;k<3;++k){int yy=g_scrH-132+k*30;
            if(k==g_sel){RECT s;s.left=10;s.top=yy-3;s.right=g_scrW-10;s.bottom=yy+23;
                bg=CreateSolidBrush(RGB(0x1c,0x24,0x2e));FillRect(hdc,&s,bg);DeleteObject(bg);
                SetTextColor(hdc,RGB(0xF7,0xA8,0x00));}else SetTextColor(hdc,RGB(0xc0,0xcb,0xd6));
            htout(hdc,20,yy,it[k],lstrlen(it[k]));}}
    SelectObject(hdc,old);
}
static void ui_line(COLORREF c,const WCHAR* fmt,...){
    WCHAR b[96];va_list ap;va_start(ap,fmt);wvsprintf(b,fmt,ap);va_end(ap);
    if(g_nlog>=MAXLOG){int i;for(i=1;i<MAXLOG;++i){lstrcpy(g_log[i-1],g_log[i]);g_col[i-1]=g_col[i];}g_nlog=MAXLOG-1;}
    lstrcpyn(g_log[g_nlog],b,95);g_col[g_nlog]=c;g_nlog++;
    if(g_hwnd){InvalidateRect(g_hwnd,NULL,FALSE);UpdateWindow(g_hwnd);}
}
static void ui_bar(int p){if(p<0)p=0;g_pct=p;if(g_hwnd){InvalidateRect(g_hwnd,NULL,FALSE);UpdateWindow(g_hwnd);}}

/* ======================= FWUP.dll (WRITE) =============================== */
typedef int (*pfn_s)(const WCHAR*); typedef int (*pfn_v)(void); typedef BYTE (*pfn_p)(void);
static HMODULE g_fwup; static pfn_v FWUP_Init;
static pfn_s FWUP_SaveBootloader,FWUP_SaveOSKernel,FWUP_SaveuCOMCode; static pfn_p FWUP_Prog;
static int load_fwup(void){
    g_fwup=LoadLibrary(TEXT("FWUP.dll"));
    if(!g_fwup){ui_line(C_ERR,TEXT("Khong nap duoc FWUP.dll"));return 0;}
    FWUP_Init          =(pfn_v)GetProcAddress(g_fwup,TEXT("?FWUP_Initialized@@YAHXZ"));
    FWUP_SaveBootloader=(pfn_s)GetProcAddress(g_fwup,TEXT("?FWUP_SaveBootloader@@YAHPB_W@Z"));
    FWUP_SaveOSKernel  =(pfn_s)GetProcAddress(g_fwup,TEXT("?FWUP_SaveOSKernel@@YAHPB_W@Z"));
    FWUP_SaveuCOMCode  =(pfn_s)GetProcAddress(g_fwup,TEXT("?FWUP_SaveuCOMCode@@YAHPB_W@Z"));
    FWUP_Prog          =(pfn_p)GetProcAddress(g_fwup,TEXT("?FWUP_GetProgressStat@@YAEXZ"));
    if(!FWUP_SaveOSKernel){ui_line(C_ERR,TEXT("FWUP thieu export - doi chieu dumpbin"));return 0;}
    if(FWUP_Init)FWUP_Init(); ui_line(C_INFO,TEXT("FWUP.dll san sang")); return 1;
}

/* ======================= PROBE (hoc may - chay dau tien) ================= */
static HANDLE open_main_store(STOREINFO* si){
    HANDLE h=p_OpenStore?p_OpenStore(TEXT("DSK1:")):INVALID_HANDLE_VALUE;
    if(h==INVALID_HANDLE_VALUE && p_FindFirstStore){
        memset(si,0,sizeof(*si));si->cbSize=sizeof(*si);
        HANDLE hf=p_FindFirstStore(si);
        if(hf!=INVALID_HANDLE_VALUE){ui_line(C_INFO,TEXT("Store: %s"),si->szDeviceName);
            h=p_OpenStore?p_OpenStore(si->szDeviceName):INVALID_HANDLE_VALUE;
            if(p_FindCloseStore)p_FindCloseStore(hf);}
    }
    return h;
}
static void do_probe(void){
    STOREINFO si; PARTINFO pi; HANDLE hs;
    if(!load_store_api()){ui_line(C_ERR,TEXT("Khong nap duoc Store API tu coredll"));return;}
    hs=open_main_store(&si);
    if(hs==INVALID_HANDLE_VALUE){ui_line(C_ERR,TEXT("OpenStore loi"));return;}
    memset(&si,0,sizeof(si));si.cbSize=sizeof(si);
    if(p_GetStoreInfo&&p_GetStoreInfo(hs,&si)){
        if(si.dwBytesPerSector)g_secsz=si.dwBytesPerSector;
        ui_line(C_HIT,TEXT("Store=%s  %lu sec x %lu byte"),si.szDeviceName,(DWORD)si.snNumSectors,g_secsz);
    }
    memset(&pi,0,sizeof(pi));pi.cbSize=sizeof(pi);
    if(p_FindFirstPartition(hs,&pi)){
        do{ui_line(C_INFO,TEXT("  part: %-16s %lu sec"),pi.szPartitionName,(DWORD)pi.snNumSectors);}
        while(p_FindNextPartition&&p_FindNextPartition(hs,&pi));
    }else ui_line(C_ERR,TEXT("Khong thay partition"));
    CloseHandle(hs);
    ui_line(C_HIT,TEXT("PROBE xong - bao toi ten/so sector de khoa DUMP"));
}

/* ======================= DUMP (doc, an toan) ============================ */
static int dump_part(HANDLE hs,PARTINFO* pi){
    HANDLE hp,hf; SECTORNUM start,total=pi->snNumSectors; static BYTE buf[64*1024];
    DWORD per,got; WCHAR path[MAX_PATH];
    if(g_secsz==0)g_secsz=512; per=sizeof(buf)/g_secsz;
    hp=p_OpenPartition(hs,pi->szPartitionName);
    if(hp==INVALID_HANDLE_VALUE){ui_line(C_ERR,TEXT("OpenPartition %s loi"),pi->szPartitionName);return 0;}
    wsprintf(path,TEXT("\\Harddisk\\HTDUMP\\%s.bin"),pi->szPartitionName);
    hf=CreateFile(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(hf==INVALID_HANDLE_VALUE){ui_line(C_ERR,TEXT("Tao file loi"));CloseHandle(hp);return 0;}
    ui_line(C_HIT,TEXT(">> DUMP %s (%lu sec)"),pi->szPartitionName,(DWORD)total);
    for(start=0;start<total;start+=per){
        SG_REQ sg;DWORD n=per;if(start+n>total)n=(DWORD)(total-start);
        memset(&sg,0,sizeof(sg));sg.sr_start=start;sg.sr_num_sec=n;sg.sr_num_sg=1;
        sg.sr_sglist[0].sb_buf=buf;sg.sr_sglist[0].sb_len=n*g_secsz;
        if(!DeviceIoControl(hp,IOCTL_DISK_READ,&sg,sizeof(sg),NULL,0,&got,NULL) &&
           !DeviceIoControl(hp,DISK_IOCTL_READ,&sg,sizeof(sg),NULL,0,&got,NULL)){
            ui_line(C_ERR,TEXT("Doc sector %lu loi"),(DWORD)start);CloseHandle(hf);CloseHandle(hp);return 0;}
        WriteFile(hf,buf,n*g_secsz,&got,NULL); ui_bar((int)((start*100)/total));
    }
    ui_bar(100);CloseHandle(hf);CloseHandle(hp);
    ui_line(C_INFO,TEXT("   xong -> %s.bin"),pi->szPartitionName);return 1;
}
static void do_dump(void){
    STOREINFO si; PARTINFO pi; HANDLE hs; int np=0;
    if(!load_store_api()){ui_line(C_ERR,TEXT("Store API loi"));return;}
    CreateDirectory(TEXT("\\Harddisk\\HTDUMP\\"),NULL);
    hs=open_main_store(&si);
    if(hs==INVALID_HANDLE_VALUE){ui_line(C_ERR,TEXT("OpenStore loi"));return;}
    memset(&si,0,sizeof(si));si.cbSize=sizeof(si);
    if(p_GetStoreInfo&&p_GetStoreInfo(hs,&si)&&si.dwBytesPerSector)g_secsz=si.dwBytesPerSector;
    memset(&pi,0,sizeof(pi));pi.cbSize=sizeof(pi);
    if(p_FindFirstPartition(hs,&pi)){do{dump_part(hs,&pi);np++;}while(p_FindNextPartition&&p_FindNextPartition(hs,&pi));}
    CloseHandle(hs);
    if(np)ui_line(C_HIT,TEXT("DUMP XONG %d phan vung -> \\HTDUMP\\"),np);
    else  ui_line(C_ERR,TEXT("Khong dump duoc"));
}

/* ======================= WRITE (ghi, nguy hiem) ========================= */
static int write_one(pfn_s fn,const WCHAR* file,const WCHAR* name){
    WCHAR path[MAX_PATH];BYTE last=255;
    if(!fn)return 1; wsprintf(path,TEXT("\\Harddisk\\HTWRITE\\%s"),file);
    if(GetFileAttributes(path)==0xFFFFFFFF){ui_line(C_INFO,TEXT("bo qua %s (khong co)"),file);return 1;}
    ui_line(C_HIT,TEXT(">> WRITE %s <- %s"),name,file);
    if(fn(path)==0){ui_line(C_ERR,TEXT("   FWUP bao that bai"));return 0;}
    for(;;){BYTE p=FWUP_Prog?FWUP_Prog():100;ui_bar(p);if(p>=100)break;if(p==last)Sleep(50);last=p;Sleep(100);}
    ui_line(C_INFO,TEXT("   xong"));return 1;
}
static void do_write(void){
    int ok=1; ui_line(C_ERR,TEXT("!! GHI CHIP - KHONG NGAT NGUON !!"));
    if(!load_fwup())return;
    ok&=write_one(FWUP_SaveBootloader,TEXT("TCBOOT.ROM"),TEXT("Bootloader"));
    ok&=write_one(FWUP_SaveOSKernel,  TEXT("NK.ROM"),    TEXT("OS Kernel"));
    ok&=write_one(FWUP_SaveuCOMCode,  TEXT("UCOM.BIN"),  TEXT("uCOM Code"));
    if(ok)ui_line(C_HIT,TEXT("WRITE XONG - khoi dong lai"));
    else  ui_line(C_ERR,TEXT("WRITE LOI - KHONG reboot"));
}

/* ======================= cua so / phim ================================= */
static void run_sel(void){
    g_state=1;g_pct=(g_sel==0?-1:0);
    if(g_sel==0)do_probe(); else if(g_sel==1)do_dump(); else do_write();
    g_state=2;g_pct=-1; ui_line(C_DIM,TEXT("[Esc/Menu] thoat, rut USB an toan."));
}
static LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_PAINT:{PAINTSTRUCT ps;HDC hdc=BeginPaint(h,&ps);paint(hdc);EndPaint(h,&ps);return 0;}
    case WM_KEYDOWN:
        if(g_state==0){switch(w){
            case VK_LEFT:case VK_UP:   if(g_sel>0)g_sel--; InvalidateRect(h,0,FALSE);break;
            case VK_RIGHT:case VK_DOWN: if(g_sel<2)g_sel++; InvalidateRect(h,0,FALSE);break;
            case VK_RETURN:case VK_SPACE:case VK_F1:case VK_EXECUTE: run_sel();break;
            case VK_ESCAPE:case VK_F2: PostQuitMessage(0);break;
            default: ui_line(C_DIM,TEXT("(phim VK=0x%02X)"),(DWORD)w);break; }}
        else{ if(w==VK_ESCAPE||w==VK_F2||w==VK_RETURN||w==VK_SPACE)PostQuitMessage(0); }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProc(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE hI,HINSTANCE hP,LPWSTR cmd,int show){
    WNDCLASS wc; MSG msg;
    g_scrW=GetSystemMetrics(SM_CXSCREEN);if(g_scrW<=0)g_scrW=800;
    g_scrH=GetSystemMetrics(SM_CYSCREEN);if(g_scrH<=0)g_scrH=480;
    g_fMono=htfont(16,FW_NORMAL,FIXED_PITCH,TEXT("Courier New"));
    g_fBig =htfont(24,FW_BOLD,DEFAULT_PITCH,TEXT("Tahoma"));
    memset(&wc,0,sizeof(wc));wc.lpfnWndProc=WndProc;wc.hInstance=hI;
    wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);wc.lpszClassName=TEXT("HTFLASH");
    RegisterClass(&wc);
    g_hwnd=CreateWindowEx(0,TEXT("HTFLASH"),TEXT("HT FLASH TOOL"),WS_VISIBLE|WS_POPUP,0,0,g_scrW,g_scrH,NULL,NULL,hI,NULL);
    if(!g_hwnd)return 1;
    ShowWindow(g_hwnd,SW_SHOW);UpdateWindow(g_hwnd);SetForegroundWindow(g_hwnd);
    ui_line(C_INFO,TEXT("San sang. Chay [1] PROBE truoc de hoc may."));
    while(GetMessage(&msg,NULL,0,0)){TranslateMessage(&msg);DispatchMessage(&msg);}
    if(g_fMono)DeleteObject(g_fMono); if(g_fBig)DeleteObject(g_fBig);
    return 0;
}
