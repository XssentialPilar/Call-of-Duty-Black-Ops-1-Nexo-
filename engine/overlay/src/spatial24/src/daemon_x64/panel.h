#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../layouts/layouts.h"
#include "../common/shared_memory_ipc.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <thread>

namespace spatial24 {

// Optional companion, separate from the engine window. Only its own HWND
// handles keys. All GDI, clock and message work stays on the UI thread.
struct Panel {
    Panel() = default;
    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;
    ~Panel() { stop(); }

    bool start(const Layout& d) {
        if (thread_.joinable() || d.count > MaxPins) return false;
        layout_ = d;
        compact_ = false;
        quit_.store(false);
        last_ = tick_ = 0;
        display_ = {};
        ready_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!ready_) return false;
        try { thread_ = std::thread(&Panel::run, this); }
        catch (...) { CloseHandle(ready_); return false; }
        const bool ok = WaitForSingleObject(ready_, INFINITE) == WAIT_OBJECT_0 && live_.load();
        CloseHandle(ready_);
        if (!ok) stop();
        return ok;
    }

    void stop() {
        calibration_.store(0);
        quit_.store(true);
        if (thread_.joinable()) thread_.join();
    }

    unsigned calibration() const noexcept { return calibration_.load(std::memory_order_relaxed); }

    // Single DSP producer. Accumulate transients across visual refreshes,
    // without copying PCM, allocating or invoking the OS on the DSP thread.
    void publish(const Packet& packet, const float* pinsInterleaved, unsigned frames,
                 unsigned channels, float cpuPercent, float latencyMs,
                 unsigned xruns) noexcept {
        if (!live_.load(std::memory_order_relaxed) || !pinsInterleaved || !channels ||
            channels > MaxPins || !frames || frames > 512) return;
        auto& d = display_;
        ++d.seq;
        d.channels = channels;
        d.cpu = cpuPercent;
        d.latency = latencyMs;
        d.xruns = xruns;
        d.peakHold = d.peakHold > frames ? d.peakHold-frames : 0;
        const float decay = 1.f - 3.f*frames/Rate;
        for (unsigned c = 0; c < channels; ++c) d.peaks[c] *= decay;
        for (unsigned f = 0; f < frames; ++f) {
            for (unsigned c = 0; c < channels; ++c) {
                const float level = std::abs(*pinsInterleaved++);
                if (level >= 1.f) d.peakHold=Rate/6;
                if (level > d.peaks[c] && std::isfinite(level)) d.peaks[c] = level;
            }
        }
        d.native = d.recovered = 0;
        for (unsigned i = 0; i < packet.count && i < MaxVoices; ++i) {
            const auto& v = packet.voice[i];
            if (v.bus != WORLD_3D || !std::isfinite(v.aed.az) || !std::isfinite(v.aed.el)) continue;
            d.dots[d.native+d.recovered] = {v.aed.az,v.aed.el,v.fallback != 0};
            if (v.fallback) ++d.recovered;
            else ++d.native;
        }
        snapshots_.send(d);
    }

private:
    struct Dot { float az, el; bool recovered; };
    struct Display {
        unsigned seq, channels, xruns, native, recovered, peakHold;
        float cpu, latency, peaks[MaxPins];
        Dot dots[MaxVoices];
    };
    static_assert(std::atomic<bool>::is_always_lock_free);
    Display display_{};
    Latest<Display> snapshots_;
    Layout layout_{};
    std::thread thread_;
    HANDLE ready_{};
    std::atomic<bool> quit_{false}, live_{false};
    std::atomic<unsigned> calibration_{0};
    bool compact_{};
    unsigned last_{}, tick_{};
    RECT buttons_[4]{};
    static constexpr COLORREF bg=RGB(13,18,23), card=RGB(24,32,41), line=RGB(52,66,78),
        ink=RGB(240,243,242), muted=RGB(163,180,191), amber=RGB(255,171,51),
        mint=RGB(82,222,184), warning=RGB(255,98,78);

