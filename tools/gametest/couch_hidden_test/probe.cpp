// Diagnostic renderer for the co-op simulation. Never open Steam, Forager,
// desktop capture APIs, system input devices or existing audio sessions.
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <algorithm>
using std::min;
using std::max;
#pragma warning(push)
#pragma warning(disable:4458)
#include <gdiplus.h>
#pragma warning(pop)
#include <cstdlib>
#include <cstdio>
#include <string>
#include <array>
#include <vector>
#include <algorithm>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"gdiplus.lib")
#define REQUIRE(expr) do { if(!(expr)){std::fprintf(stderr,"Failed line %d, Win32 %lu\n",__LINE__,GetLastError());std::exit(2);} } while(0)
#define VALIDATE(expr) do { HRESULT result=(expr); if(FAILED(result)){std::fprintf(stderr,"Failed line %d, HRESULT %08lx\n",__LINE__,result);std::exit(3);} } while(0)
#include "route.h"
namespace lab {
using Microsoft::WRL::ComPtr;
static ComPtr<IAudioClient> stream;
static ComPtr<ISimpleAudioVolume> volume;
static ComPtr<ID3D11Device> device;
static ComPtr<ID3D11DeviceContext> context;
static ComPtr<IDXGISwapChain> swap;
static ComPtr<ID3D11Texture2D> render,readback;
constexpr int W=1280,H=720;
static ULONG_PTR token;
static HWND window;
static int captures=0,frames=0;
static std::wstring name(HDESK desk) {
    wchar_t result[300]{};DWORD need=0;
    REQUIRE(desk && GetUserObjectInformationW(desk,UOI_NAME,result,sizeof(result),&need));
    return result;
}
static std::wstring inputName(){
    HDESK d=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    auto result=name(d);CloseDesktop(d);return result;
}
static void initialize() {
    const auto desktop=name(GetThreadDesktop(GetCurrentThreadId()));
    REQUIRE(desktop.rfind(L"CouchSilent_",0)==0 && desktop!=inputName());
    std::fprintf(stderr,"Worker desktop verified separate from the interactive desktop\n");
    VALIDATE(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDevice> speakers;
    VALIDATE(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&devices)));
    VALIDATE(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&speakers));
    VALIDATE(speakers->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,(void**)stream.GetAddressOf()));
    WAVEFORMATEX* format=nullptr;
    VALIDATE(stream->GetMixFormat(&format));
    GUID fresh;
    VALIDATE(CoCreateGuid(&fresh));
    VALIDATE(stream->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_NOPERSIST,500000,0,format,&fresh));
    CoTaskMemFree(format);
    VALIDATE(stream->GetService(IID_PPV_ARGS(&volume)));
    VALIDATE(volume->SetMute(TRUE,&fresh));
    BOOL silent=FALSE;VALIDATE(volume->GetMute(&silent));REQUIRE(silent);
    // Only silent samples are submitted, even for this muted session.
    ComPtr<IAudioRenderClient> out;
    VALIDATE(stream->GetService(IID_PPV_ARGS(&out)));
    UINT32 n=0;BYTE* data=nullptr;
    VALIDATE(stream->GetBufferSize(&n));VALIDATE(out->GetBuffer(n,&data));
    VALIDATE(out->ReleaseBuffer(n,AUDCLNT_BUFFERFLAGS_SILENT));VALIDATE(stream->Start());
    std::fprintf(stderr,"Unique nonpersistent audio session confirmed muted before Start, silence only\n");
    Gdiplus::GdiplusStartupInput g;
    REQUIRE(Gdiplus::GdiplusStartup(&token,&g,nullptr)==Gdiplus::Ok);
    window=CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,L"STATIC",L"Couch simulation",WS_POPUP,0,0,W,H,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    REQUIRE(window && !IsWindowVisible(window));
    DXGI_SWAP_CHAIN_DESC sc{};
    sc.BufferCount=1;sc.BufferDesc.Width=W;sc.BufferDesc.Height=H;
    sc.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;sc.SampleDesc.Count=1;
    sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sc.OutputWindow=window;sc.Windowed=TRUE;
    sc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    VALIDATE(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,
        D3D11_SDK_VERSION,&sc,&swap,&device,nullptr,&context));
    VALIDATE(swap->GetBuffer(0,IID_PPV_ARGS(&render)));
    D3D11_TEXTURE2D_DESC desc{};
    render->GetDesc(&desc);desc.BindFlags=0;desc.MiscFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    VALIDATE(device->CreateTexture2D(&desc,nullptr,&readback));
}
void capture();
static void finish(){
    BOOL silent=FALSE;VALIDATE(volume->GetMute(&silent));REQUIRE(silent);
    VALIDATE(stream->Stop());
    REQUIRE(!IsWindowVisible(window) && captures==int(std::size(shots)) && frames==duration);
    std::fprintf(stderr,"PASS %d input frames, %d captured swap-chain frames, audio still muted, window invisible\n",frames,captures);
    readback.Reset();render.Reset();swap.Reset();context.Reset();device.Reset();
    DestroyWindow(window);
    Gdiplus::GdiplusShutdown(token);
    volume.Reset();stream.Reset();CoUninitialize();
}
}
#define COUCH_HIDDEN_TEST
#define COUCH_FOUR
#include "../couch_view_test/test.cpp"
namespace lab {
void capture(){
    const int tick=frames++;
    if(std::find(std::begin(shots),std::end(shots),tick)==std::end(shots)) return;
    REQUIRE(!IsWindowVisible(window) && name(GetThreadDesktop(GetCurrentThreadId()))!=inputName());
    using namespace Gdiplus;
    std::vector<BYTE> pixels(W*H*4);
    Bitmap surface(W,H,W*4,PixelFormat32bppARGB,pixels.data());
    {
        Graphics g(&surface);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        FontFamily font(L"Segoe UI");
        Font captionFont(&font,18,FontStyleRegular,UnitPixel),badgeFont(&font,23,FontStyleBold,UnitPixel);
        SolidBrush fg(Color(244,248,255)),ink(Color(10,22,32)),water(Color(24,46,61));
        Pen grid(Color(42,73,91),1);
        StringFormat center;
        center.SetAlignment(StringAlignmentCenter);center.SetLineAlignment(StringAlignmentCenter);
        g.Clear(Color(10,22,32));
        const auto& layout=coop::couch::layout;
        const Color hues[]={Color(103,223,227),Color(255,195,102),Color(208,162,255),Color(125,236,163)};
        auto p=layout.displayed;
        yyc::CInstance* actor[]={&sim::one,&sim::two,&sim::three,&sim::four};
        for(int i=0;i<p.Count();++i){
            const auto& c=sim::cameras[layout.lens[i].port];
            const int l=int(c.px),t=int(c.py),w=int(c.pw),h=int(c.ph);
            g.SetClip(Rect(l+2,t+2,w-4,h-4));
            g.FillRectangle(&water,l,t,w,h);
            for(double u=std::ceil(c.x/32.)*32.;u<c.x+c.w;u+=32.) {
                const int x=l+int((u-c.x)*w/c.w);
                g.DrawLine(&grid,x,t,x,t+h);
            }
            for(double v=std::ceil(c.y/32.)*32.;v<c.y+c.h;v+=32.) {
                const int y=t+int((v-c.y)*h/c.h);
                g.DrawLine(&grid,l,y,l+w,y);
            }
            for(int j=0;j<4;++j) if(coop::party::Joined(j+1)){
                const auto port=layout.cuePort[j]?layout.cuePort[j]:coop::party::roster[j+1].pane.view;
                if(port!=layout.lens[i].port) continue;
                const auto& a=*actor[j];
                const int x=l+int((a.x-c.x)*w/c.w), y=t+int((a.y-6-c.y)*h/c.h);
                SolidBrush b(hues[j]);
                g.FillEllipse(&b,x-26,y-26,52,52);
                wchar_t id[]={L'P',wchar_t(49+j),0};
                g.DrawString(id,-1,&badgeFont,PointF(float(x),float(y)),&center,&ink);
            }
            g.ResetClip();
        }
        wchar_t label[128]{};
        swprintf_s(label,L"CO-OP SIMULATION     /     Frame %d     /     %d %s",tick,p.Count(),p.Count()==1?L"view":L"views");
        g.FillRectangle(&ink,16,16,450,42);
        g.DrawString(label,-1,&captionFont,PointF(30,24),&fg);
    }
    context->UpdateSubresource(render.Get(),0,nullptr,pixels.data(),4*W,0);
    context->CopyResource(readback.Get(),render.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    VALIDATE(context->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped));
    for(int y=0;y<H;++y) REQUIRE(std::memcmp(pixels.data()+y*W*4,static_cast<BYTE*>(mapped.pData)+mapped.RowPitch*y,W*4)==0);
    {
        Bitmap frame(W,H,mapped.RowPitch,PixelFormat32bppARGB,(BYTE*)mapped.pData);
        wchar_t path[48]{};swprintf_s(path,L"proof-%03d.png",tick);
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        REQUIRE(frame.Save(path,&png,nullptr)==Ok);
    }
    context->Unmap(readback.Get(),0);
    VALIDATE(swap->Present(0,0));++captures;
}
}
namespace lab {
// Each fixture supplies a different stub implementation of Forager's runner.
// Keep them in separate processes on the same hidden desktop. Launch only
// the two fixed test binaries built next to this executable.
static std::wstring executable() {
    wchar_t path[MAX_PATH]{};
    const DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    REQUIRE(n && n<MAX_PATH);
    return path;
}
static void stage(const wchar_t* file) {
    auto desk=name(GetThreadDesktop(GetCurrentThreadId()));
    REQUIRE(desk.rfind(L"CouchSilent_",0)==0 && desk!=inputName());
    auto path=executable();
    path.resize(path.find_last_of(L'\\')+1);
    path+=file;
    STARTUPINFOW si{};
    si.cb=sizeof(si);si.lpDesktop=desk.data();
    si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    PROCESS_INFORMATION process{};
    REQUIRE(CreateProcessW(path.c_str(),nullptr,nullptr,nullptr,FALSE,
        CREATE_NO_WINDOW|IDLE_PRIORITY_CLASS,nullptr,nullptr,&si,&process));
    CloseHandle(process.hThread);
    REQUIRE(WaitForSingleObject(process.hProcess,15000)==WAIT_OBJECT_0);
    DWORD code=0;
    REQUIRE(GetExitCodeProcess(process.hProcess,&code));
    CloseHandle(process.hProcess);
    std::fprintf(stderr,"%ls exit %lu\n",file,code);
    REQUIRE(code==0);
}
static void replay() {
    using namespace coop;
    using namespace coop::couch;
    script();
    stage(L"input.exe");
    stage(L"actors.exe");
    sim::cameras[0].visible=true;
    original=[](yyc::CInstance*,yyc::CInstance*){};
    originalGui=[](yyc::CInstance*,yyc::CInstance*){++sim::originalPasses;};
    yyc::CInstance* actors[]={&sim::one,&sim::two,&sim::three,&sim::four};
    home::Config().view=0;
    std::ifstream input("actors.txt");
    std::ofstream trace("views.csv");
    trace<<"tick,roster,groups,members0,members1,members2,members3\n";
    std::ofstream motion("motion.csv");
    motion<<"tick,seat,port,screenX,screenY,step\n";
    unsigned lastMask=0;
    double px[4]{},py[4]{};
    double xExpected[]={660.,676.,644.,660.},yExpected[]={640.,640.,640.,656.};
    double opening=0,meeting=0,reunion=0,worst=0;
    int joinedTicks=0,projected=0,lastCount=0;
    for(int t=0;t<duration;++t) {
        routeTick=t;
        unsigned active=0;
        CHECK(input>>active);
        const unsigned expected=t<10?1u:t>=1160 && t<1240?11u:
            t>=2200 && t<2400?13u:t>=2400 && t<2530?1u:15u;
        CHECK(active==expected);
        for(int i=0;i<4;++i) {
            auto& a=*actors[i];
            CHECK(input>>a.x>>a.y);
            const bool alive=active & (1u<<i);
            if(!alive) {party::Leave(i+1);continue;}
            if(!party::Joined(i+1)) party::Bind(i+1,i);
            CHECK(std::isfinite(a.x) && std::isfinite(a.y));
            // No collisions or sprint on this route. One full stick tick
            // moves exactly two world units. Losing focus with north held
            // must stop motion until the first neutral sample after return.
            const auto pad=controls(t).pads[i];
            if(t<900 || t>=970) {
                xExpected[i]+=2.*pad.x;
                yExpected[i]+=2.*pad.y;
            }
            CHECK(std::abs(a.x-xExpected[i])<.001 && std::abs(a.y-yExpected[i])<.001);
        }
        CHECK(party::Mask()==active);
        if(active==1) {
            if(layout.active) StopViews(&sim::one);
            CHECK(!layout.active && sim::cameras[0].visible);
            lastMask=0;
            ++frames;
            continue;
        }
        partyFrames();
        CHECK(layout.active && layout.adaptive);
        const auto& plan=layout.displayed;
        unsigned seen=0;
        for(int i=0;i<plan.Count();++i) {
            CHECK(plan.members[i] && !(seen&plan.members[i]));
            seen|=plan.members[i];
        }
        CHECK(seen==active);
        ++joinedTicks;
        const auto group=[&](int seat) {
            const int parent=Parent(plan,party::Bit(seat));
            CHECK(parent>=0);
            return plan.members[parent];
        };
        const auto pane=[](int seat){return party::roster[seat].pane;};
        if(t==45 || t==745 || t==1175 || t==1319 || t==2140 || t==2600)
            CHECK(plan.Count()==1);
        if(t==250) CHECK(group(4)==8 && pane(4).x>.5 && group(1)==7);
        if(t==425) CHECK(plan.Count()==3 && pane(2).x>=.5 && pane(4).x>=.5);
        if(t==500) CHECK(group(2)==10 && group(1)==5);
        if(t==925) CHECK(group(3)==4 && pane(3).y==0 && pane(1).y>0);
        if(t==1480) CHECK(group(3)==12 && pane(3).y==0 && pane(1).y>0);
        if(t==1670 || t==1760) CHECK(pane(3).x==0 && pane(3).y==0 && pane(4).x>0 && pane(4).y==0);
        if(t==1760) CHECK(plan.Count()==4 && pane(1).y>0 && pane(2).y>0);
        if(t==2300) CHECK(group(3)==4 && group(1)==9 && pane(3).x==0);
        for(int i=0;i<4;++i) if(active&(1u<<i)) {
            const auto view=layout.cuePort[i]?layout.cuePort[i]:party::roster[i+1].pane.view;
            const auto& c=sim::cameras[view];
            const double x=c.px+(actors[i]->x-c.x)*c.pw/c.w;
            const double y=c.py+(actors[i]->y-6-c.y)*c.ph/c.h;
            const double step=(lastMask&(1u<<i))?std::hypot(px[i]-x,py[i]-y):0.;
            motion<<t<<','<<i+1<<','<<view<<','<<x<<','<<y<<','<<step<<'\n';
            ++projected;
            worst=std::max(worst,step);
            if(t<540 && plan.Count()==3 && lastCount==2 && i==1) opening=step;
            if(t<540 && plan.Count()==2 && lastCount==3 && (i==1 || i==3))
                meeting=std::max(meeting,step);
            if(t>2000 && t<2150) reunion=std::max(reunion,step);
            px[i]=x;py[i]=y;
        }
        lastMask=active;lastCount=plan.Count();
        trace<<t<<','<<active<<','<<plan.Count();
        for(unsigned members:plan.members) trace<<','<<members;
        trace<<'\n';
        capture();
    }
    input>>std::ws;CHECK(input.eof());
    trace.close();CHECK(trace);
    motion.close();CHECK(motion);
    std::fprintf(stderr,"Checked %d co-op ticks, %d player projections, largest step %.2f px\n",
                 joinedTicks,projected,worst);
    std::fprintf(stderr,"Third pane entry %.2f px, explorer reunion %.2f px, north group return %.2f px\n",
                 opening,meeting,reunion);
    CHECK(joinedTicks==2500 && projected==9720);
    CHECK(opening>0 && opening<85. && meeting<6. && worst<85.);
    StopViews(&sim::one);
}
}

