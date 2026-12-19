// Separate Windows process so the recovery prompt remains usable if the DAW's message thread hangs.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <fstream>
#include <filesystem>
#include <iterator>
namespace fs=std::filesystem;
struct WindowSearch {DWORD pid;HWND window=nullptr;};
static BOOL CALLBACK findWindow(HWND window,LPARAM data){
    auto& found=*reinterpret_cast<WindowSearch*>(data);DWORD pid=0;GetWindowThreadProcessId(window,&pid);
    if(pid==found.pid&&IsWindowVisible(window)&&!GetWindow(window,GW_OWNER)){found.window=window;return FALSE;}
    return TRUE;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR,int){
    int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!args||argc!=4)return 1;
    const DWORD pid=wcstoul(args[1],nullptr,10);fs::path marker=args[2];std::wstring token=args[3];LocalFree(args);
    if(!pid||token.size()!=32||token.find_first_not_of(L"0123456789abcdef")!=std::wstring::npos)return 1;
    HANDLE parent=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_TERMINATE,FALSE,pid);
    if(!parent)return 1;
    wchar_t myName[32768],parentName[32768];DWORD size=32768;
    if(!GetModuleFileNameW(nullptr,myName,32768)||!QueryFullProcessImageNameW(parent,0,parentName,&size)){CloseHandle(parent);return 1;}
    auto app=fs::path(myName).parent_path()/L"PVLSE.exe";
    if(_wcsicmp(app.c_str(),parentName)!=0){CloseHandle(parent);return 1;}
    auto active=[&]{std::ifstream input(marker,std::ios::binary);std::string value{std::istreambuf_iterator<char>(input),{}};return value==std::string(token.begin(),token.end());};
    unsigned stalled=0;bool asked=false;
    for(;;){
        auto status=WaitForSingleObject(parent,1000);
        if(status==WAIT_OBJECT_0)break;
        if(status!=WAIT_TIMEOUT||!active()){CloseHandle(parent);return 0;}
        WindowSearch search{pid};EnumWindows(findWindow,reinterpret_cast<LPARAM>(&search));
        if(!search.window||!IsHungAppWindow(search.window)){stalled=0;asked=false;continue;}
        if(++stalled<45||asked)continue;
        asked=true;
        const int choice=MessageBoxW(nullptr,L"PVLSE lleva más de 45 segundos sin responder. ¿Cerrar la instancia bloqueada y recuperar la última copia? Los cambios posteriores a esa copia se perderán.",L"PVLSE / Recuperación",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING|MB_SETFOREGROUND);
        if(choice==IDYES&&active()&&IsHungAppWindow(search.window)&&WaitForSingleObject(parent,0)==WAIT_TIMEOUT)TerminateProcess(parent,9);
    }
    CloseHandle(parent);
    if(active()){
        STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
        if(CreateProcessW(app.c_str(),nullptr,nullptr,nullptr,FALSE,0,nullptr,app.parent_path().c_str(),&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
    }
    return 0;
}
