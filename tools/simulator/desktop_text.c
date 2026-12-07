#include "desktop_text.h"
#include "pixelica/font.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>
#include <math.h>
struct ConsoleDesktopFont { unsigned char *data; stbtt_fontinfo info; };
ConsoleDesktopFont *console_desktop_font_open(const char *path)
{
    ConsoleDesktopFont *f=SDL_calloc(1,sizeof *f);
    size_t size=0u;
    if(f==NULL) return NULL;
    f->data=SDL_LoadFile(path,&size);
    if(f->data==NULL || size<1024u || !stbtt_InitFont(&f->info,f->data,0)) {
        console_desktop_font_close(f);return NULL;
    }
    return f;
}
void console_desktop_font_close(ConsoleDesktopFont *f)
{if(f!=NULL){SDL_free(f->data);SDL_free(f);}}
SDL_Surface *console_desktop_text(ConsoleDesktopFont *f,const char *text,int height)
{
    size_t off=0u,len=SDL_strlen(text); uint32_t cp; float scale,pen=4;
    int ascent,descent,gap,w,h,baseline; SDL_Surface *surface;
    if(f==NULL || len>255u || height<8 || height>160) return NULL;
    scale=stbtt_ScaleForPixelHeight(&f->info,(float)height);
    stbtt_GetFontVMetrics(&f->info,&ascent,&descent,&gap);
    baseline=(int)ceilf((float)ascent*scale)+4;
    h=(int)ceilf((float)(ascent-descent)*scale)+8;
    while(pixelica_utf8_next(text,len,&off,&cp)) {
        int advance,bearing; stbtt_GetCodepointHMetrics(&f->info,(int)cp,&advance,&bearing);
        pen+=(float)advance*scale;
    }
    w=(int)ceilf(pen)+8;
    surface=SDL_CreateSurface(w,h,SDL_PIXELFORMAT_ARGB8888);if(surface==NULL)return NULL;
    SDL_ClearSurface(surface,0,0,0,0);
    off=0u; pen=4;
    while(pixelica_utf8_next(text,len,&off,&cp)) {
        int bw,bh,xoff,yoff,advance,bearing;
        unsigned char *bitmap=stbtt_GetCodepointBitmap(&f->info,scale,scale,(int)cp,&bw,&bh,&xoff,&yoff);
        if(bitmap!=NULL) for(int y=0;y<bh;++y) for(int x=0;x<bw;++x) {
            int dx=(int)floorf(pen)+xoff+x,dy=baseline+yoff+y;
            if(dx>=0 && dx<w && dy>=0 && dy<h) {
                Uint32 *row=(Uint32 *)((Uint8 *)surface->pixels+(size_t)dy*(size_t)surface->pitch);
                row[dx]=((Uint32)bitmap[y*bw+x]<<24)|0xffffffu;
            }
        }
        stbtt_FreeBitmap(bitmap,NULL);
        stbtt_GetCodepointHMetrics(&f->info,(int)cp,&advance,&bearing);
        pen+=(float)advance*scale;
    }
    return surface;
}
