#include "model.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void)
{
    ConsoleMenu m={0}; ConsoleGameInfo g,old;
    const char *valid="id=moon\ntitle=Moonlight \xED\x95\x9C\nlibrary=game.so\ncolor=7595BD\nicon=art/icon.bmp\nformat=1\nprofile=pixellica-dual-v1\nabi=1\nplatform=macos-arm64\ntop=320x240\nbottom=320x80\nfps=60\ninput=buttons\n";
    CHECK(console_page_count(0u)==1u && console_page_items(0u,0u)==1u);
    CHECK(console_page_count(5u)==1u && console_page_items(5u,0u)==6u);
    CHECK(console_page_count(6u)==2u && console_page_items(6u,1u)==1u);
    CHECK(console_page_count(7u)==2u && console_page_items(7u,1u)==2u);
    CHECK(console_page_count(12u)==3u && console_page_items(12u,2u)==1u);
    for(size_t n=0;n<=256u;++n) {
        size_t total=0u; for(size_t p=0;p<console_page_count(n);++p) total+=console_page_items(n,p);
        CHECK(total==n+1u);
    }
    m.count=7u;
    for(int i=0;i<6;++i) console_move(&m,1,0);
    CHECK(m.selected==6u && m.selected/6u==1u);
    CHECK(console_activate(&m)==6);
    console_move(&m,1,0); CHECK(m.selected==7u);
    CHECK(console_activate(&m)==-1 && m.all && m.grid==0u);
    console_move(&m,0,1);CHECK(m.grid==4u);
    console_move(&m,1,0);CHECK(console_activate(&m)==5);
    console_move(&m,0,1);CHECK(m.footer_focus);
    console_move(&m,1,0);CHECK(m.footer==1);
    console_move(&m,0,-1);CHECK(!m.footer_focus);
    m.all=0;m.selected=6u;console_move(&m,-1,0);CHECK(m.selected==5u && m.selected/6u==0u);
    CHECK(console_manifest(valid,strlen(valid),&g)); old=g;
    CHECK(strcmp(g.icon,"art/icon.bmp")==0);
    {char altered[4096];const char *reason=NULL;
     strcpy(altered,valid);char *at=strstr(altered,"320x240");memcpy(at,"640x480",7);
     CHECK(!console_manifest_ex(altered,strlen(altered),&g,&reason));
     CHECK(strcmp(reason,"Top display must be 320x240")==0);
     CHECK(memcmp(&g,&old,sizeof g)==0);
     strcpy(altered,valid);at=strstr(altered,"buttons");memcpy(at,"pointer",7);
     CHECK(!console_manifest_ex(altered,strlen(altered),&g,&reason));
     CHECK(strcmp(reason,"This profile supports buttons only")==0);
     strcpy(altered,valid);at=strstr(altered,"art/icon.bmp");memcpy(at,"../icon.bmp ",12);
     CHECK(!console_manifest(altered,strlen(altered),&g));}
    {const char *invalid[]={"id=../x\ntitle=X\nlibrary=g.so", "id=x\ntitle=X\nlibrary=../g.so", "id=x\ntitle=X\nlibrary=g.so\nid=y", "id=x\ntitle=\xC0\x80\nlibrary=g.so", "id=x\nlibrary=g.so", "id=x\ntitle=X\nlibrary=g.so\nwat=1", "id=x\ntitle=X\nlibrary=g.so\ncolor=xyz123"};
     for(size_t i=0;i<sizeof invalid/sizeof invalid[0];++i) {
        CHECK(!console_manifest(invalid[i],strlen(invalid[i]),&g)); CHECK(memcmp(&g,&old,sizeof g)==0);
     }}
    CHECK(!console_manifest("a\0b",3u,&g));
    puts("console: manifest and 0..256 games pagination passed"); return 0;
}
