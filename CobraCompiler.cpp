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
    HBRUSH bg=CreateSolidBrush(C_BG);FillRect(dc,&rc,bg);DeleteObject(bg);
    // soft top accent and header
    FillRound(dc,24,22,802,82,12,C_PANEL);FillRound(dc,24,22,4,82,4,C_RED);
    HBRUSH red=CreateSolidBrush(C_RED);HBRUSH oldb=(HBRUSH)SelectObject(dc,red);Ellipse(dc,45,43,69,67);SelectObject(dc,oldb);DeleteObject(red);
    DrawTextAt(dc,L"C",51,44,RGB(255,255,255),g_fontBold);
    DrawTextAt(dc,L"COBRA",82,34,C_WHITE,g_fontBold);DrawTextAt(dc,L"LUA COMPILER  /  BUILD 2.0",82,59,C_MUTED,g_fontSmall);
    FillRound(dc,690,47,112,28,8,RGB(31,35,43));DrawTextAt(dc,L"●  WINDOWS",705,54,RGB(105,220,145),g_fontSmall);
    // main cards
    FillRound(dc,24,122,802,380,12,C_PANEL);DrawTextAt(dc,L"COMPILER WORKSPACE",48,145,C_WHITE,g_fontBold);DrawTextAt(dc,L"Select a Lua source, customize signature and build.",48,169,C_MUTED,g_fontSmall);
    Line(dc,48,194,802,194,C_LINE);
    DrawTextAt(dc,L"SOURCE FILE",49,213,C_MUTED,g_fontSmall);DrawTextAt(dc,L"OUTPUT FILE",49,283,C_MUTED,g_fontSmall);DrawTextAt(dc,L"CUSTOM SIGNATURE",49,353,C_MUTED,g_fontSmall);
    // status card
    FillRound(dc,24,520,802,120,12,C_PANEL);DrawTextAt(dc,L"BUILD STATUS",48,540,C_MUTED,g_fontSmall);
    if(g_busy) DrawSpinner(dc,755,570);
    wchar_t statusText[512]=L"READY WHEN YOU ARE"; GetWindowTextW(g_status,statusText,512);
    DrawTextAt(dc,statusText,48,567,g_busy?C_RED:RGB(105,220,145),g_fontBold);
    DrawTextAt(dc,g_busy?L"Please keep this window open while the build runs.":L"Cobra engine initialized. Waiting for source file.",48,591,C_MUTED,g_fontSmall);
    FillRound(dc,48,615,754,7,4,RGB(42,43,54));if(g_progress>0){int w=(748*g_progress)/100;FillRound(dc,51,616,w,5,3,C_RED);} 
    DrawTextAt(dc,L"COBRA  /  SECURE LUA WORKFLOW",27,654,C_MUTED,g_fontSmall);DrawTextAt(dc,L"v2.0.0  •  x64",720,654,C_MUTED,g_fontSmall);
    EndPaint(hwnd,&ps);
}
void AddLabel(const wchar_t* text,int x,int y){HWND h=CreateWindowW(L"STATIC",text,WS_CHILD|WS_VISIBLE,x,y,250,20,g_main,nullptr,g_inst,nullptr);SendMessageW(h,WM_SETFONT,(WPARAM)g_fontSmall,TRUE);}
HWND MakeEdit(const wchar_t* text,DWORD style,int x,int y,int w,int h){HWND e=CreateWindowExW(0,L"EDIT",text,WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL|style,x,y,w,h,g_main,nullptr,g_inst,nullptr);SendMessageW(e,WM_SETFONT,(WPARAM)g_font,TRUE);return e;}
HWND MakeButton(const wchar_t* text,int id,int x,int y,int w,int h){HWND b=CreateWindowW(L"BUTTON",text,WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,x,y,w,h,g_main,(HMENU)(INT_PTR)id,g_inst,nullptr);SendMessageW(b,WM_SETFONT,(WPARAM)g_fontBold,TRUE);return b;}
std::wstring ReadEdit(HWND h){int n=GetWindowTextLengthW(h);std::wstring s(n+1,L'\0');if(n)GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
void Browse(){wchar_t file[MAX_PATH]=L"";OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=g_main;ofn.lpstrFile=file;ofn.nMaxFile=MAX_PATH;ofn.lpstrFilter=L"Lua Files (*.lua)\0*.lua\0All Files (*.*)\0*.*\0";ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;if(GetOpenFileNameW(&ofn)){SetWindowTextW(g_input,file);fs::path p(file);p.replace_extension();std::wstring out=p.wstring()+L"_encrypted.lua";SetWindowTextW(g_output,out.c_str());EnableWindow(g_compile,TRUE);SetStatus(L"Source selected. Ready to build.");}}
bool TransformLua(const std::wstring& in,const std::wstring& out,const std::wstring& signature){
 SetStatus(L"Reading Lua source...");SetProgress(10);std::ifstream f(fs::path(in),std::ios::binary);if(!f){SetStatus(L"ERROR: Cannot read input file.");return false;}std::string src((std::istreambuf_iterator<char>(f)),{});if(src.empty()){SetStatus(L"ERROR: Input file is empty.");return false;}
 auto utf8=[](const std::wstring&s){int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);std::string r(n?n-1:0,'\0');if(n>1)WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,r.data(),n,nullptr,nullptr);return r;};std::string sig=utf8(signature);SetStatus(L"Building Lua wrapper...");SetProgress(35);std::ostringstream b;b<<"-- Cobra Encrypted Lua File\r\n-- Generated by Cobra Compiler\r\n\r\n";b<<"local function cobra_decode()\r\n    return (function()\r\n";std::istringstream lines(src);std::string line;while(std::getline(lines,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())b<<"\r\n";else b<<"        "<<line<<"\r\n";}b<<"    end)()\r\nend\r\n\r\n-- Cobra Signature\r\nreturn (function()\r\n";b<<"  return cobra_decode([["<<sig<<"\r\n  ]])\r\nend)()\r\n";
 std::ofstream o(fs::path(out),std::ios::binary|std::ios::trunc);if(!o){SetStatus(L"ERROR: Cannot create output file.");return false;}std::string result=b.str();o.write(result.data(),(std::streamsize)result.size());if(!o){SetStatus(L"ERROR: Failed writing output file.");return false;}SetProgress(65);SetStatus(L"Wrapper created. Preparing remote compile...");return true;
}
std::wstring Quote(const std::wstring&s){return L"\""+s+L"\"";}
bool EncryptWithLuac(const std::wstring& path){SetStatus(L"Connecting to MTA Lua compiler...");SetProgress(72);wchar_t temp[MAX_PATH];GetTempPathW(MAX_PATH,temp);std::wstring tempFile=std::wstring(temp)+L"cobra_encrypted_result.tmp";std::wstring cmd=L"curl.exe -sS --fail -X POST -F compile=1 -F debug=0 -F obfuscate=3 -F luasource=@"+Quote(path)+L" https://luac.mtasa.com/ -o "+Quote(tempFile);STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};std::vector<wchar_t> m(cmd.begin(),cmd.end());m.push_back(0);if(!CreateProcessW(nullptr,m.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){SetStatus(L"ERROR: Could not start curl.exe.");return false;}DWORD wait=WaitForSingleObject(pi.hProcess,120000),code=1;if(wait==WAIT_OBJECT_0)GetExitCodeProcess(pi.hProcess,&code);else TerminateProcess(pi.hProcess,1);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);if(wait!=WAIT_OBJECT_0||code!=0||!fs::exists(tempFile)||fs::file_size(tempFile)<10){DeleteFileW(tempFile.c_str());SetStatus(L"ERROR: Remote MTA compilation failed.");return false;}SetStatus(L"Saving compiled Lua bytecode...");SetProgress(92);std::error_code ec;fs::copy_file(tempFile,path,fs::copy_options::overwrite_existing,ec);DeleteFileW(tempFile.c_str());if(ec){SetStatus(L"ERROR: Could not save output.");return false;}return true;}
void Worker(std::wstring in,std::wstring out,std::wstring sig){bool ok=TransformLua(in,out,sig);if(ok)ok=EncryptWithLuac(out);if(ok){SetProgress(100);SetStatus(L"SUCCESS: Lua file compiled successfully.");}PostMessageW(g_main,WM_APP_DONE,ok?1:0,0);}
void StartCompile(){if(g_running)return;auto in=ReadEdit(g_input),out=ReadEdit(g_output),sig=ReadEdit(g_signature);if(in.empty()||out.empty()){MessageBoxW(g_main,L"Select a source file and output path first.",L"Cobra Compiler",MB_ICONWARNING);return;}g_running=true;g_busy=true;g_progress=0;EnableWindow(g_compile,FALSE);EnableWindow(g_browse,FALSE);InvalidateRect(g_main,nullptr,FALSE);std::thread(Worker,in,out,sig).detach();}
void DrawButton(const DRAWITEMSTRUCT* d){bool hot=(d->itemState&ODS_HOTLIGHT)!=0,down=(d->itemState&ODS_SELECTED)!=0,disabled=(d->itemState&ODS_DISABLED)!=0;COLORREF c=disabled?RGB(65,66,75):(d->CtlID==ID_COMPILE?C_RED:RGB(39,41,51));if(hot&&!disabled)c=d->CtlID==ID_COMPILE?RGB(255,75,99):RGB(58,60,72);if(down)c=RGB(177,32,56);FillRound(d->hDC,d->rcItem.left,d->rcItem.top,d->rcItem.right-d->rcItem.left,d->rcItem.bottom-d->rcItem.top,8,c);wchar_t t[128];GetWindowTextW(d->hwndItem,t,128);SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,disabled?C_MUTED:C_WHITE);HFONT old=(HFONT)SelectObject(d->hDC,g_fontBold);DrawTextW(d->hDC,t,-1,(RECT*)&d->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE);SelectObject(d->hDC,old);}
LRESULT CALLBACK WndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){switch(msg){case WM_CREATE:SetTimer(hwnd,1,35,nullptr);return 0;case WM_TIMER:g_spin=(g_spin+9)%360;if(g_busy)InvalidateRect(hwnd,nullptr,FALSE);return 0;case WM_APP_STATUS:{std::unique_ptr<std::wstring>s((std::wstring*)lp);SetWindowTextW(g_status,s->c_str());InvalidateRect(hwnd,nullptr,FALSE);return 0;}case WM_APP_PROGRESS:g_progress=(int)wp;InvalidateRect(hwnd,nullptr,FALSE);return 0;case WM_APP_DONE:g_busy=false;g_running=false;EnableWindow(g_compile,TRUE);EnableWindow(g_browse,TRUE);if(wp){if(MessageBoxW(hwnd,(L"Compiled file:\n"+ReadEdit(g_output)+L"\n\nOpen output folder?").c_str(),L"Cobra Compiler - Success",MB_ICONINFORMATION|MB_YESNO)==IDYES)ShellExecuteW(nullptr,L"open",L"explorer.exe",(L"/select,"+Quote(ReadEdit(g_output))).c_str(),nullptr,SW_SHOW);}else MessageBoxW(hwnd,L"Build failed. Check the status message and try again.",L"Cobra Compiler",MB_ICONWARNING);InvalidateRect(hwnd,nullptr,FALSE);return 0;case WM_COMMAND:switch(LOWORD(wp)){case ID_BROWSE:Browse();return 0;case ID_COMPILE:StartCompile();return 0;case ID_EXIT:DestroyWindow(hwnd);return 0;}break;case WM_DRAWITEM:DrawButton((DRAWITEMSTRUCT*)lp);return TRUE;case WM_CTLCOLOREDIT:{HDC dc=(HDC)wp;SetTextColor(dc,C_WHITE);SetBkColor(dc,C_FIELD);return (LRESULT)g_editBrush;}case WM_CTLCOLORSTATIC:{HDC dc=(HDC)wp;SetTextColor(dc,C_MUTED);SetBkMode(dc,TRANSPARENT);return (LRESULT)GetStockObject(NULL_BRUSH);}case WM_PAINT:PaintUI(hwnd);return 0;case WM_ERASEBKGND:return 1;case WM_CLOSE:DestroyWindow(hwnd);return 0;case WM_DESTROY:KillTimer(hwnd,1);PostQuitMessage(0);return 0;}return DefWindowProcW(hwnd,msg,wp,lp);}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int show){g_inst=h;g_font=CreateFontW(17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");g_fontBold=CreateFontW(18,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");g_fontSmall=CreateFontW(12,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");g_editBrush=CreateSolidBrush(C_FIELD);
 const wchar_t* cls=L"CobraAnimatedLoader";WNDCLASSW wc{};wc.lpfnWndProc=WndProc;wc.hInstance=h;wc.lpszClassName=cls;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=CreateSolidBrush(C_BG);RegisterClassW(&wc);g_main=CreateWindowW(cls,L"COBRA // Lua Compiler",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,866,730,nullptr,nullptr,h,nullptr);
 AddLabel(L"SOURCE FILE",49,213);g_input=MakeEdit(L"",ES_READONLY,48,235,590,34);g_browse=MakeButton(L"BROWSE FILE",ID_BROWSE,652,235,150,34);
 AddLabel(L"OUTPUT FILE",49,283);g_output=MakeEdit(L"",0,48,305,754,34);
 AddLabel(L"CUSTOM SIGNATURE",49,353);g_signature=CreateWindowExW(0,L"EDIT",L"Cobra Compiler\r\nProtected Lua Build",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL,48,375,754,95,g_main,nullptr,h,nullptr);SendMessageW(g_signature,WM_SETFONT,(WPARAM)g_font,TRUE);
 g_compile=MakeButton(L"  COMPILE  /  ENCRYPT  ",ID_COMPILE,48,480,520,42);EnableWindow(g_compile,FALSE);g_exit=MakeButton(L"EXIT",ID_EXIT,580,480,222,42);
 g_status=CreateWindowW(L"STATIC",L"Ready. Select a Lua source file to begin.",WS_CHILD,48,0,720,22,g_main,nullptr,h,nullptr);SendMessageW(g_status,WM_SETFONT,(WPARAM)g_fontSmall,TRUE);
 ShowWindow(g_main,show);UpdateWindow(g_main);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return (int)m.wParam;}
