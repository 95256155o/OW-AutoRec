// SPDX-License-Identifier: GPL-2.0-or-later
#include "obs.hpp"
#include "vision.hpp"
#include <shellapi.h>
#include <filesystem>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <chrono>
#include <optional>
namespace fs=std::filesystem;
using namespace ow;
using namespace api;

namespace {
constexpr wchar_t title[]=L"OW AutoRec";
constexpr COLORREF ink=RGB(236,241,248), muted=RGB(161,177,201), green=RGB(91,227,180),
                   red=RGB(255,103,99), bg=RGB(19,25,36), card=RGB(36,46,63);
long long now(){return (long long)GetTickCount64();}
HWND panel=nullptr;
HINSTANCE pluginInstance=nullptr;
fs::path folder;
Match match;
bool english=false;
const wchar_t *ui(const wchar_t *zh,const wchar_t *en) {
    return english ? en : zh;
}
wstring note,saved;
long long lastVideo=0;
bool activeScene=false,ready=false,attached=false,wasBusy=false;
bool stopKey=false,manualStop=false;
int language=0;
std::atomic<bool> analyzing{false},inGame{false},quit{false},failed{false};
std::mutex lock;
std::condition_variable wake;
std::thread worker;
Pixels inbox;
std::optional<Cue> signal;
long long sampled=0;
void *target=nullptr,*surface=nullptr;
bool staged=false;
long long nextSample=0;

void rendered(void*) noexcept {
    // Stage on one render, read on a later render. Never run OCR on OBS threads.
    if(!analyzing) {staged=false;return;}
    if(staged) {
        uint8_t *pixels=nullptr;
        uint32_t stride=0;
        if(gs_stagesurface_map(surface,&pixels,&stride)) {
            std::unique_lock<std::mutex> guard(lock,std::try_to_lock);
            if(guard && inbox.empty()) {
                // Capacity is preallocated at startup.
                inbox.resize(W*H*4);
                for(int j=0;j<H;j++) std::memcpy(inbox.data()+j*W*4,pixels+j*stride,W*4);
                wake.notify_one();
            }
            gs_stagesurface_unmap(surface);
        }
        staged=false;
        return;
    }
    if(now()<nextSample) return;
    nextSample=now()+(inGame?400:700);
    auto tex=obs_get_main_texture();
    if(!tex) return;
    if(!target) target=gs_texrender_create(BGRA,0);
    if(!surface) surface=gs_stagesurface_create(W,H,BGRA);
    if(!target || !surface) {failed=true;return;}
    gs_texrender_reset(target);
    if(!gs_texrender_begin(target,W,H)) return;
    gs_ortho(0,float(gs_texture_get_width(tex)),0,float(gs_texture_get_height(tex)),-100,100);
    obs_render_main_texture_src_color_only();
    gs_texrender_end(target);
    gs_stage_texture(surface,gs_texrender_get_texture(target));
    staged=true;
}
void analyze() noexcept {
    try {
        winrt::init_apartment();
        {
            Reader reader(language);
            Pixels frame;
            frame.reserve(W*H*4);
            for(;;) {
                std::unique_lock<std::mutex> guard(lock);
                wake.wait(guard,[]{return quit || !inbox.empty();});
                if(quit) break;
                frame.clear();
                frame.swap(inbox);
                guard.unlock();
                auto cue=reader.read(frame,inGame);
                guard.lock();
                if(analyzing) {signal=cue;sampled=now();}
            }
        }
        winrt::uninit_apartment();
    } catch(...) {failed=true;blog(100,"[OW AutoRec] Windows OCR / frame processing failed");}
}
void perform(Action action) {
    if(action==Action::begin) {
        if(obs_frontend_recording_active() || !activeScene) {match.clear(now()); return;}
        note=ui(L"正在请求 OBS 录像",L"Waiting for OBS to start recording"); blog(300,"[OW AutoRec] requesting recording");
        obs_frontend_recording_start();
    } else if(action==Action::end) {
        note=ui(L"正在保存录像",L"Saving recording");
        blog(300,"[OW AutoRec] stopping (%s)",label(match.outcome));
        obs_frontend_recording_stop();
    }
}
void archive(Cue resultCode) {
    // OBS reports the actual finished output. Never scan folders for a "latest" file.
    char *path=obs_frontend_get_last_recording();
    if(!path) {note=ui(L"未得到录像路径，请检查 OBS 日志",L"No recording path. Check the OBS log.");return;}
    std::string name(path); bfree(path);
    fs::path src=fs::u8path(name).lexically_normal();
    note=ui(L"保留原文件，请检查 OBS 输出目录",L"Original kept. Check the OBS output folder.");
    if(!fs::is_regular_file(src) || !fs::equivalent(src.parent_path(),folder) ||
       src.filename().wstring().rfind(L"OW-",0)!=0 || fs::file_size(src)<1024) return;
    auto code=ow::result(resultCode)?label(resultCode):"UNKNOWN";
    wstring base=src.stem().wstring()+L"_"+fs::path(code).wstring();
    for(int i=0;i<100;i++) {
        fs::path dst=folder/(base+(i?L"-"+std::to_wstring(i):L"")+src.extension().wstring());
        if(MoveFileW(src.c_str(),dst.c_str())) {
            saved=dst.filename().wstring();note=ui(L"已保存，等待下一局",L"Saved. Waiting for the next match.");
            blog(300,"[OW AutoRec] saved %s",dst.filename().u8string().c_str());return;
        }
        auto err=GetLastError();
        if(err!=ERROR_ALREADY_EXISTS && err!=ERROR_FILE_EXISTS) break;
    }
    blog(200,"[OW AutoRec] rename failed; original file kept");
}
bool checkScene() {
    auto sc=obs_frontend_get_current_scene();
    if(!sc) return false;
    auto name=obs_source_get_name(sc);
    bool ok=name && std::strcmp(name,"OW AutoRec")==0;
    obs_source_release(sc);return ok;
}
void tick() {
    bool busy=obs_frontend_recording_active();
    long long t=now();
    activeScene=checkScene(); wasBusy=busy;
    analyzing=activeScene && match.enabled && !failed && (!busy || match.owned);
    inGame=match.owned;
    std::optional<Cue> cue;
    {
        std::lock_guard<std::mutex> guard(lock);
        if(analyzing && t-sampled<2500) cue=signal;
        signal.reset();
    }
    if(!activeScene && match.owned) perform(match.end());
    if(cue) {
        if(*cue!=Cue::missing) lastVideo=t;
        if(*cue!=Cue::skip && *cue!=match.last)
            blog(300,"[OW AutoRec] cue %s",label(*cue));
        perform(match.seen(*cue,t,busy));
    }
    bool waiting=match.pending;
    perform(match.tick(t));
    if(waiting && !match.pending && !match.owned) note=ui(L"启动超时，请检查 OBS 编码和磁盘",L"Start timed out. Check the encoder and disk.");
    InvalidateRect(panel,nullptr,FALSE);
}
void box(HDC dc,int x,int y,int w,int h,COLORREF color) {
    RECT r{x,y,x+w,y+h};SetDCBrushColor(dc,color);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void line(HDC dc,int x,int y,int size,COLORREF color,const wstring &text,
          int width=390,bool center=false,int weight=FW_NORMAL) {
    auto font=CreateFontW(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
    auto old=SelectObject(dc,font);SetTextColor(dc,color);
    RECT area{x,y,x+width,y+size+10};
    DrawTextW(dc,text.c_str(),-1,&area,DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS|(center?DT_CENTER:DT_LEFT));
    SelectObject(dc,old);DeleteObject(font);
}
constexpr int pw=448,ph=253;
void paint(HWND w) {
    PAINTSTRUCT ps;auto out=BeginPaint(w,&ps);
    auto dc=CreateCompatibleDC(out); auto bitmap=CreateCompatibleBitmap(out,pw,ph);
    auto old=SelectObject(dc,bitmap);SetBkMode(dc,TRANSPARENT);box(dc,0,0,pw,ph,bg);
    bool live=match.owned,video=lastVideo>0 && now()-lastVideo<3000;
    auto accent=live?red:analyzing?green:muted;
    box(dc,22,22,9,9,accent);
    line(dc,40,16,15,ink,L"OW  /  AUTOREC",190,false,FW_BOLD);
    line(dc,311,16,14,muted,language==1?ui(L"EN    ·    本地识别",L"EN  ·  Local OCR"):language==2?ui(L"中文    ·    本地识别",L"ZH  ·  Local OCR"):ui(L"中英    ·    本地识别",L"EN/ZH  ·  Local OCR"),130);
    wstring status=failed?ui(L"识别不可用",L"Detection unavailable"):!activeScene?ui(L"请选择 OW AutoRec 场景",L"Select OW AutoRec scene"):
        live?ui(L"正在录制",L"Recording"):wasBusy?ui(L"OBS 手动录制中",L"Manual OBS recording"):!match.enabled?ui(L"自动录制已暂停",L"Auto recording paused"):
        match.pending?ui(L"正在启动",L"Starting"):!video?ui(L"等待游戏画面",L"Waiting for video"):ui(L"等待开局",L"Waiting for match");
    if(live) {
        auto secs=(now()-match.startAt)/1000;
        wchar_t time[48];swprintf_s(time,L"   %02lld:%02lld",secs/60,secs%60);
        status+=time;
        if(match.due) status=wstring(ui(L"结算  ",L"Result  "))+(result(match.outcome)?fs::path(label(match.outcome)).wstring():L"UNKNOWN")+
            L"  ·  "+std::to_wstring(std::max(0LL,(match.due-now()+999)/1000))+ui(L" 秒后保存",L"s to save");
    }
    line(dc,21,49,27,accent,status,410,false,FW_BOLD);
    wstring detail=failed?ui(L"检查 Windows OCR 语言包及 OBS 日志",L"Check Windows OCR languages and the OBS log."):
        live && !video?ui(L"游戏画面中断，持续 90 秒将自动保存",L"Video lost. Saves after 90 seconds without video."):
        live?ui(L"换边和加时继续录制",L"Recording through side switches and overtime"):wasBusy?ui(L"自动控制已让出，不会停止本次录像",L"Manual recording stays under your control."):
        video && note==ui(L"等待守望先锋画面",L"Waiting for Overwatch")?ui(L"正在检测地图投票和英雄选择",L"Watching for map voting or hero selection"):note;
    line(dc,23,96,15,muted,detail,405);
    box(dc,22,135,404,1,card);
    line(dc,23,148,14,muted,saved.empty()?ui(L"录像仅保存在本机   /   游戏音频",L"Local recordings   /   Game audio"):ui(L"最近   ",L"Latest   ")+saved,405);
    wstring labels[]={match.enabled?ui(L"暂停自动",L"Pause auto"):ui(L"恢复自动",L"Resume auto"), live?ui(L"结束并保存",L"Stop & save"):ui(L"手动补录",L"Start now"),ui(L"录像目录",L"Open folder")};
    for(int i=0;i<3;i++) {
        int x=22+i*138;
        box(dc,x,190,128,42,i==1?accent:card);
        line(dc,x,199,16,i==1?bg:ink,labels[i],128,true,FW_BOLD);
    }
    BitBlt(out,0,0,pw,ph,dc,0,0,SRCCOPY);
    SelectObject(dc,old); DeleteObject(bitmap); DeleteDC(dc);EndPaint(w,&ps);
}
void stopOwnedRecording() {
    if(!match.owned || match.stopping) return;
    manualStop=true;
    match.next=false;
    perform(match.end());
}
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    try {
        switch(msg) {
        case WM_TIMER: if(ready) tick();return 0;
        case WM_HOTKEY: if(ready && wp==2) stopOwnedRecording();return 0;
        case WM_PAINT: paint(w);return 0;
        case WM_CLOSE: ShowWindow(w,SW_HIDE);return 0;
        case WM_LBUTTONUP:{
            int x=LOWORD(lp)-22,y=HIWORD(lp);
            if(x<0 || x>=404 || x%138>=128 || y<190 || y>=232) break;
            if(x/138==0 && !match.owned && !match.pending) {
                match.enabled=!match.enabled; match.clear(now(),0);
            } else if(x/138==1) {
                if(match.owned) stopOwnedRecording();
                else if(!match.pending && !wasBusy && activeScene) {
                    match.enabled=true;perform(match.begin(now()));
                }
            } else if(x/138==2) ShellExecuteW(w,L"open",folder.c_str(),nullptr,nullptr,SW_SHOW);
            return 0;
        }}
    } catch(...) {blog(100,"[OW AutoRec] panel error");}
    return DefWindowProcW(w,msg,wp,lp);
}
void show(void*) {if(panel){ShowWindow(panel,SW_RESTORE);SetForegroundWindow(panel);}}
void shutdown() {
    if(!panel) return;
    ready=false; analyzing=false;
    KillTimer(panel,1);
    if(stopKey) {UnregisterHotKey(panel,2);stopKey=false;}
    if(attached) {obs_remove_main_rendered_callback(rendered,nullptr);attached=false;}
    {std::lock_guard<std::mutex> guard(lock);quit=true;}
    wake.notify_one();
    if(worker.joinable()) worker.join();
    if(target || surface) {
        obs_enter_graphics();
        if(target) gs_texrender_destroy(target);
        if(surface) gs_stagesurface_destroy(surface);
        obs_leave_graphics();target=surface=nullptr;
    }
    DestroyWindow(panel);panel=nullptr;UnregisterClassW(title,pluginInstance);
}
void startup() {
    wchar_t path[32768];
    GetModuleFileNameW(pluginInstance,path,32768);
    auto root=fs::path(path).parent_path().parent_path().parent_path();
    auto ini=root/L"autorec.ini";
    if(!fs::exists(ini)) {blog(200,"[OW AutoRec] no dedicated instance configuration");return;}
    GetPrivateProfileStringW(L"AutoRec",L"Output",L"",path,32768,ini.c_str());
    folder=path;
    if(!folder.is_absolute() || !fs::is_directory(folder)) {blog(100,"[OW AutoRec] invalid output");return;}
    auto setting=[&](const wchar_t* key,int v){return int(GetPrivateProfileIntW(L"AutoRec",key,v,ini.c_str()));};
    english=setting(L"UIEnglish",0)!=0;
    note=ui(L"等待守望先锋画面",L"Waiting for Overwatch");
    language=std::clamp(setting(L"Language",0),0,2);
    match.tail=std::clamp(setting(L"TailSeconds",0),0,60)*1000;
    match.limit=std::clamp(setting(L"LimitMinutes",60),5,180)*60000;
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=pluginInstance;wc.lpszClassName=title;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&wc);
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT r{0,0,pw,ph}; AdjustWindowRect(&r,style,FALSE);
    panel=CreateWindowW(title,title,style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,
                        nullptr,nullptr,pluginInstance,nullptr);
    if(!panel) return;
    inbox.reserve(W*H*4);worker=std::thread(analyze);
    obs_add_main_rendered_callback(rendered,nullptr);attached=true;
    SetTimer(panel,1,200,nullptr);ready=true;
    if(setting(L"ShowPanel",1)) ShowWindow(panel,SW_SHOWNOACTIVATE);
    blog(300,"[OW AutoRec] ready");
}
void event(int id,void*) noexcept {
    try {
        if(id==Loaded && !panel) startup();
        if(id==Exit) shutdown();
        if(id==Started && match.pending) {
            manualStop=false;match.started(now()); note=ui(L"录像已启动",L"Recording started");
            stopKey=RegisterHotKey(panel,2,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F9)!=0;
            blog(stopKey?300:200,"[OW AutoRec] stop key %s",stopKey?"Ctrl+Alt+F9":"unavailable");
        }
        if(id==Stopped && (match.owned || match.pending)) {
            if(stopKey) {UnregisterHotKey(panel,2);stopKey=false;}
            auto code=match.outcome;bool owned=match.owned,follow=match.next;
            bool manual=manualStop || !match.stopping;
            match.clear(now(),follow?0:manual?30000:4000);
            if(owned) archive(code);
            else note=ui(L"启动失败，请检查 OBS",L"Start failed. Check OBS.");
        }
    } catch(...) {note=ui(L"操作失败，原文件保留",L"Action failed. Original file kept.");blog(100,"[OW AutoRec] event error: %d",id);}
}
}
#define API extern "C" __declspec(dllexport)
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID) {if(why==DLL_PROCESS_ATTACH) pluginInstance=h;return TRUE;}
API void obs_module_set_pointer(void*) {}
API uint32_t obs_module_ver() {return 32u<<24;}
API const char* obs_module_name() {return "OW AutoRec";}
API const char* obs_module_description() {return "Local match recording for Overwatch";}
API bool obs_module_load() {
    if(!api::load()) return false;
    obs_frontend_add_event_callback(event,nullptr);
    obs_frontend_add_tools_menu_item("OW AutoRec",show,nullptr);
    return true;
}
API void obs_module_unload() {obs_frontend_remove_event_callback(event,nullptr);shutdown();}
