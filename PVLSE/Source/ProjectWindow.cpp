#include "ProjectWindow.h"
#if JUCE_WINDOWS
 #include <windows.h>
 #include <shobjidl.h>
#endif

struct ProjectWindow::SavedPlacement {
   #if JUCE_WINDOWS
    WINDOWPLACEMENT window {sizeof(WINDOWPLACEMENT)};
    bool valid = false;
    HMONITOR monitor = nullptr;
   #endif
};

#if JUCE_WINDOWS
namespace {
void markFullscreen(HWND handle, bool enabled)
{
    ITaskbarList2* taskbar = nullptr;
    if (handle && SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER,
                                              IID_PPV_ARGS(&taskbar)))) {
        if (SUCCEEDED(taskbar->HrInit())) taskbar->MarkFullscreenWindow(handle,enabled);
        taskbar->Release();
    }
}
}
#endif

ProjectWindow::ProjectWindow(juce::Colour background, const juce::Image& icon)
    : DocumentWindow("PVLSE",background,allButtons), placement(std::make_unique<SavedPlacement>())
{
    setIcon(icon);
    setUsingNativeTitleBar(true);
    setResizable(true,false);
}
ProjectWindow::~ProjectWindow()
{
    stopTimer();
   #if JUCE_WINDOWS
    if (presentation && getPeer())
        markFullscreen(static_cast<HWND>(getPeer()->getNativeHandle()),false);
   #endif
}
void ProjectWindow::closeButtonPressed() { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
juce::BorderSize<int> ProjectWindow::getBorderThickness()
{
    return presentation ? juce::BorderSize<int>() : DocumentWindow::getBorderThickness();
}
void ProjectWindow::coverDisplay()
{
    if (!getPeer() || isMinimised()) return;
   #if JUCE_WINDOWS
    const auto hwnd=static_cast<HWND>(getPeer()->getNativeHandle());
    MONITORINFO info {sizeof(MONITORINFO)};
    if (!GetMonitorInfoW(placement->monitor,&info)) {
        placement->monitor=MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
        if (!GetMonitorInfoW(placement->monitor,&info)) return;
    }
    RECT current {};
    const auto& target=info.rcMonitor;
    if (!GetWindowRect(hwnd,&current) || !EqualRect(&current,&target))
        SetWindowPos(hwnd,nullptr,target.left,target.top,target.right-target.left,target.bottom-target.top,
                     SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_NOSENDCHANGING);
   #else
    if (auto* display=juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()))
        if (getBounds()!=display->totalArea) setBounds(display->totalArea);
   #endif
}
void ProjectWindow::timerCallback() { if (presentation) coverDisplay(); }

void setPluginOwner(juce::Component& editor,juce::Component* owner)
{
   #if JUCE_WINDOWS
    if(auto* peer=editor.getPeer()){
        HWND parent=owner&&owner->getPeer()?static_cast<HWND>(owner->getPeer()->getNativeHandle()):nullptr;
        SetWindowLongPtrW(static_cast<HWND>(peer->getNativeHandle()),GWLP_HWNDPARENT,reinterpret_cast<LONG_PTR>(parent));
    }
   #else
    editor.setAlwaysOnTop(owner!=nullptr);
   #endif
}
void ProjectWindow::togglePresentation()
{
    if (!getPeer()) return;
    if(rebindEditors)rebindEditors(false);
    juce::ScopeGuard restoreOwners{[this]{if(rebindEditors)rebindEditors(true);}};
    if (!presentation) {
        previousBounds=getBounds();
        previousState=getWindowStateAsString();
        wasMaximised=isFullScreen();
       #if JUCE_WINDOWS
        const auto hwnd=static_cast<HWND>(getPeer()->getNativeHandle());
        placement->valid=GetWindowPlacement(hwnd,&placement->window)!=FALSE;
        placement->monitor=MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
       #endif
        if (wasMaximised) setFullScreen(false);
        presentation=true;
        setUsingNativeTitleBar(false);
        setResizable(false,false);
        setTitleBarHeight(0);
       #if !JUCE_WINDOWS
        setFullScreen(true);
       #endif
        coverDisplay();
        toFront(true);
       #if JUCE_WINDOWS
        markFullscreen(static_cast<HWND>(getPeer()->getNativeHandle()),true);
       #endif
        startTimer(750);
    } else {
        stopTimer();
       #if JUCE_WINDOWS
        markFullscreen(static_cast<HWND>(getPeer()->getNativeHandle()),false);
       #else
        setFullScreen(false);
       #endif
        presentation=false;
        setResizable(true,false);
        setTitleBarHeight(26);
        setUsingNativeTitleBar(true);
       #if JUCE_WINDOWS
        if (placement->valid && SetWindowPlacement(static_cast<HWND>(getPeer()->getNativeHandle()),&placement->window))
            return;
       #endif
        if (wasMaximised) restoreWindowStateFromString(previousState);
        else setBounds(previousBounds);
    }
}
