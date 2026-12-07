#include "controls.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(int argc,char **argv)
{
    ConsoleControls c,before;bool keys[SDL_SCANCODE_COUNT]={false};
    console_controls_default(&c);keys[SDL_SCANCODE_Z]=true;
    CHECK(console_controls_poll(&c,keys)==16u);
    CHECK(console_controls_assign(&c,4,SDL_SCANCODE_J));
    CHECK(console_controls_poll(&c,keys)==0u);keys[SDL_SCANCODE_J]=true;
    CHECK(console_controls_poll(&c,keys)==16u);
    before=c;CHECK(!console_controls_assign(&c,5,SDL_SCANCODE_J));CHECK(memcmp(&c,&before,sizeof c)==0);
    CHECK(!console_controls_assign(&c,4,SDL_SCANCODE_F6));
    CHECK(!console_controls_parse("0=4,0,0\n",8u,&c));CHECK(memcmp(&c,&before,sizeof c)==0);
    for(int i=0;i<8;++i){int x,y;console_control_position(i,&x,&y);CHECK(console_control_hit((float)x,(float)y)==i);}
    CHECK(console_control_hit(400,940)==-1);
    CHECK(argc==2);
    CHECK(console_controls_save(argv[1],&c));
    ConsoleControls loaded;console_controls_default(&loaded);
    CHECK(console_controls_load(argv[1],&loaded));CHECK(memcmp(&loaded,&c,sizeof c)==0);
    console_controls_default(&c);CHECK(console_controls_save(argv[1],&c));
    CHECK(console_controls_load(argv[1],&loaded));CHECK(memcmp(&loaded,&c,sizeof c)==0);
    CHECK(SDL_SaveFile(argv[1],"broken",6u));before=c;
    CHECK(!console_controls_load(argv[1],&c));CHECK(memcmp(&c,&before,sizeof c)==0);
    SDL_RemovePath(argv[1]);
    puts("controls: defaults, remap, conflict rejection, malformed config and mouse hit tests passed");return 0;
}
