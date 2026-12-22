#include "app/Caption.h"
#include <QEvent>
#include <QTimer>
#ifdef Q_OS_WIN
#include <QOperatingSystemVersion>
#include <QImage>
#include <windows.h>
#include <dwmapi.h>

namespace {
// Keep the OS non-client area intact. Qt and the Windows shell retain caption
// hit testing, Alt+Space, resizing, Snap, maximize/restore and the button glyphs.
class Caption final : public QObject {
    QWindow *window;
    bool queued=false;
    HICON small=nullptr,large=nullptr;
    int lastSize=0;
    // Some Qt platform backends accept a QIcon without installing HWND icons.
    // Use the same icon group as Explorer, including the pixel-fitted small sizes.
    static HICON loadMark(int size) {
        auto h=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
            MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,LR_DEFAULTCOLOR));
        if(h)return h;
        QImage fallback(":/assets/studio.png");
        return fallback.isNull()?nullptr:fallback.scaled(size,size,Qt::IgnoreAspectRatio,Qt::SmoothTransformation).toHICON();
    }
    void installMark(HWND hwnd){
        const int side=qMax(16,qRound(16*window->devicePixelRatio()));
        auto set=[&](WPARAM kind,HICON &owned,int pixels){
            auto next=owned&&lastSize==side?owned:loadMark(pixels);
            if(!next)return;
            if(reinterpret_cast<HICON>(SendMessageW(hwnd,WM_GETICON,kind,0))!=next)
                SendMessageW(hwnd,WM_SETICON,kind,reinterpret_cast<LPARAM>(next));
            if(owned&&owned!=next)DestroyIcon(owned);
            owned=next;
        };
        set(ICON_SMALL,small,side);
        set(ICON_BIG,large,2*side);
        lastSize=side;
    }
    void refresh() {
        if(!window->handle())return;
        const auto hwnd=reinterpret_cast<HWND>(window->winId());
        installMark(hwnd);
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
            e->type()==QEvent::DevicePixelRatioChange||
            e->type()==QEvent::ApplicationPaletteChange)){
            queued=true;
            QTimer::singleShot(0,this,[this]{queued=false;refresh();});
        }
        return false;
    }
public:
    ~Caption()override {
        if(small)DestroyIcon(small);
        if(large)DestroyIcon(large);
    }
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
    auto markSize=[&](WPARAM kind){
        auto h=reinterpret_cast<HICON>(SendMessageW(hwnd,WM_GETICON,kind,0));
        if(!h)return 0;
        const auto icon=QImage::fromHICON(h);
        int violet=0;
        for(int y=0;y<icon.height();++y)for(int x=0;x<icon.width();++x){
            const auto px=icon.pixel(x,y);
            if(qBlue(px)>190&&qBlue(px)>qGreen(px)+35&&qRed(px)>120)++violet;
        }
        return violet>icon.width()*icon.height()/16?icon.width():0;
    };
    return QString("%1 frame=%2 icons=%3/%4").arg(window->property("captionBackend").toString())
        .arg(system).arg(markSize(ICON_SMALL)).arg(markSize(ICON_BIG));
#else
    Q_UNUSED(window);
    return QStringLiteral("system");
#endif
}
