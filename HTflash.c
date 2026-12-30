/* HTflash.c - TEST buoc 2: chi cua so trang + chu. KHONG font, KHONG StoreAPI */
#include <windows.h>

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l){
    switch (m){
    case WM_PAINT:{
        PAINTSTRUCT ps; HDC hdc=BeginPaint(h,&ps);
        RECT rc; HBRUSH bg; rc.left=0;rc.top=0;rc.right=800;rc.bottom=480;
        bg=CreateSolidBrush(RGB(255,255,255)); FillRect(hdc,&rc,bg); DeleteObject(bg);
        SetBkMode(hdc,TRANSPARENT); SetTextColor(hdc,RGB(0,0,0));
        ExtTextOutW(hdc,40,40,0,NULL,TEXT("STEP 1 - WINDOW OK"),18,NULL);
        EndPaint(h,&ps); return 0;}
    case WM_KEYDOWN: if(w==VK_ESCAPE||w==VK_F2)PostQuitMessage(0); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProc(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE hI,HINSTANCE hP,LPWSTR cmd,int show){
    WNDCLASS wc; MSG msg; HWND h;
    int cx=GetSystemMetrics(SM_CXSCREEN); if(cx<=0)cx=800;
    int cy=GetSystemMetrics(SM_CYSCREEN); if(cy<=0)cy=480;
    memset(&wc,0,sizeof(wc));
    wc.lpfnWndProc=WndProc; wc.hInstance=hI;
    wc.hbrBackground=(HBRUSH)GetStockObject(WHITE_BRUSH);
    wc.lpszClassName=TEXT("HTFLASH");
    RegisterClass(&wc);
    h=CreateWindowEx(0,TEXT("HTFLASH"),TEXT("HT FLASH TOOL"),
        WS_VISIBLE|WS_POPUP,0,0,cx,cy,NULL,NULL,hI,NULL);
    if(!h) return 1;
    ShowWindow(h,SW_SHOW); UpdateWindow(h); SetForegroundWindow(h);
    while(GetMessage(&msg,NULL,0,0)){TranslateMessage(&msg);DispatchMessage(&msg);}
    return 0;
}
