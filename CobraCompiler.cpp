// CobraCompiler - Dark animated gaming-loader UI (Win32 / C++17)
// Build (MSVC): cl /nologo /std:c++17 /EHsc /O2 CobraCompiler.cpp /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comctl32.lib comdlg32.lib shell32.lib comdlg32.lib /OUT:CobraCompiler.exe
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <vector>
#include <thread>
#include <memory>
#include <atomic>
#include <algorithm>
#include <cmath>

namespace fs = std::filesystem;
static HINSTANCE g_inst;
static HWND g_main, g_input, g_output, g_signature, g_status, g_compile, g_browse, g_exit;
static HFONT g_font=nullptr, g_fontBold=nullptr, g_fontSmall=nullptr;
static const int ID_BROWSE=1001, ID_COMPILE=1002, ID_EXIT=1003;
static const UINT WM_APP_STATUS=WM_APP+1, WM_APP_PROGRESS=WM_APP+2, WM_APP_DONE=WM_APP+3;
static COLORREF C_BG=RGB(10,11,16), C_PANEL=RGB(19,21,29), C_FIELD=RGB(13,15,22), C_RED=RGB(239,48,78), C_WHITE=RGB(239,240,245), C_MUTED=RGB(137,142,158), C_LINE=RGB(43,46,59);
static int g_progress=0, g_spin=0; static bool g_busy=false; static std::atomic_bool g_running{false};
static HBRUSH g_editBrush=nullptr;

void SetStatus(const std::wstring& s){ if(g_main) PostMessageW(g_main,WM_APP_STATUS,0,(LPARAM)new std::wstring(s)); }
void SetProgress(int p){ if(g_main) PostMessageW(g_main,WM_APP_PROGRESS,(WPARAM)std::clamp(p,0,100),0); }
void DrawTextAt(HDC dc,const wchar_t* s,int x,int y,COLORREF color,HFONT font){ SetTextColor(dc,color); SetBkMode(dc,TRANSPARENT); HFONT old=(HFONT)SelectObject(dc,font); TextOutW(dc,x,y,s,(int)wcslen(s)); SelectObject(dc,old); }
void FillRound(HDC dc,int x,int y,int w,int h,int r,COLORREF color){ HBRUSH b=CreateSolidBrush(color); HPEN p=CreatePen(PS_SOLID,1,color); auto ob=SelectObject(dc,b); auto op=SelectObject(dc,p); RoundRect(dc,x,y,x+w,y+h,r,r); SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(b);DeleteObject(p); }
void Line(HDC dc,int x1,int y1,int x2,int y2,COLORREF c,int width=1){ HPEN p=CreatePen(PS_SOLID,width,c);auto old=(HPEN)SelectObject(dc,p);MoveToEx(dc,x1,y1,nullptr);LineTo(dc,x2,y2);SelectObject(dc,old);DeleteObject(p); }
void DrawSpinner(HDC dc,int cx,int cy){
    HPEN base=CreatePen(PS_SOLID,5,RGB(43,31,40)); auto old=(HPEN)SelectObject(dc,base); HBRUSH hollow=(HBRUSH)GetStockObject(HOLLOW_BRUSH);auto ob=SelectObject(dc,hollow);Ellipse(dc,cx-18,cy-18,cx+18,cy+18);SelectObject(dc,old);DeleteObject(base);
    HPEN arc=CreatePen(PS_SOLID,5,C_RED);old=(HPEN)SelectObject(dc,arc);int a=(g_spin%360);int x1=cx+(int)(18*cos(a*3.14159265/180.0));int y1=cy-(int)(18*sin(a*3.14159265/180.0));MoveToEx(dc,x1,y1,nullptr);int b=a+105;int x2=cx+(int)(18*cos(b*3.14159265/180.0));int y2=cy-(int)(18*sin(b*3.14159265/180.0));LineTo(dc,x2,y2);SelectObject(dc,old);DeleteObject(arc);
}
void PaintUI(HWND hwnd){
    PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);RECT rc;GetClientRect(hwnd,&rc);
