#include "app/Caption.h"
#include <QEvent>
#include <QTimer>
#ifdef Q_OS_WIN
#include <QOperatingSystemVersion>
#include <windows.h>
#include <dwmapi.h>

namespace {
// Keep the OS non-client area intact. Qt and the Windows shell retain caption
// hit testing, Alt+Space, resizing, Snap, maximize/restore and the button glyphs.
class Caption final : public QObject {
    QWindow *window;
    bool queued=false;
    void refresh() {
        if(!window->handle())return;
        const auto hwnd=reinterpret_cast<HWND>(window->winId());
        HIGHCONTRASTW hc{};hc.cbSize=sizeof(hc);
        const bool contrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&
                             (hc.dwFlags&HCF_HIGHCONTRASTON);
        const int build=QOperatingSystemVersion::current().microVersion();
        BOOL dark=contrast?FALSE:TRUE;
        // Win10 1809 and 1903/09 use attribute 19. Later Win10 builds use 20.
        const DWORD primary=(build>=17763&&build<18985)?19:20;
        DWORD used=primary;
        HRESULT hr=DwmSetWindowAttribute(hwnd,used,&dark,sizeof(dark));
        if(FAILED(hr)&&build>=17763&&build<22000){
            used=primary==20?19:20;
            hr=DwmSetWindowAttribute(hwnd,used,&dark,sizeof(dark));
        }
        // Some Win10 builds choose the active caption colors through user32.
        // This optional per-window entry point is absent on some versions.
        bool composition=false;
        if(build>=18362&&build<22000&&!contrast){
            struct AttributeData {int key;void *value;SIZE_T size;};
            using SetAttribute=BOOL(WINAPI *)(HWND,AttributeData *);
            auto setAttribute=reinterpret_cast<SetAttribute>(
                GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetWindowCompositionAttribute"));
            if(setAttribute){
                AttributeData data{26,&dark,sizeof(dark)}; // WCA_USEDARKMODECOLORS
                composition=setAttribute(hwnd,&data)!=FALSE;
            }
        }
        // Explicit caption/text RGB attributes exist only on Windows 11.
        // On Windows 10 dark mode supplies the contrasting native button set.
        if(build>=22000){
            COLORREF bg=contrast?0xffffffffu:RGB(16,16,18);
            COLORREF fg=contrast?0xffffffffu:RGB(242,242,244);
            DwmSetWindowAttribute(hwnd,35,&bg,sizeof(bg));
            DwmSetWindowAttribute(hwnd,36,&fg,sizeof(fg));
        }
        window->setProperty("captionBackend",contrast?QStringLiteral("system contrast"):
            SUCCEEDED(hr)?QString("native DWM %1").arg(used):
            composition?QStringLiteral("native Win10 colors"):QStringLiteral("system default"));
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_NOCHILDREN);
    }
    bool eventFilter(QObject *obj,QEvent *e)override {
        if(obj==window&&!queued&&(e->type()==QEvent::Show||e->type()==QEvent::WinIdChange||
            e->type()==QEvent::ThemeChange||e->type()==QEvent::WindowActivate||
            e->type()==QEvent::ApplicationPaletteChange)){
            queued=true;
            QTimer::singleShot(0,this,[this]{queued=false;refresh();});
        }
        return false;
    }
public:
    explicit Caption(QWindow *w):QObject(w),window(w){w->installEventFilter(this);refresh();}
};
}
#endif

void installCaption(QWindow *window){
#ifdef Q_OS_WIN
    new Caption(window);
#else
    Q_UNUSED(window);
#endif
}

QString captionStatus(QWindow *window){
#ifdef Q_OS_WIN
    const auto hwnd=reinterpret_cast<HWND>(window->winId());
    const auto flags=GetWindowLongPtrW(hwnd,GWL_STYLE);
    const auto required=WS_CAPTION|WS_THICKFRAME|WS_SYSMENU|WS_MAXIMIZEBOX|WS_MINIMIZEBOX;
    const bool system=(flags&required)==required&&GetSystemMenu(hwnd,FALSE);
    return QString("%1 frame=%2").arg(window->property("captionBackend").toString()).arg(system);
#else
    Q_UNUSED(window);
    return QStringLiteral("system");
#endif
}