    void run() noexcept {
        constexpr auto cls = L"NEXO.Spatial24.Monitor";
        const auto instance = GetModuleHandleW(nullptr);
        WNDCLASSW wc{};
        wc.lpfnWndProc = &dispatch;
        wc.hInstance = instance;
        wc.lpszClassName = cls;
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        const ATOM registered = RegisterClassW(&wc);
        HWND wnd = registered ? CreateWindowExW(0, cls, L"NEXO  /  Spatial Audio", WS_OVERLAPPEDWINDOW,
                            CW_USEDEFAULT,CW_USEDEFAULT,1180,740,nullptr,nullptr,instance,this) : nullptr;
        if (wnd && !SetTimer(wnd, 1, 33, nullptr)) { DestroyWindow(wnd); wnd = nullptr; }
        if (wnd) {
            live_.store(true);
            ShowWindow(wnd, SW_SHOWNOACTIVATE);
        }
        SetEvent(ready_);
        if (wnd) {
            MSG message{};
            while (!quit_.load() && GetMessageW(&message, nullptr, 0, 0) > 0) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            if (IsWindow(wnd)) DestroyWindow(wnd);
        }
        calibration_.store(0);
        live_.store(false);
        if (registered) UnregisterClassW(cls, instance);
    }

    static LRESULT CALLBACK dispatch(HWND wnd, UINT msg, WPARAM key, LPARAM data) noexcept {
        if (msg == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(data);
            SetWindowLongPtrW(wnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        auto* p = reinterpret_cast<Panel*>(GetWindowLongPtrW(wnd, GWLP_USERDATA));
        if (!p) return DefWindowProcW(wnd,msg,key,data);
        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_TIMER:
            if (!IsIconic(wnd)) InvalidateRect(wnd, nullptr, FALSE);
            return 0;
        case WM_PAINT: p->paint(wnd); return 0;
        case WM_KILLFOCUS: p->calibration_.store(0); return 0;
        case WM_SIZE:
            if (key == SIZE_MINIMIZED) p->calibration_.store(0);
            break;
        case WM_GETMINMAXINFO: {
            auto* bounds = reinterpret_cast<MINMAXINFO*>(data);
            bounds->ptMinTrackSize = {800,600};
            return 0;
        }
        case WM_KEYDOWN:
            if (data & (1L<<30)) return 0;
            if (key == VK_F9) p->compact_ = !p->compact_;
            else if (key == VK_ESCAPE) p->calibration_.store(0);
            else if (key >= '0' && key <= '3') p->calibration_.store(unsigned(key-'0'));
            else break;
            return 0;
        case WM_LBUTTONDOWN: {
            const POINT point{short(LOWORD(data)),short(HIWORD(data))};
            for (unsigned i=0;i<4;++i)
                if (PtInRect(p->buttons_+i, point)) p->calibration_.store(i);
            return 0;
        }
        case WM_DESTROY:
            p->calibration_.store(0);
            p->live_.store(false);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(wnd,msg,key,data);
    }

    struct Canvas {
        HDC dc;
        HFONT body, title;
        void fill(int x,int y,int w,int h,COLORREF color) const noexcept {
            RECT r{x,y,x+w,y+h};
            SetDCBrushColor(dc,color);
            FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
        void label(int x,int y,int w,int h,const wchar_t* text,COLORREF color=ink,
                   unsigned alignment=DT_LEFT,bool heading=false) const noexcept {
            RECT r{x,y,x+w,y+h};
            SelectObject(dc,heading ? title : body);
            SetTextColor(dc,color);
            DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|alignment);
        }
    };

    void paint(HWND wnd) noexcept {
        PAINTSTRUCT ps{};
        HDC target = BeginPaint(wnd,&ps);
        RECT client{};
        GetClientRect(wnd,&client);
        const int w=client.right, h=client.bottom;
        HDC mem = CreateCompatibleDC(target);
        HBITMAP image = CreateCompatibleBitmap(target,w,h);
        if (mem && image && w>=640 && h>=400) {
            const auto oldImage = SelectObject(mem,image);
            const auto oldFont = GetCurrentObject(mem,OBJ_FONT);
            const int size = std::clamp(h/43,12,20);
            auto font = [](int height, int weight) {
                return CreateFontW(-height,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            };
            Canvas g{mem,font(size,FW_MEDIUM),font(size+4,FW_BOLD)};
            SetBkMode(mem,TRANSPARENT);
            draw(g,w,h,snapshots_.get());
            BitBlt(target,0,0,w,h,mem,0,0,SRCCOPY);
            SelectObject(mem,oldFont);
            SelectObject(mem,oldImage);
            DeleteObject(g.body);
            DeleteObject(g.title);
        } else FillRect(target,&client,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        if (image) DeleteObject(image);
        if (mem) DeleteDC(mem);
        EndPaint(wnd,&ps);
    }

    void draw(const Canvas& g,int w,int h,const Display& d) noexcept {
        const unsigned now = GetTickCount();
        if (d.seq != last_) { last_=d.seq; tick_=now; }
        const bool fresh = d.seq && now-tick_ < 500;
        const int margin=15, contentTop=90, floor=h-65;
        g.fill(0,0,w,h,bg);
        g.fill(margin,14,4,23,amber);
        g.label(margin+12,9,w/2,32,L"NEXO   /   SPATIAL AUDIO",ink,DT_LEFT,true);
        g.label(w/2,9,w/2-margin,32,compact_ ? L"F9    Show radar" : L"F9    Expand meters",muted,DT_RIGHT);
        g.fill(margin,46,w-margin*2,33,card);
        wchar_t s[96]{};
        const int stat=(w-2*margin)/5;
        if (fresh && std::isfinite(d.cpu) && d.cpu>=0) std::swprintf(s,96,L"DSP   %.1f%%",d.cpu);
        else std::swprintf(s,96,L"DSP   --");
        g.label(margin+9,46,stat-10,33,s);
        if (fresh && std::isfinite(d.latency) && d.latency>=0) std::swprintf(s,96,L"Partial   %.1f ms",d.latency);
        else std::swprintf(s,96,L"Partial   --");
        g.label(margin+stat,46,stat,33,s);
        g.label(margin+2*stat,46,stat,33,!fresh?L"Peak   --":d.peakHold ? L"Peak   >= 0 dBFS":L"Peak   < 0 dBFS",
                fresh && d.peakHold ? amber : muted);
        std::swprintf(s,96,L"XRUN   %u",d.xruns);
        g.label(margin+3*stat,46,stat,33,s,d.xruns ? warning : muted);
        g.label(margin+4*stat,46,stat-8,33,fresh?L"Receiving":L"Waiting for audio",fresh?mint:muted,DT_RIGHT);

        const int split=compact_?0:std::clamp(w*29/100,210,440);
        if (split) radar(g,d,fresh,margin,contentTop,split-margin-4,floor-contentTop);
        const int left=split+margin, width=w-left-margin;
        g.fill(left,contentTop,width,floor-contentTop,card);
        const unsigned channels=d.channels ? d.channels : layout_.count;
        std::swprintf(s,96,L"OUTPUT   /   %u channels",channels);
        g.label(left+12,contentTop,width/2,34,s);
        g.label(left+width/2,contentTop,width/2-12,34,L"Peak    -60 to 0 dBFS",muted,DT_RIGHT);
        const int available=floor-contentTop-42;
        const int maxRows=std::clamp(available/14,16,32);
        const int cols=std::max(1,(int(channels)+maxRows-1)/maxRows);
        const int rows=std::max(1,(int(channels)+cols-1)/cols);
        const int row=std::min(42,available/rows);
        const int cell=(width-16)/cols;
        for (unsigned c=0;c<channels;++c) {
            const int x=left+8+int(c)/rows*cell;
            const int y=contentTop+34+int(c)%rows*row;
            const char* name=channels==layout_.count ? layout_.speakers[c].label :
                             channels==2 ? (c==0 ? "L":"R") : "";
            std::swprintf(s,96,L"%02u  %.23hs",c+1,name);
            const int label=std::min(126,cell*46/100);
            const int readout=cell>=205?54:0;
            const int length=cell-label-readout-9;
            const int thickness=std::min(12,row-4);
            const int bar=y+(row-thickness)/2;
            g.label(x+3,y,label-4,row,s);
            const float peak=fresh ? d.peaks[c] : 0;
            const float db=peak>0 ? 20.f*std::log10(peak) : -120.f;
            const int extent=int(length*std::clamp((db+60.f)/60.f,0.f,1.f));
            g.fill(x+label,bar,length,thickness,line);
            const auto color=peak>1.f?warning:db>-6?amber:mint;
            if (extent) g.fill(x+label,bar,extent,thickness,color);
            if (readout) {
                if (peak) std::swprintf(s,96,L"%+.1f",db);
                else std::swprintf(s,96,L"--");
                g.label(x+label+length,y,readout-4,row,s,peak?color:muted,DT_RIGHT);
            }
        }

        const wchar_t* keys[]={L"0   Stop",L"1   Pink noise",L"2   Orbit",L"3   Bass"};
        const int bw=std::min((w-margin*2-190)/4,160);
        for (unsigned i=0;i<4;++i) {
            const int x=margin+int(i)*bw;
            buttons_[i]={x,h-49,x+bw-6,h-14};
            const bool active=calibration()==i;
            g.fill(x,h-49,bw-6,35,active ? (i?amber:mint):card);
            g.label(x,h-49,bw-6,35,keys[i],active?bg:ink,DT_CENTER);
        }
        g.label(margin+4*bw,h-49,w-2*margin-4*bw,35,L"Esc    Stop calibration",muted,DT_RIGHT);
    }

    static void radar(const Canvas& g,const Display& d,bool fresh,int x,int y,int w,int h) noexcept {
        g.fill(x,y,w,h,card);
        g.label(x+12,y,w-24,34,L"3D   /   Azimuth & elevation");
        const int radius=std::min((w-45)/2,(h-196)/2);
        const int cx=x+w/2,cy=y+46+(h-154)/2;
        const auto oldPen=SelectObject(g.dc,GetStockObject(DC_PEN));
        const auto oldBrush=SelectObject(g.dc,GetStockObject(NULL_BRUSH));
        SetDCPenColor(g.dc,line);
        for (int i=1;i<=4;++i) {
            const int r=radius*i/4;
            Ellipse(g.dc,cx-r,cy-r,cx+r+1,cy+r+1);
        }
        g.fill(cx-radius,cy,radius*2,1,line);
        g.fill(cx,cy-radius,1,radius*2,line);
        g.label(cx-35,cy-radius-23,70,21,L"Front",muted,DT_CENTER);
        g.label(cx-35,cy+radius+2,70,21,L"Rear",muted,DT_CENTER);
        g.label(cx-radius-20,cy-10,19,20,L"L",muted,DT_CENTER);
        g.label(cx+radius+2,cy-10,19,20,L"R",muted,DT_CENTER);
        SelectObject(g.dc,GetStockObject(DC_BRUSH));
        if (fresh) for (unsigned i=0;i<d.native+d.recovered;++i) {
            const auto& dot=d.dots[i];
            // Packet AED uses positive-left azimuth. Zenith is the center,
            // horizontal is the middle ring and nadir is the perimeter.
            const float a=dot.az*.01745329252f;
            const float r=radius*(90.f-std::clamp(dot.el,-90.f,90.f))/180.f;
            const int px=cx-int(r*std::sin(a)), py=cy-int(r*std::cos(a));
            SetDCBrushColor(g.dc,dot.recovered?amber:mint);
            Ellipse(g.dc,px-4,py-4,px+5,py+5);
        }
        SelectObject(g.dc,oldBrush);
        SelectObject(g.dc,oldPen);
        g.label(x,y+h-99,w,21,L"Center +90    /    Rim -90",muted,DT_CENTER);
        wchar_t s[64];
        std::swprintf(s,64,L"Native   %u",fresh?d.native:0);
        g.label(x+12,y+h-66,w-24,24,s,mint);
        std::swprintf(s,64,L"Recovered   %u",fresh?d.recovered:0);
        g.label(x+12,y+h-39,w-24,24,s,amber);
    }
};
} // namespace spatial24
