/* SDL3 HOME host. The menu is desktop UI; game pixels stay engine RGB565. */
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "pixelica/font.h"
#include "pixelica_console.h"
#include "model.h"
#include "desktop_text.h"
#include "controls.h"
#if defined(__APPLE__)
#include <mach/mach.h>
#elif defined(__linux__)
#include <unistd.h>
#endif
#include "performance.h"
#define VW 800
#define VH 1040
#define GW PIXELICA_CONSOLE_WIDTH
#define GH PIXELICA_CONSOLE_HEIGHT
#define HOME_BUTTON (1u<<8)
#define MENU_BUTTON (1u<<9)
#define GAME_MENU_BUTTON (1u<<10)
#define HOME_X 366
#define HOME_Y 1008
#define HOME_W 68
#define HOME_H 26
#define GAME_X 80
#define GAME_Y 115
#define GAME_W 640
#define GAME_H 480
#define LW PIXELICA_CONSOLE_LOWER_WIDTH
#define LH PIXELICA_CONSOLE_LOWER_HEIGHT
#define LOWER_X 80
#define LOWER_Y 646
typedef struct TextCache { char text[256]; SDL_Texture *texture; int w,h,px; } TextCache;
typedef struct App {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *game_texture, *lower_texture;
    SDL_Texture *footer_icons[5];
    SDL_Gamepad *pad;
    ConsoleGameInfo games[CONSOLE_MAX_GAMES];
    ConsoleMenu menu;
    TextCache text[512]; size_t text_count, text_evict;
    ConsoleDesktopFont *desktop_font;
    SDL_Texture *covers[CONSOLE_MAX_GAMES];
    SDL_SharedObject *module;
    const PIXELICA_ConsoleGame *api;
    PIXELICA_ConsoleHost host;
    void *state;
    int active, playing, panel, quit, failed, testing, vsync;
    unsigned rejected;
    int focus_paused, game_fault, home_focus;
    uint32_t pending_menu;
    uint32_t pending_pressed, pending_pointer;
    uint32_t previous, repeat_buttons;
    Uint64 repeat_at;
    uint16_t pixels[GW*GH], lower_pixels[LW*LH]; uint32_t argb[GW*GH];
    char status[256];
    char *save_root;
    const char *root;
    double accumulator;
    ConsolePerformance perf;
    double load_ms, checkpoint_ms;
    uint64_t baseline_rss, peak_rss;
    int perf_overlay, benchmark;
    double display_fps; Uint64 display_last;
    const char *report_root;
    char report_path[1400];
    ConsoleControls controls;
    char controls_path[1200],binding_status[160];
    int binding_open,binding_row,binding_wait,input_blocked;
    uint32_t virtual_held,virtual_pressed,binding_pad;
} App;
static void message(App *a,const char *s) { SDL_snprintf(a->status,sizeof a->status,"%s",s); }
static int join(char *out,size_t cap,const char *dir,const char *name)
{
    int n=SDL_snprintf(out,cap,"%s/%s",dir,name);
    return n>=0 && (size_t)n<cap;
}
static SDL_EnumerationResult SDLCALL discover(void *userdata,const char *dirname,const char *fname)
{
    App *a=userdata;
    char dir[1024],path[1200]; SDL_PathInfo info;
    ConsoleGameInfo g; void *data; size_t size=0u, i; const char *reason;
    if (!join(dir,sizeof dir,dirname,fname) || !SDL_GetPathInfo(dir,&info) || info.type!=SDL_PATHTYPE_DIRECTORY)
        return SDL_ENUM_CONTINUE;
    if (!join(path,sizeof path,dir,"game.ini") || !SDL_GetPathInfo(path,&info)) return SDL_ENUM_CONTINUE;
    if (info.type!=SDL_PATHTYPE_FILE || info.size>4096u) { fprintf(stderr,"console: invalid manifest: %s\n",path); return SDL_ENUM_CONTINUE; }
    data=SDL_LoadFile(path,&size);
    if (data==NULL) return SDL_ENUM_CONTINUE;
    if (!console_manifest_ex(data,size,&g,&reason)) {
        ++a->rejected;fprintf(stderr,"console: %s: %s\n",path,reason);SDL_free(data);return SDL_ENUM_CONTINUE;
    }
    SDL_free(data);
    if(strcmp(g.platform,PIXELICA_CONSOLE_NATIVE_TAG)!=0) {
        ++a->rejected;fprintf(stderr,"console: %s targets %s; host needs %s\n",g.id,g.platform,PIXELICA_CONSOLE_NATIVE_TAG);return SDL_ENUM_CONTINUE;
    }
    if(!join(path,sizeof path,dir,g.library) || !SDL_GetPathInfo(path,&info) || info.type!=SDL_PATHTYPE_FILE) {
        ++a->rejected;fprintf(stderr,"console: %s: module missing\n",g.id);return SDL_ENUM_CONTINUE;
    }
    if(!join(path,sizeof path,dir,g.icon) || !SDL_GetPathInfo(path,&info) || info.type!=SDL_PATHTYPE_FILE || info.size>4u*1024u*1024u) {
        ++a->rejected;fprintf(stderr,"console: %s: icon missing or too large\n",g.id);return SDL_ENUM_CONTINUE;
    }
    {SDL_Surface *icon=SDL_LoadBMP(path);
     if(icon==NULL || icon->w!=128 || icon->h!=128) {
        SDL_DestroySurface(icon);++a->rejected;fprintf(stderr,"console: %s: icon must be a 128x128 BMP\n",g.id);return SDL_ENUM_CONTINUE;
     }SDL_DestroySurface(icon);}
    for(i=0u;i<a->menu.count;++i) if (strcmp(a->games[i].id,g.id)==0) {
        fprintf(stderr,"console: duplicate game id: %s\n",g.id); return SDL_ENUM_CONTINUE;
    }
    if (a->menu.count==CONSOLE_MAX_GAMES) { message(a,"Game limit reached (256)"); return SDL_ENUM_CONTINUE; }
    SDL_snprintf(g.directory,sizeof g.directory,"%s",dir);
    a->games[a->menu.count++]=g;
    return SDL_ENUM_CONTINUE;
}
static int compare_games(const void *x,const void *y)
{
    return strcmp(((const ConsoleGameInfo *)x)->id,((const ConsoleGameInfo *)y)->id);
}
static SDL_Texture *load_cover(App *a,size_t index)
{
    char path[1200]; SDL_Surface *raw=NULL,*surface;
    SDL_PathInfo info;
    if(join(path,sizeof path,a->games[index].directory,a->games[index].icon) && SDL_GetPathInfo(path,&info) &&
        info.type==SDL_PATHTYPE_FILE && info.size<=4u*1024u*1024u) raw=SDL_LoadBMP(path);
    if(raw!=NULL && (raw->w>1024 || raw->h>1024)) {SDL_DestroySurface(raw);raw=NULL;}
    if(raw!=NULL) {surface=SDL_ConvertSurface(raw,SDL_PIXELFORMAT_ARGB8888);SDL_DestroySurface(raw);}
    else {
        unsigned base=a->games[index].color;
        surface=SDL_CreateSurface(128,128,SDL_PIXELFORMAT_ARGB8888);
        if(surface!=NULL) for(int y=0;y<128;++y)for(int x=0;x<128;++x) {
            Uint32 *row=(Uint32 *)((Uint8 *)surface->pixels+(size_t)y*(size_t)surface->pitch);
            unsigned c=base;
            if(y>83+(x/17)%3*5)c=0x274B4Au;
            else if(y<72 && (x*29+y*17)%293==0)c=0xE2E9DBu;
            else if((x-96)*(x-96)+(y-29)*(y-29)<144)c=0xF8E6BEu;
            row[x]=0xff000000u|c;
        }
    }
    if(surface==NULL)return NULL;
    /* Rounded alpha corners, independent of the HOME card's background. */
    {int r=surface->w<surface->h?surface->w/12:surface->h/12;
     for(int y=0;y<surface->h;++y)for(int x=0;x<surface->w;++x) {
        int dx=x<r?r-x:(x>=surface->w-r?x-(surface->w-r-1):0);
        int dy=y<r?r-y:(y>=surface->h-r?y-(surface->h-r-1):0);
        if(dx*dx+dy*dy>r*r) {
            Uint32 *row=(Uint32 *)((Uint8 *)surface->pixels+(size_t)y*(size_t)surface->pitch);row[x]=0;
        }
     }}
    {SDL_Texture *texture=SDL_CreateTextureFromSurface(a->renderer,surface);SDL_DestroySurface(surface);
     if(texture!=NULL){SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_NEAREST);SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);}
     return texture;}
}
static void scan(App *a)
{
    for(size_t i=0;i<a->menu.count;++i){SDL_DestroyTexture(a->covers[i]);a->covers[i]=NULL;}
    a->rejected=0u; a->menu.count=0u; a->menu.selected=0u; a->menu.grid=0u;
    a->menu.all=0; a->menu.footer_focus=0;
    if (!SDL_EnumerateDirectory(a->root,discover,a)) {
        message(a,"Cannot read game folder. Check --games path.");
        fprintf(stderr,"console: %s\n",SDL_GetError());
    } else {
        qsort(a->games,a->menu.count,sizeof a->games[0],compare_games);
        for(size_t i=0;i<a->menu.count;++i)a->covers[i]=load_cover(a,i);
        SDL_snprintf(a->status,sizeof a->status,"%zu local games / %u rejected (see log) / F5 rescan",a->menu.count,a->rejected);
    }
}
static uint64_t resident_bytes(void)
{
#if defined(__APPLE__)
    mach_task_basic_info_data_t info; mach_msg_type_number_t count=MACH_TASK_BASIC_INFO_COUNT;
    if(task_info(mach_task_self(),MACH_TASK_BASIC_INFO,(task_info_t)&info,&count)==KERN_SUCCESS)
        return (uint64_t)info.resident_size;
#elif defined(__linux__)
    FILE *f=fopen("/proc/self/statm","r"); unsigned long total=0,resident=0;
    if(f!=NULL){int ok=fscanf(f,"%lu %lu",&total,&resident);fclose(f);
        if(ok==2)return (uint64_t)resident*(uint64_t)sysconf(_SC_PAGESIZE);}
#endif
    return 0;
}
static int performance_report(App *a)
{
    char data[4096],temp[1450]; int n;
    if(a->active<0 || a->perf.count==0)return 1;
    n=SDL_snprintf(data,sizeof data,
        "{\n  \"schema\": 1, \"game_id\": \"%s\", \"platform\": \"%s\",\n"
        "  \"scope\": \"whole session; game callback includes update and top rendering\",\n"
        "  \"scenario\": \"%s\", \"renderer\": \"%s\",\n"
        "  \"samples\": %llu, \"simulated_seconds\": %.3f,\n"
        "  \"game_mean_ms\": %.6f, \"lower_mean_ms\": %.6f,\n"
        "  \"total_mean_ms\": %.6f, \"total_max_ms\": %.6f,\n"
        "  \"p95_upper_ms\": %.1f, \"over_16_667_ms\": %llu,\n"
        "  \"load_ms\": %.3f, \"checkpoint_max_ms\": %.3f,\n"
        "  \"process_baseline_rss_bytes\": %llu, \"process_sampled_peak_rss_bytes\": %llu,\n"
        "  \"memory_scope\": \"whole simulator process, sampled; not game allocation or hardware minimum\"\n}\n",
        a->games[a->active].id,PIXELICA_CONSOLE_NATIVE_TAG,
        a->benchmark?"fixed-step neutral input, unpaced, no warmup exclusion; excludes SDL presentation":"interactive; excludes SDL presentation",
        SDL_GetRendererName(a->renderer),(unsigned long long)a->perf.count,(double)a->perf.count/60.0,
        a->perf.game_sum/(double)a->perf.count,a->perf.lower_sum/(double)a->perf.count,
        a->perf.total_sum/(double)a->perf.count,a->perf.maximum,console_performance_p95(&a->perf),
        (unsigned long long)a->perf.over_budget,a->load_ms,a->checkpoint_ms,
        (unsigned long long)a->baseline_rss,(unsigned long long)a->peak_rss);
    if(n<0 || (size_t)n>=sizeof data)return 0;
    SDL_snprintf(temp,sizeof temp,"%s.tmp",a->report_path);
    if(!SDL_SaveFile(temp,data,(size_t)n) || !SDL_RenamePath(temp,a->report_path)){
        fprintf(stderr,"console: report write failed: %s: %s\n",a->report_path,SDL_GetError());return 0;}
    return 1;
}
static int checkpoint(App *a)
{
    Uint64 start=SDL_GetTicksNS();
    if (a->state!=NULL && a->api->checkpoint(a->state)!=0) {
        message(a,"Save failed. Retry HOME before closing."); return 0;
    }
    if(a->state!=NULL){double elapsed=(double)(SDL_GetTicksNS()-start)/1e6;
        if(elapsed>a->checkpoint_ms)a->checkpoint_ms=elapsed;
        if(!performance_report(a))a->failed=1;}
    return 1;
}
static void unload(App *a)
{
    if(!performance_report(a))a->failed=1;
    if (a->state!=NULL) a->api->destroy(a->state);
    a->state=NULL; a->api=NULL;
    if(a->module!=NULL) SDL_UnloadObject(a->module);
    a->module=NULL; a->active=-1; a->playing=0; a->focus_paused=0;a->game_fault=0;a->home_focus=0; a->accumulator=0.0;
}
static void launch(App *a,int index)
{
    char path[1200]; PIXELICA_ConsoleEntry entry; Uint64 load_start;
    if (index<0 || (size_t)index>=a->menu.count) return;
    if (a->active==index) { a->playing=1; a->panel=-1; a->accumulator=0; message(a,"Playing / Esc: game menu / HOME: exit"); return; }
    if (!checkpoint(a)) return;
    unload(a);
    if (!join(path,sizeof path,a->games[index].directory,a->games[index].library)) { message(a,"Module path is too long"); return; }
    memset(&a->perf,0,sizeof a->perf);a->checkpoint_ms=0;
    a->baseline_rss=resident_bytes();a->peak_rss=a->baseline_rss;load_start=SDL_GetTicksNS();
    a->module=SDL_LoadObject(path);
    if(a->module==NULL) { message(a,"Cannot load game module (see console log)"); fprintf(stderr,"console: %s\n",SDL_GetError()); return; }
    entry=(PIXELICA_ConsoleEntry)SDL_LoadFunction(a->module,"pixelica_console_game_v1");
    if(entry!=NULL) a->api=entry();
    if(a->api==NULL || a->api->abi!=PIXELICA_CONSOLE_ABI || a->api->size<sizeof *a->api ||
        a->api->lower_frame==NULL || a->api->create==NULL || a->api->frame==NULL || a->api->checkpoint==NULL || a->api->destroy==NULL) {
        unload(a); message(a,"Incompatible game ABI or missing entry point"); return;
    }
    a->host.abi=PIXELICA_CONSOLE_ABI; a->host.size=sizeof a->host;a->host.input_size=sizeof(PIXELICA_ConsoleInput);
    a->host.width=GW; a->host.height=GH; a->host.lower_width=LW; a->host.lower_height=LH; a->host.game_id=a->games[index].id; a->host.save_root=a->save_root;
    a->state=a->api->create(&a->host);
    if(a->state==NULL) { unload(a); message(a,"Game initialization failed"); return; }
    a->load_ms=(double)(SDL_GetTicksNS()-load_start)/1e6;
    {char name[128];SDL_snprintf(name,sizeof name,"%s-%llu.json",a->games[index].id,(unsigned long long)SDL_GetPerformanceCounter());
     if(!join(a->report_path,sizeof a->report_path,a->report_root,name)){unload(a);return;}}
    a->active=index; a->playing=1; a->panel=-1; a->accumulator=0;
    memset(a->pixels,0,sizeof a->pixels);
    memset(a->lower_pixels,0,sizeof a->lower_pixels);
    message(a,"Playing / Esc: game menu / HOME: exit");
}
static void home(App *a)
{
    a->playing=0; a->focus_paused=0;a->game_fault=0;a->home_focus=0; a->accumulator=0; a->menu.footer_focus=0;
    a->menu.all=0; a->panel=-1;
    if(a->active>=0) a->menu.selected=(size_t)a->active;
    if(checkpoint(a)) message(a,a->active>=0 ? "Paused and checkpoint saved  /  Select game to resume" : "HOME");
}
static int finish_game(App *a)
{
    int selected=a->active;
    if(!checkpoint(a))return 0;
    unload(a);
    if(selected>=0)a->menu.selected=(size_t)selected;
    home(a);message(a,"Game saved and closed / HOME");return 1;
}
static void activate_home(App *a)
{
    if(a->playing)(void)finish_game(a);else home(a);
}
static void accept(App *a)
{
    if(a->menu.footer_focus) {
        if(a->menu.footer==0) home(a);
        else { a->panel=a->menu.footer; a->menu.all=0; }
    } else if(a->panel>=0) { a->panel=-1; }
    else { int index=console_activate(&a->menu); if(index>=0) launch(a,index); }
}
static uint32_t keyboard_buttons(const bool *keys)
{
    ConsoleControls c;console_controls_default(&c);return console_controls_poll(&c,keys);
}
static uint32_t gamepad_buttons(SDL_Gamepad *pad)
{
    uint32_t b=0u;
    if(pad==NULL) return b;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_DPAD_UP)||SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTY)<-16000) b|=PIXELICA_CONSOLE_UP;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_DPAD_DOWN)||SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTY)>16000) b|=PIXELICA_CONSOLE_DOWN;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_DPAD_LEFT)||SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTX)<-16000) b|=PIXELICA_CONSOLE_LEFT;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_DPAD_RIGHT)||SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTX)>16000) b|=PIXELICA_CONSOLE_RIGHT;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_SOUTH)) b|=PIXELICA_CONSOLE_A;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_EAST)) b|=PIXELICA_CONSOLE_B;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_WEST)) b|=PIXELICA_CONSOLE_X;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_NORTH)) b|=PIXELICA_CONSOLE_Y;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_GUIDE)) b|=HOME_BUTTON;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_START)) b|=GAME_MENU_BUTTON;
        if(SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_BACK)) b|=MENU_BUTTON;
    return b;
}
static uint32_t input_buttons(App *a)
{
    if(!a->testing && SDL_GetKeyboardFocus()!=a->window) return 0u;
    return console_controls_poll(&a->controls,SDL_GetKeyboardState(NULL)) | gamepad_buttons(a->pad) | a->virtual_held;
}
static void attach_pad(App *a)
{
    int n=0; SDL_JoystickID *ids;
    if(a->pad!=NULL) return;
    ids=SDL_GetGamepads(&n);
    if(n>0) a->pad=SDL_OpenGamepad(ids[0]);
    SDL_free(ids);
}
static void color(App *a,unsigned rgb)
{
    SDL_SetRenderDrawColor(a->renderer,(Uint8)(rgb>>16),(Uint8)(rgb>>8),(Uint8)rgb,255u);
}
static void box(App *a,float x,float y,float w,float h,unsigned rgb)
{
    SDL_FRect r={x,y,w,h}; color(a,rgb); SDL_RenderFillRect(a->renderer,&r);
}
static void round_box(App *a,int x,int y,int w,int h,int radius,unsigned rgb)
{
    int i;
    box(a,(float)(x+radius),(float)y,(float)(w-2*radius),(float)h,rgb);
    box(a,(float)x,(float)(y+radius),(float)w,(float)(h-2*radius),rgb);
    for(i=0;i<radius;++i) {
        int d=radius-i, inset=radius;
        /* sqrt radius^2-d^2, using integer scan for small UI radii. */
        { int extent=0; while((extent+1)*(extent+1)+d*d<=radius*radius) ++extent;
          inset=radius-extent; }
        box(a,(float)(x+inset),(float)(y+i),(float)(w-2*inset),1,rgb);
        box(a,(float)(x+inset),(float)(y+h-1-i),(float)(w-2*inset),1,rgb);
    }
}
static TextCache *text_texture(App *a,const char *text,int px)
{
    TextCache *cache; SDL_Surface *surface;
    for(size_t i=0;i<a->text_count;++i)
        if(a->text[i].px==px && strcmp(a->text[i].text,text)==0) return &a->text[i];
    surface=console_desktop_text(a->desktop_font,text,px); if(surface==NULL)return NULL;
    if(a->text_count<512u) cache=&a->text[a->text_count];
    else {cache=&a->text[a->text_evict++%512u];SDL_DestroyTexture(cache->texture);cache->texture=NULL;}
    SDL_snprintf(cache->text,sizeof cache->text,"%s",text);
    cache->texture=SDL_CreateTextureFromSurface(a->renderer,surface);
    cache->w=surface->w;cache->h=surface->h;cache->px=px;SDL_DestroySurface(surface);
    if(cache->texture==NULL)return NULL;
    SDL_SetTextureScaleMode(cache->texture,SDL_SCALEMODE_LINEAR);
    if(a->text_count<512u)++a->text_count;
    return cache;
}
static void label(App *a,const char *s,float x,float y,float scale,unsigned rgb,float max_width,int center)
{
    TextCache *t=text_texture(a,s,(int)ceilf(scale*32.0f)); SDL_FRect dst;
    float factor=.5f;
    if(t==NULL)return;
    if((float)t->w*factor>max_width)factor=max_width/(float)t->w;
    dst.x=x-(center?(float)t->w*factor/2:0);dst.y=y;
    dst.w=(float)t->w*factor;dst.h=(float)t->h*factor;
    SDL_SetTextureColorMod(t->texture,(Uint8)(rgb>>16),(Uint8)(rgb>>8),(Uint8)rgb);
    SDL_RenderTexture(a->renderer,t->texture,NULL,&dst);
}
static void line(App *a,float x1,float y1,float x2,float y2,unsigned rgb)
{
    color(a,rgb); SDL_RenderLine(a->renderer,x1,y1,x2,y2);
}
/* Footer vector paths rasterized at 4x, then filtered down to 32px. */
static float stroke_segment(float x,float y,float ax,float ay,float bx,float by)
{
    float vx=bx-ax,vy=by-ay,t=((x-ax)*vx+(y-ay)*vy)/(vx*vx+vy*vy);
    if(t<0)t=0;
    if(t>1)t=1;
    return hypotf(x-ax-t*vx,y-ay-t*vy);
}
static float footer_distance(int kind,float x,float y)
{
    float d=100.0f;
#define SEG(ax,ay,bx,by) d=fminf(d,stroke_segment(x,y,ax,ay,bx,by))
#define RING(cx,cy,r) d=fminf(d,fabsf(hypotf(x-(cx),y-(cy))-(r)))
    if(kind==0) {
        SEG(4,15,16,5);SEG(16,5,28,15);SEG(7,13,7,27);SEG(7,27,25,27);SEG(25,27,25,13);
        SEG(13,27,13,19);SEG(13,19,19,19);SEG(19,19,19,27);
    }else if(kind==1) {
        SEG(16,5,16,21);SEG(10,15,16,21);SEG(16,21,22,15);
        SEG(6,22,6,27);SEG(6,27,26,27);SEG(26,27,26,22);
    }else if(kind==2) {
        SEG(11,6,27,6);SEG(27,6,27,22);SEG(27,22,24,22);SEG(11,6,11,9);
        SEG(5,12,22,12);SEG(22,12,22,28);SEG(22,28,5,28);SEG(5,28,5,12);
        SEG(5,24,11,18);SEG(11,18,18,25);SEG(18,25,22,21);RING(17,17,1);
    }else if(kind==3) {
        RING(11,10,4);RING(23,11,3.5f);
        SEG(4,27,5,22);SEG(5,22,8,19);SEG(8,19,14,19);SEG(14,19,17,22);SEG(17,22,18,27);
        SEG(20,20,25,20);SEG(25,20,28,23);SEG(28,23,29,27);
    }else {
        RING(16,16,4);
        for(int i=0;i<32;++i) {
            float a=(float)i*6.2831853f/32,b=(float)(i+1)*6.2831853f/32;
            float r=(i%4==0||i%4==3)?10.8f:13.0f;
            int next=(i+1)%32;float r2=(next%4==0||next%4==3)?10.8f:13.0f;
            SEG(16+cosf(a)*r,16+sinf(a)*r,16+cosf(b)*r2,16+sinf(b)*r2);
        }
    }
#undef SEG
#undef RING
    return d;
}
static void footer_icon(App *a,int kind,float x,float y,unsigned rgb)
{
    SDL_FRect dst={x,y,32,32};
    if(a->footer_icons[kind]==NULL) {
        SDL_Surface *surface=SDL_CreateSurface(128,128,SDL_PIXELFORMAT_ARGB8888);
        if(surface==NULL)return;
        for(int py=0;py<128;++py)for(int px=0;px<128;++px) {
            float distance=footer_distance(kind,((float)px+.5f)/4,((float)py+.5f)/4);
            float alpha=(1.35f-distance)*4; if(alpha<0)alpha=0;if(alpha>1)alpha=1;
            Uint32 *row=(Uint32 *)((Uint8 *)surface->pixels+(size_t)py*(size_t)surface->pitch);
            row[px]=((Uint32)(alpha*255)<<24)|0xffffffu;
        }
        a->footer_icons[kind]=SDL_CreateTextureFromSurface(a->renderer,surface);SDL_DestroySurface(surface);
        if(a->footer_icons[kind]==NULL)return;
        SDL_SetTextureScaleMode(a->footer_icons[kind],SDL_SCALEMODE_LINEAR);
    }
    SDL_SetTextureColorMod(a->footer_icons[kind],(Uint8)(rgb>>16),(Uint8)(rgb>>8),(Uint8)rgb);
    SDL_RenderTexture(a->renderer,a->footer_icons[kind],NULL,&dst);
}
static void icon(App *a,int kind,float x,float y,float s,unsigned rgb)
{
    int i;
    if(kind==6) {
        SDL_FRect outline={x,y+s*.15f,s,s*.65f};
        color(a,rgb); SDL_RenderRect(a->renderer,&outline);
        box(a,x+s*.17f,y+s*.39f,s*.26f,s*.07f,rgb);
        box(a,x+s*.265f,y+s*.295f,s*.07f,s*.26f,rgb);
        round_box(a,(int)(x+s*.72f),(int)(y+s*.32f),(int)(s*.1f),(int)(s*.1f),2,rgb);
        round_box(a,(int)(x+s*.6f),(int)(y+s*.48f),(int)(s*.1f),(int)(s*.1f),2,rgb);
    } else if(kind==3) {
        for(i=0;i<10;++i) {
            float t=(float)i*0.62831853f-1.5707963f,v=(float)(i+1)*0.62831853f-1.5707963f;
            float r=(i%2==0)?.48f:.21f, r2=(i%2==0)?.21f:.48f;
            line(a,x+s*.5f+cosf(t)*s*r,y+s*.5f+sinf(t)*s*r,
                x+s*.5f+cosf(v)*s*r2,y+s*.5f+sinf(v)*s*r2,rgb);
        }
    } else if(kind==2) {
        SDL_FRect body={x+s*.05f,y+s*.35f,s*.9f,s*.4f};
        color(a,rgb); SDL_RenderRect(a->renderer,&body);
        line(a,x+s*.2f,y+s*.35f,x+s*.3f,y+s*.1f,rgb);
        line(a,x+s*.3f,y+s*.1f,x+s*.7f,y+s*.1f,rgb);
        line(a,x+s*.7f,y+s*.1f,x+s*.8f,y+s*.35f,rgb);
        box(a,x+s*.15f,y+s*.75f,s*.12f,s*.12f,rgb);
        box(a,x+s*.73f,y+s*.75f,s*.12f,s*.12f,rgb);
    } else if(kind==5) {
        const unsigned colors[]={0x719B99u,0xC6A16Fu,0x9996BAu};
        for(i=0;i<3;++i) {
            int bx=(int)(x+(float)i*s*.31f),by=(int)(y+(float)(2-i)*s*.07f);
            int bw=(int)(s*.24f),bh=(int)(s*.76f);
            round_box(a,bx,by,bw,bh,2,colors[i]);
            box(a,(float)bx+s*.04f,(float)by+s*.12f,s*.16f,s*.045f,0xEEF2F2u);
            box(a,(float)bx+s*.04f,(float)by+(float)bh-s*.14f,s*.16f,s*.035f,0xEEF2F2u);
        }
        box(a,x-s*.05f,y+s*.92f,s,s*.05f,rgb);
    } else if(kind==0) {
        for(i=0;i<24;++i) {
            float u=(float)i*6.2831853f/24, v=(float)(i+1)*6.2831853f/24;
            line(a,x+s*.5f+cosf(u)*s*.4f,y+s*.5f+sinf(u)*s*.4f,x+s*.5f+cosf(v)*s*.4f,y+s*.5f+sinf(v)*s*.4f,rgb);
        }
        line(a,x+s*.2f,y+s*.5f,x+s*.7f,y+s*.5f,rgb);
        line(a,x+s*.45f,y+s*.25f,x+s*.45f,y+s*.75f,rgb);
    } else {
        float px[6]={0,.5f,1,.8f,.2f,0},py[6]={.4f,0,.4f,1,1,.4f};
        for(i=0;i<5;++i) line(a,x+px[i]*s,y+py[i]*s,x+px[i+1]*s,y+py[i+1]*s,rgb);
        line(a,x+s*.35f,y+s*.4f,x+s*.65f,y+s*.4f,rgb);
    }
}
static void cover_image(App *a,size_t index,float x,float y,float w,float h)
{
    SDL_FRect dst={x,y,w,h};
    if(index<a->menu.count && a->covers[index]!=NULL)SDL_RenderTexture(a->renderer,a->covers[index],NULL,&dst);
}
static void empty_slot(App *a,int x,int y)
{
    round_box(a,x,y,98,94,12,0xD4DEE7u);
    for(int d=12;d<86;d+=13) {
        line(a,(float)(x+d),(float)(y+4),(float)(x+d+6),(float)(y+4),0xAABCCCu);
        line(a,(float)(x+d),(float)(y+89),(float)(x+d+6),(float)(y+89),0xAABCCCu);
    }
    for(int d=14;d<82;d+=13) {
        line(a,(float)(x+4),(float)(y+d),(float)(x+4),(float)(y+d+6),0xAABCCCu);
        line(a,(float)(x+93),(float)(y+d),(float)(x+93),(float)(y+d+6),0xAABCCCu);
    }
}
static int inside(float x,float y,int rx,int ry,int rw,int rh)
{return x>=(float)rx && x<(float)(rx+rw) && y>=(float)ry && y<(float)(ry+rh);}
static void binding_toggle(App *a)
{
    a->binding_open=!a->binding_open;a->binding_pad=gamepad_buttons(a->pad);a->binding_wait=-1;a->binding_row=0;
    a->input_blocked=1;a->virtual_held=a->virtual_pressed=0;
    a->pending_pressed=a->pending_menu=0;a->accumulator=0;
    SDL_snprintf(a->binding_status,sizeof a->binding_status,"Choose an action, then press a key. Esc cancels; F6 closes.");
}
static void binding_key(App *a,SDL_Scancode key)
{
    if(key==SDL_SCANCODE_F6){binding_toggle(a);return;}
    if(a->binding_wait>=0){
        if(key==SDL_SCANCODE_ESCAPE){a->binding_wait=-1;return;}
        ConsoleControls next=a->controls;
        if(!console_controls_assign(&next,a->binding_wait,key)) {
            SDL_snprintf(a->binding_status,sizeof a->binding_status,"Key is reserved or already used. Choose another key.");return;
        }
        if(!console_controls_save(a->controls_path,&next)) {
            SDL_snprintf(a->binding_status,sizeof a->binding_status,"Cannot save binding. Previous controls kept.");return;
        }
        a->controls=next;a->binding_wait=-1;a->input_blocked=1;
        SDL_snprintf(a->binding_status,sizeof a->binding_status,"Saved. This action now uses the selected key.");return;
    }
    if(key==SDL_SCANCODE_ESCAPE){binding_toggle(a);return;}
    if(key==SDL_SCANCODE_UP && a->binding_row>0)--a->binding_row;
    if(key==SDL_SCANCODE_DOWN && a->binding_row+1<CONSOLE_CONTROL_COUNT)++a->binding_row;
    if(key==SDL_SCANCODE_RETURN||key==SDL_SCANCODE_SPACE)a->binding_wait=a->binding_row;
}
static void pointer(App *a,float x,float y,int twice)
{
    size_t start=a->menu.selected/6u*6u, i;
    if(a->binding_open){
        if(inside(x,y,204,244,392,CONSOLE_CONTROL_COUNT*42)) {
            a->binding_row=(int)((y-244)/42);a->binding_wait=a->binding_row;
        } else if(inside(x,y,220,740,160,40)) {
            ConsoleControls next;console_controls_default(&next);
            if(console_controls_save(a->controls_path,&next)){a->controls=next;a->binding_wait=-1;a->input_blocked=1;SDL_snprintf(a->binding_status,sizeof a->binding_status,"Default bindings restored.");}
            else SDL_snprintf(a->binding_status,sizeof a->binding_status,"Could not save defaults. Previous controls kept.");
        } else if(inside(x,y,420,740,160,40))binding_toggle(a);
        return;
    }
    if(inside(x,y,320,918,160,34)){binding_toggle(a);return;}
    {int control=console_control_hit(x,y);
     if(control>=0){a->virtual_held|=1u<<(unsigned)control;a->virtual_pressed|=1u<<(unsigned)control;return;}}
    if(inside(x,y,HOME_X,HOME_Y,HOME_W,HOME_H)){activate_home(a);return;}
    if(a->playing)return;
    if(inside(x,y,48,758,704,60)) {
        a->menu.footer=(int)((x-48)/140.8f); if(a->menu.footer>4) a->menu.footer=4;
        a->menu.footer_focus=1; accept(a); return;
    }
    if(inside(x,y,48,648,704,98)) {
        i=(size_t)((x-60)/114.0f);
        if(x>=60 && i<6u && start+i<=a->menu.count) {
            a->menu.selected=start+i; a->menu.footer_focus=0; a->panel=-1;
            a->menu.all=0;
            if(a->menu.selected==a->menu.count || twice) accept(a);
        }
        return;
    }
    if(inside(x,y,48,100,704,510)) {
        a->menu.footer_focus=0;
        if(a->menu.all) {
            size_t page=a->menu.grid/12u;
            int col=(int)((x-72)/170),row=(int)((y-180)/112);
            size_t index=page*12u+(size_t)(row*4+col);
            if(x>=72 && y>=180 && col>=0 && col<4 && row>=0 && row<3 && index<a->menu.count) {
                a->menu.grid=index; if(twice) launch(a,(int)index);
            }
        } else if(a->panel>=0) a->panel=-1;
        else accept(a);
    }
    if(inside(x,y,12,678,30,45)) console_move(&a->menu,-1,0);
    if(inside(x,y,758,678,30,45)) console_move(&a->menu,1,0);
}
static void render(App *a)
{
    size_t i, start=a->menu.selected/6u*6u;
    char text[128]; SDL_Time now; SDL_DateTime date;
    unsigned preview=0x41596Bu;
    color(a,0xF6F7F9u); SDL_RenderClear(a->renderer);
    label(a,"Pixellica Virtual Console",26,22,1.8f,0x20262Fu,550,0);
    label(a,"Desktop Edition",592,28,1.1f,0x73808Bu,200,0);
    round_box(a,24,72,752,780,28,0x242C38u);
    round_box(a,48,100,704,510,26,preview);
    if(!a->playing) label(a,"PIXELLICA",72,120,1.3f,0xE5ECF2u,230,0);
    if(!a->playing && SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now,&date,true)) {
        SDL_snprintf(text,sizeof text,"%02d:%02d",date.hour,date.minute); label(a,text,694,120,1.3f,0xE5ECF2u,100,1);
    }
    if(a->playing) {
        SDL_FRect dst={GAME_X,GAME_Y,GAME_W,GAME_H}; /* integer 2x, 4:3 */
        for(i=0u;i<GW*GH;++i) {
            unsigned p=a->pixels[i],r=p>>11,g=(p>>5)&63u,b=p&31u;
            a->argb[i]=0xff000000u|(((r<<3)|(r>>2))<<16)|(((g<<2)|(g>>4))<<8)|((b<<3)|(b>>2));
        }
        SDL_UpdateTexture(a->game_texture,NULL,a->argb,(int)GW*4);
        SDL_RenderTexture(a->renderer,a->game_texture,NULL,&dst);
    } else if(a->panel>=0) {
        const char *titles[]={"HOME","Downloads","Album","Friends","Settings"};
        label(a,titles[a->panel],400,250,2.5f,0xffffffu,600,1);
        if(a->panel==4) {
            label(a,"320 x 240  /  60 Hz  /  RGB565",400,310,1.3f,0xDCE7EFu,640,1);
            label(a,"Keyboard + Mouse + Gamepad",400,348,1.3f,0xDCE7EFu,640,1);
            label(a,"F5: refresh local games   X: close paused game",400,390,1.0f,0xDCE7EFu,640,1);
        } else label(a,"Coming later / local games are ready",400,330,1.2f,0xDCE7EFu,640,1);
    } else if(a->menu.all) {
        label(a,"All Games",400,150,1.6f,0xffffffu,450,1);
        if(a->menu.count==0u) label(a,"No games found. Add a game folder, then F5.",400,330,1.1f,0xDCE7EFu,640,1);
        for(i=a->menu.grid/12u*12u;i<a->menu.count && i<a->menu.grid/12u*12u+12u;++i) {
            int pos=(int)(i%12u),x=72+pos%4*170,y=180+pos/4*112;
            if(i==a->menu.grid && !a->menu.footer_focus) round_box(a,x-4,y-4,164,104,12,0xffffffu);
            round_box(a,x,y,156,96,10,a->games[i].color);
            cover_image(a,i,(float)x+47,(float)y+4,62,62);
            label(a,a->games[i].title,(float)x+78,(float)y+71,1,0xffffffu,145,1);
        }
        SDL_snprintf(text,sizeof text,"%zu / %zu",a->menu.count? a->menu.grid/12u+1u:1u,a->menu.count?(a->menu.count+11u)/12u:1u);
        label(a,text,400,550,1.1f,0xffffffu,200,1);
    } else {
        if(a->menu.selected<a->menu.count) {
            round_box(a,304,211,192,192,20,0xD9E3EBu);
            cover_image(a,a->menu.selected,312,219,176,176);
        } else icon(a,5,370,268,60,0xffffffu);
        label(a,a->menu.selected<a->menu.count?a->games[a->menu.selected].title:"All Games",400,424,2.6f,0xffffffu,650,1);
        label(a,a->menu.selected<a->menu.count?"Select to play / Enter or A":"Open the complete library",400,483,1.3f,0xDCE7EFu,620,1);
        if(a->active>=0 && (size_t)a->active==a->menu.selected)
            label(a,"PAUSED  /  Resume your game",400,532,1.2f,0xffffffu,600,1);
    }
    if(a->playing) {
        SDL_FRect dst={LOWER_X,LOWER_Y,LW*2,LH*2};
        round_box(a,48,626,704,200,26,0x1D2633u);
        for(i=0u;i<LW*LH;++i) {
            unsigned p=a->lower_pixels[i],r=p>>11,g=(p>>5)&63u,b=p&31u;
            a->argb[i]=0xff000000u|(((r<<3)|(r>>2))<<16)|(((g<<2)|(g>>4))<<8)|((b<<3)|(b>>2));
        }
        SDL_UpdateTexture(a->lower_texture,NULL,a->argb,(int)LW*4);
        SDL_RenderTexture(a->renderer,a->lower_texture,NULL,&dst);
    } else {
    round_box(a,48,626,704,200,26,0xDDE5EDu);
    for(i=start;i<start+6u;++i) {
        int x=64+(int)(i-start)*114;
        if(i>a->menu.count){empty_slot(a,x,648);continue;}
        unsigned rgb=i<a->menu.count?a->games[i].color:0xEDF2F5u;
        if(i==a->menu.selected && !a->menu.footer_focus) round_box(a,x-5,643,108,104,15,0xffffffu);
        round_box(a,x,648,98,94,12,rgb);
        if(i<a->menu.count) {
            round_box(a,x+4,651,90,88,9,0x334856u);
            cover_image(a,i,(float)x+7,654,84,82);
        } else icon(a,5,(float)x+27,671,48,0x647D8Eu);
        {char caption[132];size_t off=0,last=0,len;unsigned units=0;uint32_t cp;
         const char *name=i<a->menu.count?a->games[i].title:"All Games";len=strlen(name);
         while(pixelica_utf8_next(name,len,&off,&cp)) {
            unsigned next=cp<128u?1u:2u;if(units+next>14u)break;units+=next;last=off;
         }
         memcpy(caption,name,last);caption[last]=0;
         if(last<len)SDL_strlcat(caption,"\xE2\x80\xA6",sizeof caption);
         label(a,caption,(float)x+49,746,.8f,0x536B7Eu,106,1);}
    }
    label(a,"<",34,681,1.5f,0xABB9C7u,24,1);
    label(a,">",766,681,1.5f,0xABB9C7u,24,1);
    for(i=0;i<5u;++i) {
        int x=64+(int)i*138;
        int selected=a->menu.footer_focus && a->menu.footer==(int)i;
        if(selected)round_box(a,x+30,758,56,56,15,0xC5D2DEu);
        footer_icon(a,(int)i,(float)x+42,770,selected?0x2E5C79u:0x536B7Eu);
    }
    SDL_snprintf(text,sizeof text,"%zu / %zu",a->menu.selected/6u+1u,console_page_count(a->menu.count));
    label(a,text,400,834,0.8f,0xA9B8C5u,180,1);
    }
    label(a,a->status,28,860,.8f,0x5B6F80u,744,0);
    label(a,"DIRECTION",116,880,.72f,0x8292A1u,170,1);
    label(a,"ACTION BUTTONS",662,880,.72f,0x8292A1u,200,1);
    {const char *glyphs[]={"^","v","<",">","A","B","X","Y"};
     const unsigned colors[]={0xDCE5EDu,0xDCE5EDu,0xDCE5EDu,0xDCE5EDu,0x8FB9AAu,0xD6A0A4u,0x99B6D0u,0xD9C285u};
     uint32_t held=a->virtual_held|console_controls_poll(&a->controls,SDL_GetKeyboardState(NULL))|gamepad_buttons(a->pad);
     for(int control=0;control<8;++control){int x,y;console_control_position(control,&x,&y);
        int down=(held&(1u<<(unsigned)control))!=0;
        round_box(a,x-21,y-19,42,42,19,down?0x48677Eu:0xC4CFD9u);
        round_box(a,x-19,y-19,38,38,18,down?0xB6C8D6u:colors[control]);
        label(a,glyphs[control],(float)x,(float)y-13,1.2f,0x344C60u,30,1);
        label(a,SDL_GetScancodeName(a->controls.keys[control][0]),(float)x,(float)y+23,.62f,0x7B8E9Eu,76,1);
     }}
    round_box(a,320,918,160,34,10,0xE0E7EEu);
    label(a,"Key bindings",400,925,.95f,0x536B7Eu,146,1);
    label(a,"F6 to configure",400,963,.7f,0x8292A1u,200,1);
    round_box(a,HOME_X,HOME_Y,HOME_W,HOME_H,9,a->home_focus?0xB8CDDCu:0xDDE5EDu);
    label(a,"HOME",400,1012,.86f,0x415F76u,58,1);
    {Uint64 display_now=SDL_GetTicksNS();if(a->display_last && display_now>a->display_last){double fps=1e9/(double)(display_now-a->display_last);
        a->display_fps=a->display_fps==0?fps:a->display_fps*.9+fps*.1;}a->display_last=display_now;}
    if(a->perf_overlay && a->playing && a->perf.count){char perftext[160];
        round_box(a,88,122,624,63,8,0x192A38u);
        SDL_snprintf(perftext,sizeof perftext,"Game %.2f + lower %.2f ms | p95 <= %.1f | F7",a->perf.game_sum/(double)a->perf.count,
            a->perf.lower_sum/(double)a->perf.count,console_performance_p95(&a->perf));
        label(a,perftext,102,130,.75f,0xE1EBF4u,596,0);
        SDL_snprintf(perftext,sizeof perftext,"Display %.1f fps | RSS %.1f MiB | slow %llu / %llu",a->display_fps,(double)a->peak_rss/1048576.0,
            (unsigned long long)a->perf.over_budget,(unsigned long long)a->perf.count);
        label(a,perftext,102,156,.75f,0xE1EBF4u,596,0);
    }
    if(a->binding_open){
        SDL_SetRenderDrawBlendMode(a->renderer,SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(a->renderer,16,24,38,175);
        {SDL_FRect veil={0,0,VW,VH};SDL_RenderFillRect(a->renderer,&veil);}
        SDL_SetRenderDrawBlendMode(a->renderer,SDL_BLENDMODE_NONE);
        round_box(a,180,164,440,656,22,0xF3F6F8u);
        label(a,"Key bindings",400,186,1.7f,0x2E485Cu,400,1);
        for(int control=0;control<CONSOLE_CONTROL_COUNT;++control){int y=244+control*42;char keys[100]={0};
            if(control==a->binding_row)round_box(a,204,y,392,38,8,0xDCE7EFu);
            label(a,console_control_name(control),220,(float)y+9,.95f,0x3A566Bu,176,0);
            if(a->binding_wait==control)SDL_strlcpy(keys,"Press a key...",sizeof keys);
            else for(int k=0;k<3;++k)if(a->controls.keys[control][k]!=0){if(keys[0])SDL_strlcat(keys," / ",sizeof keys);SDL_strlcat(keys,SDL_GetScancodeName(a->controls.keys[control][k]),sizeof keys);}
            label(a,keys,410,(float)y+10,.85f,0x607C90u,192,0); /* align below */
        }
        label(a,a->binding_status,400,716,.68f,0x637E91u,392,1);
        round_box(a,220,740,160,40,10,0xDFE7EDu);label(a,"Restore defaults",300,750,.9f,0x3A566Bu,146,1);
        round_box(a,420,740,160,40,10,0xC8DDE8u);label(a,"Done",500,750,.95f,0x3A566Bu,146,1);
        label(a,"Changes are saved automatically",400,794,.7f,0x8292A1u,392,1);
    }

}
static int screenshot(App *a,const char *path)
{
    SDL_Surface *s=SDL_RenderReadPixels(a->renderer,NULL); int ok;
    if(s==NULL) return 0;
    ok=SDL_SaveBMP(s,path); SDL_DestroySurface(s); return ok;
}
static int frame(App *a,double dt,PIXELICA_ConsoleInput *input)
{
    PIXELICA_ConsoleInput safe=*input;
    safe.held&=255u;safe.pressed&=255u;
    safe.pointer_x=safe.pointer_y=safe.lower_pointer_x=safe.lower_pointer_y=-1;
    safe.pointer_down=safe.pointer_pressed=safe.lower_pointer_down=safe.lower_pointer_pressed=0u;
    int result; Uint64 start,middle;
    if(a->focus_paused || a->game_fault || a->binding_open)return 1;
    start=SDL_GetTicksNS();
    result=a->api->frame(a->state,dt,&safe,a->pixels);
    middle=SDL_GetTicksNS();
    if(result==PIXELICA_CONSOLE_FRAME_HOME) {
        message(a,"Game requested HOME; press the console HOME button to exit");
        result=PIXELICA_CONSOLE_FRAME_OK;
    }
    if(result!=PIXELICA_CONSOLE_FRAME_OK) {
        a->game_fault=1; message(a,"Game frame failed / HOME to close"); return 0;
    }
    if(a->api->size>=sizeof *a->api && a->api->lower_frame!=NULL &&
        a->api->lower_frame(a->state,&safe,a->lower_pixels)!=0) {
        a->game_fault=1;message(a,"Auxiliary frame failed / HOME to close");return 0;
    }
    {Uint64 end=SDL_GetTicksNS();
     console_performance_add(&a->perf,(double)(middle-start)/1e6,(double)(end-middle)/1e6);
     if(a->perf.count%60u==1u){uint64_t rss=resident_bytes();if(rss>a->peak_rss)a->peak_rss=rss;}
     if(a->perf.count%600u==0u && !performance_report(a))a->failed=1;}
    return 1;
}
static int input_test(App *a)
{
    bool keys[SDL_SCANCODE_COUNT]={false};
    SDL_VirtualJoystickDesc desc;
    SDL_JoystickID id;
    SDL_Gamepad *pad;
    SDL_Joystick *stick;
    uint32_t buttons;
    keys[SDL_SCANCODE_RIGHT]=true; keys[SDL_SCANCODE_RETURN]=true; keys[SDL_SCANCODE_ESCAPE]=true;
    if(keyboard_buttons(keys)!=(PIXELICA_CONSOLE_RIGHT|PIXELICA_CONSOLE_A|GAME_MENU_BUTTON)) return 0;
    SDL_INIT_INTERFACE(&desc);
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD; desc.naxes=SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
    desc.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1u;
    desc.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1u;
    desc.name="Pixellica test controller";
    id=SDL_AttachVirtualJoystick(&desc); if(id==0u) return 0;
    pad=SDL_OpenGamepad(id); if(pad==NULL) {SDL_DetachVirtualJoystick(id);return 0;}
    stick=SDL_GetGamepadJoystick(pad);
    SDL_SetJoystickVirtualButton(stick,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,true);
    SDL_SetJoystickVirtualButton(stick,SDL_GAMEPAD_BUTTON_SOUTH,true);
    SDL_SetJoystickVirtualButton(stick,SDL_GAMEPAD_BUTTON_START,true);
    SDL_UpdateGamepads(); buttons=gamepad_buttons(pad);
    SDL_CloseGamepad(pad); SDL_DetachVirtualJoystick(id);
    if(buttons!=(PIXELICA_CONSOLE_RIGHT|PIXELICA_CONSOLE_A|GAME_MENU_BUTTON)) {fprintf(stderr,"virtual buttons=%u\n",(unsigned)buttons);return 0;}
    a->menu.selected=a->menu.count;
    pointer(a,400,300,0); if(!a->menu.all) return 0;
    home(a); a->menu.selected=0u;
    pointer(a,90,680,1); if(!a->playing || a->active!=0) return 0;
    pointer(a,400,780,0); if(!a->playing) return 0;
    pointer(a,725,40,0);if(!a->playing)return 0; /* no top-screen host menu */
    pointer(a,400,1020,0);if(a->playing || a->state!=NULL || a->quit)return 0;
    return 1;
}
static int controls_ui_test(App *a)
{
    ConsoleControls original=a->controls,loaded;
    char original_path[sizeof a->controls_path];
    PIXELICA_ConsoleInput input={0};uint16_t before[GW*GH];
    SDL_strlcpy(original_path,a->controls_path,sizeof original_path);
    if(SDL_snprintf(a->controls_path,sizeof a->controls_path,"%s/controls-selftest-%llu.ini",a->save_root,
        (unsigned long long)SDL_GetTicksNS())>=(int)sizeof a->controls_path)return 0;
    console_controls_default(&a->controls);memcpy(before,a->pixels,sizeof before);
    binding_toggle(a);pointer(a,250,422,0);
    if(!a->binding_open || a->binding_wait!=4)return 0;
    binding_key(a,SDL_SCANCODE_X); /* already bound to B */
    if(a->binding_wait!=4 || a->controls.keys[4][0]!=SDL_SCANCODE_Z)return 0;
    binding_key(a,SDL_SCANCODE_J);
    if(a->binding_wait!=-1 || a->controls.keys[4][0]!=SDL_SCANCODE_J)return 0;
    if(!console_controls_load(a->controls_path,&loaded) || memcmp(&loaded,&a->controls,sizeof loaded)!=0)return 0;
    input.held=PIXELICA_CONSOLE_RIGHT;
    if(!frame(a,1.0/60.0,&input) || memcmp(before,a->pixels,sizeof before)!=0)return 0;
    pointer(a,500,760,0);if(a->binding_open)return 0;
    SDL_RemovePath(a->controls_path);a->controls=original;SDL_strlcpy(a->controls_path,original_path,sizeof a->controls_path);
    a->input_blocked=0;
    for(int action=4;action<8;++action){int x,y;console_control_position(action,&x,&y);pointer(a,(float)x,(float)y,0);
        if((input_buttons(a)&(1u<<(unsigned)action))==0u)return 0;
        a->virtual_held=0;
        if((a->virtual_pressed&(1u<<(unsigned)action))==0u)return 0; /* quick release retains edge */
        a->virtual_pressed=0;
    }
    return 1;
}
static int test_save_failure(void *state) {(void)state;return 1;}
static int test_legacy_home(void *state,double dt,const PIXELICA_ConsoleInput *in,uint16_t *pixels)
{(void)state;(void)dt;(void)in;(void)pixels;return PIXELICA_CONSOLE_FRAME_HOME;}
static int self_test(App *a)
{
    PIXELICA_ConsoleInput input={0}; uint16_t before[GW*GH],lower_before[LW*LH];
    if(a->menu.count==0u || !input_test(a)) return 0;
    launch(a,0); if(!a->playing || !controls_ui_test(a)) return 0;
    input.pointer_x=150;input.pointer_down=1u;input.lower_pointer_x=40;input.lower_pointer_down=1u;
    input.held=1u<<31; /* Host removes unsupported buttons and pointer data. */
    if(!frame(a,1.0/60.0,&input)) return 0;
    memcpy(before,a->pixels,sizeof before);
    input.held=PIXELICA_CONSOLE_RIGHT;
    if(!frame(a,1.0/60.0,&input)) return 0;
    if(memcmp(before,a->pixels,sizeof before)==0) {
        input.held=PIXELICA_CONSOLE_LEFT;
        if(!frame(a,1.0/60.0,&input) || memcmp(before,a->pixels,sizeof before)==0) return 0;
    }
    home(a); if(a->playing || a->state==NULL) return 0;
    launch(a,0); if(!a->playing) return 0;
    home(a); if(!checkpoint(a)) return 0;
    memcpy(before,a->pixels,sizeof before);
    memcpy(lower_before,a->lower_pixels,sizeof lower_before);
    unload(a); launch(a,0); if(!a->playing) return 0;
    memset(&input,0,sizeof input);
    if(!frame(a,1.0/60.0,&input) || memcmp(before,a->pixels,sizeof before)!=0 ||
        memcmp(lower_before,a->lower_pixels,sizeof lower_before)!=0) return 0;
    {const PIXELICA_ConsoleGame *original=a->api;PIXELICA_ConsoleGame legacy=*original;
     legacy.frame=test_legacy_home;a->api=&legacy;
     if(!frame(a,1.0/60.0,&input) || !a->playing || a->state==NULL || a->quit)return 0;
     a->api=original;}
    input.held=0;input.menu_pressed=1u;
    if(!frame(a,1.0/60.0,&input) || !a->playing || a->state==NULL)return 0;
    if(!frame(a,1.0/60.0,&input) || !a->playing)return 0;
    input.menu_pressed=0;
    {void *state=a->state;const PIXELICA_ConsoleGame *original=a->api;PIXELICA_ConsoleGame failed=*original;
     failed.checkpoint=test_save_failure;a->api=&failed;
     pointer(a,400,1020,0);
     if(!a->playing || a->state!=state || a->quit)return 0;
     a->api=original;
     pointer(a,400,1020,0);
     if(a->playing || a->state!=NULL || a->quit)return 0;
    }
    home(a); render(a);
    puts("console: self-test passed (keyboard, pointer, virtual gamepad, dedicated HOME, save failure, checkpoint, exact reload)");
    return 1;
}
int main(int argc,char **argv)
{
    App *a; unsigned frames=0u, rendered=0u; int hidden=0,test=0,result=1;
    const char *root=NULL,*capture=NULL,*save=NULL,*reports=NULL; unsigned benchmark=0; int overlay=0;
    char default_root[1024];
    size_t select=0u; int all=0,play=0,bindings=0;
    Uint64 last;
    for(int i=1;i<argc;++i) {
        if(strcmp(argv[i],"--games")==0 && i+1<argc) root=argv[++i];
        else if(strcmp(argv[i],"--save-root")==0 && i+1<argc) save=argv[++i];
        else if(strcmp(argv[i],"--capture")==0 && i+1<argc) capture=argv[++i];
        else if(strcmp(argv[i],"--reports")==0 && i+1<argc)reports=argv[++i];
        else if(strcmp(argv[i],"--performance")==0)overlay=1;
        else if(strcmp(argv[i],"--benchmark")==0 && i+1<argc){char *end;const char *v=argv[++i];unsigned long n=strtoul(v,&end,10);
            if(!*v || *end || *v=='-' || n==0 || n>100000)return 2;
            benchmark=(unsigned)n;hidden=1;play=1;}
        else if(strcmp(argv[i],"--hidden")==0) hidden=1;
        else if(strcmp(argv[i],"--self-test")==0) {test=1; hidden=1;}
        else if(strcmp(argv[i],"--all")==0) all=1;
        else if(strcmp(argv[i],"--play")==0) play=1;
        else if(strcmp(argv[i],"--bindings")==0)bindings=1;
        else if((strcmp(argv[i],"--frames")==0 || strcmp(argv[i],"--select")==0) && i+1<argc) {
            int is_frames=strcmp(argv[i],"--frames")==0; char *end; const char *s=argv[++i]; unsigned long n=strtoul(s,&end,10);
            if(*s==0 || *end!=0 || *s=='-' || n>100000u) return 2;
            if(is_frames) frames=(unsigned)n; else select=(size_t)n;
        } else { fprintf(stderr,"usage: pixelica_console [--games folder] [--save-root folder] [--hidden --frames N] [--capture file.bmp] [--select N] [--all] [--play] [--self-test] [--performance] [--reports folder] [--benchmark ticks]\n"); return 2; }
    }
    if(hidden && frames==0u && !test) frames=1u;
    if(hidden) { SDL_SetHint(SDL_HINT_VIDEO_DRIVER,"dummy"); SDL_SetHint(SDL_HINT_RENDER_DRIVER,"software"); }
    if(test) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    SDL_SetMainReady();
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD)) {fprintf(stderr,"%s\n",SDL_GetError());return 1;}
    a=SDL_calloc(1,sizeof *a); if(a==NULL) {SDL_Quit(); return 1;}
    if(root==NULL) {
        const char *base=SDL_GetBasePath();
        if(base==NULL || !join(default_root,sizeof default_root,base,"games")) goto done;
        root=default_root;
    }
    a->active=-1; a->panel=-1; a->root=root;console_controls_default(&a->controls);a->binding_wait=-1;
    {char fontpath[1200];
     if(!join(fontpath,sizeof fontpath,SDL_GetBasePath(),"console-assets/NanumGothic-Regular.ttf"))goto done;
     a->desktop_font=console_desktop_font_open(fontpath);
     if(a->desktop_font==NULL){message(a,"Cannot load bundled desktop font");goto done;}}

    a->testing=test;
    a->save_root=save!=NULL?SDL_strdup(save):SDL_GetPrefPath("Pixellica","VirtualConsole");
    if(a->save_root==NULL || !SDL_CreateDirectory(a->save_root)) goto done;
    if(!join(a->controls_path,sizeof a->controls_path,a->save_root,"controls.ini"))goto done;
    {char report_dir[1200];if(!join(report_dir,sizeof report_dir,a->save_root,"reports"))goto done;
     a->report_root=reports!=NULL?reports:SDL_strdup(report_dir);}
    if(a->report_root==NULL || !SDL_CreateDirectory(a->report_root))goto done;
    a->perf_overlay=overlay;a->benchmark=benchmark!=0;
    (void)console_controls_load(a->controls_path,&a->controls);
    a->window=SDL_CreateWindow("Pixellica Virtual Console",hidden?VW:640,hidden?VH:832,SDL_WINDOW_RESIZABLE|(hidden?SDL_WINDOW_HIDDEN:0));
    if(a->window==NULL) goto done;
    a->renderer=SDL_CreateRenderer(a->window,NULL); if(a->renderer==NULL) goto done;
    SDL_SetRenderLogicalPresentation(a->renderer,VW,VH,SDL_LOGICAL_PRESENTATION_LETTERBOX);
    a->vsync=SDL_SetRenderVSync(a->renderer,1);
    a->game_texture=SDL_CreateTexture(a->renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,GW,GH);
    if(a->game_texture==NULL) goto done;
    SDL_SetTextureScaleMode(a->game_texture,SDL_SCALEMODE_NEAREST);
    a->lower_texture=SDL_CreateTexture(a->renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,LW,LH);
    if(a->lower_texture==NULL)goto done;
    SDL_SetTextureScaleMode(a->lower_texture,SDL_SCALEMODE_NEAREST);
    scan(a); if(select<=a->menu.count) a->menu.selected=select; a->menu.all=all;
    printf("console: games=%zu page=%zu/%zu items=%zu selected=%zu slots=6\n",a->menu.count,
        a->menu.selected/6u+1u,console_page_count(a->menu.count),
        console_page_items(a->menu.count,a->menu.selected/6u),a->menu.selected);
    attach_pad(a); last=SDL_GetTicksNS();
    if(test) {result=self_test(a)?0:1; if(capture!=NULL && !screenshot(a,capture)) result=1; goto done;}
    if(play){launch(a,(int)a->menu.selected);if(!a->playing)goto done;}
    if(benchmark){PIXELICA_ConsoleInput neutral={0};
        for(unsigned tick=0;tick<benchmark;++tick)if(!frame(a,1.0/60.0,&neutral)){a->failed=1;break;}
        render(a);if(capture!=NULL && !screenshot(a,capture))a->failed=1;
        if(!checkpoint(a))a->failed=1;
        printf("console: report=%s samples=%llu\n",a->report_path,(unsigned long long)a->perf.count);
        result=a->failed?1:0;goto done;}
    if(bindings)binding_toggle(a);
    while(!a->quit) {
        SDL_Event e; uint32_t b,pressed; PIXELICA_ConsoleInput input={0};

        int mouse_pressed=0;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_EVENT_QUIT) {if(checkpoint(a)) a->quit=1;}
            if(e.type==SDL_EVENT_GAMEPAD_ADDED) attach_pad(a);
            if(e.type==SDL_EVENT_GAMEPAD_REMOVED && a->pad!=NULL && SDL_GetGamepadID(a->pad)==e.gdevice.which) {
                SDL_CloseGamepad(a->pad); a->pad=NULL; attach_pad(a);
            }
            if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST){a->virtual_held=a->virtual_pressed=0;}
            if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST && a->playing) {
                a->focus_paused=1;a->virtual_held=a->virtual_pressed=0;a->accumulator=0;a->pending_pressed=a->pending_menu=0;
                (void)checkpoint(a);message(a,"Game suspended while window is unfocused");
            }
            if(e.type==SDL_EVENT_WINDOW_FOCUS_GAINED && a->playing) {
                a->focus_paused=0;message(a,"Playing / Esc: game menu / HOME: exit");
            }
            if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat){
                if(e.key.scancode==SDL_SCANCODE_F7){a->perf_overlay=!a->perf_overlay;continue;}
                if(a->binding_open){binding_key(a,e.key.scancode);continue;}
                if(e.key.scancode==SDL_SCANCODE_F6){binding_toggle(a);continue;}
            }
            if(e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT)a->virtual_held=0;
            if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT) {
                float ex,ey;
                if(SDL_RenderCoordinatesFromWindow(a->renderer,e.button.x,e.button.y,&ex,&ey)) {
                    mouse_pressed=1; pointer(a,ex,ey,e.button.clicks>=2u);
                }
            }
            if(e.type==SDL_EVENT_MOUSE_WHEEL && !a->playing && !a->binding_open) {
                if(e.wheel.y>0) console_move(&a->menu,-1,0);
                if(e.wheel.y<0) console_move(&a->menu,1,0);
            }
            if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode==SDL_SCANCODE_F5 && !a->playing) {
                if(checkpoint(a)) {unload(a);scan(a);}
            }
        }
        b=input_buttons(a);
        if(a->binding_open){
            uint32_t pad=gamepad_buttons(a->pad),edge=pad&~a->binding_pad;
            if(a->binding_wait<0){
                if(edge&PIXELICA_CONSOLE_UP)binding_key(a,SDL_SCANCODE_UP);
                if(edge&PIXELICA_CONSOLE_DOWN)binding_key(a,SDL_SCANCODE_DOWN);
                if(edge&PIXELICA_CONSOLE_A)binding_key(a,SDL_SCANCODE_RETURN);
                if(edge&PIXELICA_CONSOLE_B)binding_key(a,SDL_SCANCODE_ESCAPE);
            } else if(edge&PIXELICA_CONSOLE_B)a->binding_wait=-1;
            a->binding_pad=pad;
        }
        if(a->binding_open || a->input_blocked){
            if(!a->binding_open){const bool *keys=SDL_GetKeyboardState(NULL);bool any=false;
                for(int k=1;k<SDL_SCANCODE_COUNT;++k)if(keys[k]){any=true;break;}
                if(!any && gamepad_buttons(a->pad)==0u && (SDL_GetMouseState(NULL,NULL)&SDL_BUTTON_LMASK)==0u)a->input_blocked=0;
            }
            b=0;a->virtual_pressed=0;
        }
        pressed=(b&~a->previous)|a->virtual_pressed;a->virtual_pressed=0;a->previous=b;
        if(!a->playing) {
            uint32_t dirs=b&15u; Uint64 now=SDL_GetTicks();
            if(dirs!=a->repeat_buttons) {a->repeat_buttons=dirs;a->repeat_at=now+350u;}
            else if(dirs!=0u && now>=a->repeat_at) {pressed|=dirs;a->repeat_at=now+120u;}
        }
        if((pressed&HOME_BUTTON)!=0u){activate_home(a);pressed=0;}
        if(a->playing && (pressed&MENU_BUTTON)!=0u)a->home_focus=!a->home_focus;
        if(a->playing && a->home_focus && (pressed&PIXELICA_CONSOLE_A)!=0u) {
            activate_home(a);pressed=0;
        }
        if(!a->playing) {
            if((pressed&PIXELICA_CONSOLE_B)!=0u) home(a);
            if((pressed&MENU_BUTTON)!=0u) a->menu.footer_focus=!a->menu.footer_focus;
            if((pressed&PIXELICA_CONSOLE_LEFT)!=0u) console_move(&a->menu,-1,0);
            if((pressed&PIXELICA_CONSOLE_RIGHT)!=0u) console_move(&a->menu,1,0);
            if((pressed&PIXELICA_CONSOLE_UP)!=0u) console_move(&a->menu,0,-1);
            if((pressed&PIXELICA_CONSOLE_DOWN)!=0u) console_move(&a->menu,0,1);
            if((pressed&PIXELICA_CONSOLE_X)!=0u && checkpoint(a)) {unload(a);message(a,"Game closed");}
            if((pressed&PIXELICA_CONSOLE_A)!=0u) accept(a);
        }
        a->pending_pressed|=pressed&255u;
        a->pending_pointer|=(uint32_t)mouse_pressed;
        a->pending_menu|=(pressed&GAME_MENU_BUTTON)!=0u;
        input.held=(b&255u)|a->pending_pressed; input.pressed=a->pending_pressed;
        input.menu_pressed=a->pending_menu;
        input.menu_held=(b&GAME_MENU_BUTTON)!=0u;
        input.pointer_x=input.pointer_y=-1;
        input.lower_pointer_x=input.lower_pointer_y=-1;
        /* Device profile is buttons-only. Mouse controls HOME, never game input. */
        { Uint64 now=SDL_GetTicksNS(); double dt=(double)(now-last)/1e9; last=now;
          if(dt>.1) dt=.1;
          if(a->playing && !a->focus_paused && !a->game_fault && !a->binding_open) {
            a->accumulator+=dt;
            while(a->accumulator>=1.0/60.0 && a->playing && !a->focus_paused && !a->game_fault && !a->binding_open) {
                frame(a,1.0/60.0,&input); a->accumulator-=1.0/60.0;
                input.held=b&255u;input.pressed=0u; input.pointer_pressed=0u;input.lower_pointer_pressed=0u;input.menu_pressed=0u;
                a->pending_pressed=a->pending_pointer=a->pending_menu=0u;
            }
          } else { a->accumulator=0; a->pending_pressed=a->pending_pointer=a->pending_menu=0u; }
        }
        render(a);
        if(capture!=NULL && (frames==0u || rendered+1u==frames)) if(!screenshot(a,capture)) {a->failed=1;break;}
        SDL_RenderPresent(a->renderer); ++rendered;
        if(frames!=0u && rendered>=frames) break;
        if(!a->vsync) SDL_Delay(16);
    }
    result=a->failed?1:0;
    if(!checkpoint(a)) result=1;
done:
    if(result!=0) fprintf(stderr,"console: %s / %s\n",a->status,SDL_GetError());
    unload(a);
    if(a->failed)result=1;
    for(size_t i=0u;i<a->text_count;++i) SDL_DestroyTexture(a->text[i].texture);
    for(size_t i=0u;i<a->menu.count;++i)SDL_DestroyTexture(a->covers[i]);
    for(size_t i=0u;i<5u;++i)SDL_DestroyTexture(a->footer_icons[i]);
    SDL_CloseGamepad(a->pad); SDL_DestroyTexture(a->game_texture);SDL_DestroyTexture(a->lower_texture);
    SDL_DestroyRenderer(a->renderer); SDL_DestroyWindow(a->window);
    console_desktop_font_close(a->desktop_font);
    if(reports==NULL)SDL_free((void *)a->report_root);
    SDL_free(a->save_root); SDL_free(a); SDL_Quit(); return result;
}
