// SPDX-License-Identifier: GPL-2.0-or-later
// Minimal dynamic bindings to the public OBS Studio 32 API (Windows x64).
// https://github.com/obsproject/obs-studio/tree/32.0.4
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
namespace api {
using Callback=void(*)(void*);
using Event=void(*)(int,void*);
constexpr int Started=5, Stopped=7, Exit=17, Loaded=26;
constexpr int BGRA=5;
#define EXPORTS(X) \
 X(void,obs_add_main_rendered_callback,Callback,void*) \
 X(void,obs_remove_main_rendered_callback,Callback,void*) \
 X(void,obs_enter_graphics,void) X(void,obs_leave_graphics,void) \
 X(void,obs_render_main_texture_src_color_only,void) \
 X(void*,obs_get_main_texture,void) \
 X(uint32_t,gs_texture_get_width,void*) X(uint32_t,gs_texture_get_height,void*) \
 X(void*,gs_texrender_create,int,int) X(void,gs_texrender_destroy,void*) \
 X(void,gs_texrender_reset,void*) X(bool,gs_texrender_begin,void*,uint32_t,uint32_t) \
 X(void,gs_texrender_end,void*) X(void*,gs_texrender_get_texture,void*) \
 X(void,gs_ortho,float,float,float,float,float,float) \
 X(void*,gs_stagesurface_create,uint32_t,uint32_t,int) X(void,gs_stagesurface_destroy,void*) \
 X(void,gs_stage_texture,void*,void*) \
 X(bool,gs_stagesurface_map,void*,uint8_t**,uint32_t*) X(void,gs_stagesurface_unmap,void*) \
 X(void,bfree,void*) X(void,blog,int,const char*,...) \
 X(void,obs_frontend_add_tools_menu_item,const char*,Callback,void*) \
 X(void,obs_frontend_add_event_callback,Event,void*) X(void,obs_frontend_remove_event_callback,Event,void*) \
 X(void,obs_frontend_recording_start,void) X(void,obs_frontend_recording_stop,void) \
 X(bool,obs_frontend_recording_active,void) X(char*,obs_frontend_get_last_recording,void) \
 X(void*,obs_frontend_get_current_scene,void) X(const char*,obs_source_get_name,void*) X(void,obs_source_release,void*)
#define DECL(ret,name,...) inline ret (*name)(__VA_ARGS__)=nullptr;
EXPORTS(DECL)
#undef DECL
inline bool load() {
    auto core=GetModuleHandleW(L"obs.dll"),front=GetModuleHandleW(L"obs-frontend-api.dll");
    if(!core || !front) return false;
#define GET(ret,name,...) { auto proc=GetProcAddress(core,#name); if(!proc) proc=GetProcAddress(front,#name); \
    if(!proc) return false; std::memcpy(&name,&proc,sizeof(proc)); }
    EXPORTS(GET)
#undef GET
    return true;
}
#undef EXPORTS
}
