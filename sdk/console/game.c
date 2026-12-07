/* Optional host adapter around the normal Pixelica 2D/storage APIs. */
#include "pixelica_console.h"
#include "pixelica/renderer2d.h"
#include "pixelica/storage.h"
#include "pixelica/ui.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct Game {
    PIXELICA_StorageFs fs; PIXELICA_Storage storage;
    unsigned char scratch[64]; unsigned x, slot; bool paused, menu_available;
    PIXELICA2D_Context renderer;
} Game;
static void *create(const PIXELICA_ConsoleHost *host)
{
    Game *g; PIXELICA_StorageOps ops; unsigned char data[4]; size_t bytes; uint32_t schema;
    if(host==NULL || host->abi!=1u || host->width!=320u || host->height!=240u) return NULL;
    g=calloc(1,sizeof *g); if(g==NULL) return NULL;
    g->x=160u;
    g->menu_available=host->size>=offsetof(PIXELICA_ConsoleHost,input_size)+sizeof host->input_size &&
        host->input_size>=sizeof(PIXELICA_ConsoleInput);
    if(pixelica_storage_fs_init(&g->fs,host->save_root,&ops)!=PIXELICA_OK ||
        pixelica_storage_init(&g->storage,host->game_id,&ops,g->scratch,sizeof g->scratch)!=PIXELICA_OK) {free(g);return NULL;}
    if(pixelica_storage_load(&g->storage,0u,&schema,data,sizeof data,&bytes)==PIXELICA_OK && schema==1u && bytes==4u) {
        unsigned x=(unsigned)data[0]|((unsigned)data[1]<<8)|((unsigned)data[2]<<16)|((unsigned)data[3]<<24);
        if(x>=12u && x<=304u) g->x=x;
    }
    return g;
}
static void rectangle(Game *g,float x,float y,float w,float h,uint16_t color)
{
    PIXELICA_Texture tex={&color,1,1}; PIXELICA2D_Sprite s;
    if(pixelica2d_sprite_init(&s,&tex)!=PIXELICA_OK) return;
    s.position.x=x;s.position.y=y;s.scale.x=w;s.scale.y=h;
    (void)pixelica2d_draw_sprite(&g->renderer,&s);
}
static int game_frame(void *state,double dt,const PIXELICA_ConsoleInput *input,uint16_t *pixels)
{
    Game *g=state; PIXELICA2D_Surface surface={pixels,320,240,320,NULL,0};
    PIXELICA_Font font=pixelica_ui_font_default();
    const char *name="Moonlight Valley";
    (void)dt;
    if(g->menu_available && input->menu_pressed)g->paused=!g->paused;
    if(g->paused) {
        if(pixelica2d_init(&g->renderer,&surface)!=PIXELICA_OK || pixelica2d_clear(&g->renderer,0x192Bu)!=PIXELICA_OK)return 1;
        (void)pixelica2d_draw_text_utf8(&g->renderer,&font,"MOONLIGHT VALLEY - PAUSED",strlen("MOONLIGHT VALLEY - PAUSED"),80,80,0xFFFFu,255);
        (void)pixelica2d_draw_text_utf8(&g->renderer,&font,"ESC / START: CONTINUE",strlen("ESC / START: CONTINUE"),90,105,0xBDF7u,255);
        (void)pixelica2d_draw_text_utf8(&g->renderer,&font,"CONSOLE HOME: SAVE AND EXIT",strlen("CONSOLE HOME: SAVE AND EXIT"),80,130,0xBDF7u,255);
        return 0;
    }
    if(input->pointer_x!=-1 || input->pointer_y!=-1 || input->lower_pointer_x!=-1 || input->lower_pointer_y!=-1 ||
        input->pointer_down!=0u || input->lower_pointer_down!=0u || (input->held&~255u)!=0u)return 1;
    if((input->held&PIXELICA_CONSOLE_LEFT) && g->x>12u) g->x=g->x<14u?12u:g->x-2u;
    if((input->held&PIXELICA_CONSOLE_RIGHT) && g->x<304u) g->x=g->x>302u?304u:g->x+2u;
    if((input->pressed&PIXELICA_CONSOLE_A)!=0u)g->slot=(g->slot+1u)%4u;
    if(pixelica2d_init(&g->renderer,&surface)!=PIXELICA_OK || pixelica2d_clear(&g->renderer,0x192Bu)!=PIXELICA_OK) return 1;
    for(int i=0;i<45;++i) rectangle(g,(float)((i*73+19)%320),(float)((i*29+7)%125),1,1,0xA5F7u);
    for(int y=0;y<18;++y) {float half=sqrtf(81.0f-((float)y-9)*((float)y-9));rectangle(g,257-half,(float)y+25,half*2,1,0xFF9Cu);}
    rectangle(g,0,170,320,70,0x22ABu);
    for(int i=0;i<8;++i) rectangle(g,(float)(i*45-10),160-(float)(i%3)*14,60,18+(float)(i%3)*14,0x2208u);
    rectangle(g,(float)g->x-7,154,14,13,0xDDB5u);
    rectangle(g,(float)g->x-5,143,10,12,0xF6D7u);
    rectangle(g,(float)g->x-4,149,2,2,0x192Bu);
    (void)pixelica2d_draw_text_utf8(&g->renderer,&font,name,strlen(name),16,10,0xE73Cu,255);
    (void)pixelica2d_draw_text_utf8(&g->renderer,&font,"Move: arrows   A: bag slot",strlen("Move: arrows   A: bag slot"),16,210,0xBDF7u,255);
    return 0;
}
static int lower_frame(void *state,const PIXELICA_ConsoleInput *input,uint16_t *pixels)
{
    Game *g=state; PIXELICA2D_Surface surface={pixels,320,80,320,NULL,0};
    PIXELICA_Font font=pixelica_ui_font_default();
    (void)input;
    if(pixelica2d_init(&g->renderer,&surface)!=PIXELICA_OK || pixelica2d_clear(&g->renderer,0x1108u)!=PIXELICA_OK)return 1;
    rectangle(g,8,8,100,64,0x21ACu);
    rectangle(g,14,38,88,22,0x322Au);
    rectangle(g,14+(float)g->x/4,33,4,8,0xFFE0u);
    (void)pixelica2d_draw_text_utf8(&g->renderer,&font,"VALLEY MAP",10,16,16,0xFFFFu,255);
    (void)pixelica2d_draw_text_utf8(&g->renderer,&font,"BAG",3,126,12,0xBDF7u,255);
    for(int i=0;i<4;++i) {
        rectangle(g,124+(float)i*43,25,40,40,(uint16_t)((unsigned)i==g->slot?0xFFFFu:0x1108u));
        rectangle(g,126+(float)i*43,27,36,36,0x322Bu);
        rectangle(g,138+(float)i*43,38,12,12,(uint16_t)(i==0?0xF6D7u:i==1?0x8EABu:i==2?0xFCB0u:0xA55Fu));
    }
    return 0;
}
static int checkpoint(void *state)
{
    Game *g=state; unsigned char data[4];
    for(unsigned i=0;i<4u;++i) data[i]=(unsigned char)(g->x>>(i*8u));
    return pixelica_storage_save(&g->storage,0u,1u,data,sizeof data)==PIXELICA_OK?0:1;
}
static void destroy(void *state) {Game *g=state;(void)pixelica_storage_shutdown(&g->storage);free(g);}
PIXELICA_CONSOLE_EXPORT const PIXELICA_ConsoleGame *pixelica_console_game_v1(void)
{
    static const PIXELICA_ConsoleGame api={1u,sizeof api,create,game_frame,checkpoint,destroy,lower_frame};return &api;
}
