#include "controls.h"
#include <stdlib.h>
#include <string.h>
static const char *names[CONSOLE_CONTROL_COUNT]={"Up","Down","Left","Right","A","B","X","Y","HOME","UI navigation","Game menu"};
const char *console_control_name(int action) {return action>=0&&action<CONSOLE_CONTROL_COUNT?names[action]:"?";}
void console_controls_default(ConsoleControls *c)
{
    const SDL_Scancode defaults[CONSOLE_CONTROL_COUNT][3]={
        {SDL_SCANCODE_UP,SDL_SCANCODE_W,0},{SDL_SCANCODE_DOWN,SDL_SCANCODE_S,0},
        {SDL_SCANCODE_LEFT,SDL_SCANCODE_A,0},{SDL_SCANCODE_RIGHT,SDL_SCANCODE_D,0},
        {SDL_SCANCODE_Z,SDL_SCANCODE_RETURN,SDL_SCANCODE_SPACE},{SDL_SCANCODE_X,0,0},
        {SDL_SCANCODE_C,0,0},{SDL_SCANCODE_V,0,0},{SDL_SCANCODE_HOME,0,0},
        {SDL_SCANCODE_TAB,0,0},{SDL_SCANCODE_ESCAPE,0,0}};
    memcpy(c->keys,defaults,sizeof defaults);
}
Uint32 console_controls_poll(const ConsoleControls *c,const bool *keys)
{
    Uint32 bits=0u;
    for(int a=0;a<CONSOLE_CONTROL_COUNT;++a)for(int k=0;k<3;++k)
        if(c->keys[a][k]>SDL_SCANCODE_UNKNOWN && c->keys[a][k]<SDL_SCANCODE_COUNT && keys[c->keys[a][k]])bits|=1u<<(unsigned)a;
    return bits;
}
bool console_controls_assign(ConsoleControls *c,int action,SDL_Scancode key)
{
    if(action<0||action>=CONSOLE_CONTROL_COUNT||key<=0||key>=SDL_SCANCODE_COUNT||key==SDL_SCANCODE_F5||key==SDL_SCANCODE_F6 || key==SDL_SCANCODE_F7)return false;
    for(int a=0;a<CONSOLE_CONTROL_COUNT;++a)for(int k=0;k<3;++k)
        if(a!=action && c->keys[a][k]==key)return false;
    memset(c->keys[action],0,sizeof c->keys[action]);c->keys[action][0]=key;return true;
}
bool console_controls_parse(const char *text,size_t size,ConsoleControls *out)
{
    ConsoleControls c={0};char buf[4097],*line,*next;unsigned seen=0;
    if(text==NULL||size==0||size>4096||memchr(text,0,size)!=NULL)return false;
    memcpy(buf,text,size);buf[size]=0;
    for(line=buf;line!=NULL;line=next){
        unsigned action;int a,b,d,used=0;char *tail;
        next=strchr(line,'\n');if(next)*next++=0;
        if(*line==0||*line=='#')continue;
        if(SDL_sscanf(line,"%u=%d,%d,%d%n",&action,&a,&b,&d,&used)!=4||action>=CONSOLE_CONTROL_COUNT)return false;
        tail=line+used;while(*tail==' '||*tail=='\r'||*tail=='\t')++tail;
        if(*tail!=0||a<=0||a>=SDL_SCANCODE_COUNT||b<0||b>=SDL_SCANCODE_COUNT||d<0||d>=SDL_SCANCODE_COUNT||(seen&(1u<<action)))return false;
        c.keys[action][0]=(SDL_Scancode)a;c.keys[action][1]=(SDL_Scancode)b;c.keys[action][2]=(SDL_Scancode)d;seen|=1u<<action;
    }
    if(seen!=((1u<<CONSOLE_CONTROL_COUNT)-1u))return false;
    for(int a=0;a<CONSOLE_CONTROL_COUNT;++a)for(int k=0;k<3;++k){
        SDL_Scancode key=c.keys[a][k];if(key==0)continue;
        if(key==SDL_SCANCODE_F5||key==SDL_SCANCODE_F6 || key==SDL_SCANCODE_F7)return false;
        for(int b=0;b<=a;++b)for(int j=0;j<3;++j)
            if((b<a||j<k)&&c.keys[b][j]==key)return false;
    }
    *out=c;return true;
}
bool console_controls_load(const char *path,ConsoleControls *out)
{
    SDL_PathInfo info;size_t n;char *data;bool ok;
    if(!SDL_GetPathInfo(path,&info)||info.type!=SDL_PATHTYPE_FILE||info.size>4096u)return false;
    data=SDL_LoadFile(path,&n);if(data==NULL)return false;
    ok=console_controls_parse(data,n,out);SDL_free(data);return ok;
}
bool console_controls_save(const char *path,const ConsoleControls *c)
{
    char data[4096],temp[1400];size_t used=0;
    for(int a=0;a<CONSOLE_CONTROL_COUNT;++a){
        int n=SDL_snprintf(data+used,sizeof data-used,"%d=%d,%d,%d\n",a,(int)c->keys[a][0],(int)c->keys[a][1],(int)c->keys[a][2]);
        if(n<0||(size_t)n>=sizeof data-used)return false;used+=(size_t)n;
    }
    {ConsoleControls check;if(!console_controls_parse(data,used,&check))return false;}
    if(SDL_snprintf(temp,sizeof temp,"%s.tmp",path)>=(int)sizeof temp)return false;
    if(!SDL_SaveFile(temp,data,used)){SDL_RemovePath(temp);return false;}
    if(!SDL_RenamePath(temp,path)){SDL_RemovePath(temp);return false;}
    return true;
}
void console_control_position(int a,int *x,int *y)
{
    static const int positions[8][2]={{116,913},{116,993},{76,953},{156,953},{718,953},{662,993},{662,913},{606,953}};
    if(a>=0&&a<8){*x=positions[a][0];*y=positions[a][1];}else *x=*y=-100;
}
int console_control_hit(float x,float y)
{
    for(int a=0;a<8;++a){int cx,cy;console_control_position(a,&cx,&cy);float dx=x-(float)cx,dy=y-(float)cy;
        if(dx*dx+dy*dy<=19.f*19.f)return a;}
    return -1;
}