int main(int argc,char** argv){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    if(argc==2 && std::string(argv[1])=="--worker") {
        FILE* file=nullptr;
        REQUIRE(!freopen_s(&file,"worker.log","w",stderr));
        lab::initialize();
        lab::replay();
        lab::finish();return 0;
    }
    const auto before=lab::inputName();
    DWORD pidBefore=0;GetWindowThreadProcessId(GetForegroundWindow(),&pidBefore);
    wchar_t name[96]{};swprintf_s(name,L"CouchSilent_%lu_%llu",GetCurrentProcessId(),GetTickCount64());
    HDESK own=CreateDesktopW(name,nullptr,nullptr,0,DESKTOP_READOBJECTS|DESKTOP_CREATEWINDOW|DESKTOP_WRITEOBJECTS|DESKTOP_ENUMERATE,nullptr);
    REQUIRE(own && lab::name(own)!=before);
    const auto path=lab::executable();
    std::wstring cmd=L"\""+std::wstring(path)+L"\" --worker";
    STARTUPINFOW si{};si.cb=sizeof(si);si.lpDesktop=name;si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    PROCESS_INFORMATION process{};
    REQUIRE(CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|IDLE_PRIORITY_CLASS,nullptr,nullptr,&si,&process));
    CloseHandle(process.hThread);
    bool focusStable=true;
    const auto start=GetTickCount64();
    while(WaitForSingleObject(process.hProcess,10)==WAIT_TIMEOUT){
        DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        if(pid!=pidBefore) focusStable=false;
        REQUIRE(GetTickCount64()-start<60000);
    }
    DWORD code=0;REQUIRE(GetExitCodeProcess(process.hProcess,&code));
    DWORD pidAfter=0;GetWindowThreadProcessId(GetForegroundWindow(),&pidAfter);
    if(pidAfter!=pidBefore) focusStable=false;
    CloseHandle(process.hProcess);CloseDesktop(own);
    std::printf("Worker exit %lu, desktop unchanged %d, foreground PID unchanged %d\n",code,int(lab::inputName()==before),int(focusStable));
    return lab::inputName()==before && focusStable?int(code):4;
}
