#include "model.h"
#include "pixelica/font.h"
#include "pixelica/storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
static char *trim(char *s)
{
    size_t n;
    while (*s == ' ' || *s == '\t') ++s;
    n = strlen(s);
    while (n != 0u && (s[n-1u] == ' ' || s[n-1u] == '\t' || s[n-1u] == '\r')) s[--n] = 0;
    return s;
}
static int relative_file(const char *s)
{
    const char *segment=s; size_t n=strlen(s);
    if(n==0u || n>=129u || s[0]=='/' || s[n-1u]=='/')return 0;
    for(size_t i=0;i<=n;++i) {
        if(s[i]=='/' || s[i]==0) {
            size_t len=(size_t)(s+i-segment);
            if(len==0u || (len==1u && segment[0]=='.') || (len==2u && segment[0]=='.' && segment[1]=='.'))return 0;
            segment=s+i+1;
        } else if(!((s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')||s[i]=='_'||s[i]=='-'||s[i]=='.'))return 0;
    }
    return 1;
}
int console_manifest(const char *data,size_t size,ConsoleGameInfo *out)
{return console_manifest_ex(data,size,out,NULL);}
int console_manifest_ex(const char *data, size_t size, ConsoleGameInfo *out,const char **error)
{
    char copy[4097], *line, *next;
    unsigned seen=0u;
    ConsoleGameInfo g;
    size_t off=0u;
    uint32_t cp;
    if(error!=NULL)*error="Malformed game.ini or invalid field";
    if (data==NULL || out==NULL || size==0u || size>4096u || memchr(data, 0, size)!=NULL) return 0;
    while (off<size) if (!pixelica_utf8_next(data,size,&off,&cp) || (cp<32u && cp!=9u && cp!=10u && cp!=13u)) return 0;
    memset(&g,0,sizeof g); g.color=0x7895B8u;
    memcpy(copy,data,size); copy[size]=0;
    for (line=copy; line!=NULL; line=next) {
        char *eq, *key, *value;
        unsigned bit;
        next=strchr(line,'\n'); if (next!=NULL) *next++=0;
        key=trim(line); if (*key==0 || *key=='#' || *key==';') continue;
        eq=strchr(key,'='); if (eq==NULL) return 0;
        *eq=0; key=trim(key); value=trim(eq+1);
        if (strcmp(key,"id")==0) {
            bit=1u; if (!pixelica_storage_game_id_valid(value)) return 0;
            memcpy(g.id,value,strlen(value)+1u);
        } else if (strcmp(key,"title")==0) {
            bit=2u; if (*value==0 || strlen(value)>=sizeof g.title) return 0;
            memcpy(g.title,value,strlen(value)+1u);
        } else if (strcmp(key,"library")==0) {
            size_t i, n=strlen(value);
            bit=4u;
            if (n==0u || n>=sizeof g.library || value[0]=='.') return 0;
            for (i=0;i<n;++i) if (!(isalnum((unsigned char)value[i]) || value[i]=='_' || value[i]=='-' || value[i]=='.')) return 0;
            memcpy(g.library,value,n+1u);
        } else if(strcmp(key,"icon")==0) {
            bit=16u;if(!relative_file(value))return 0;
            memcpy(g.icon,value,strlen(value)+1u);
        } else if(strcmp(key,"platform")==0) {
            bit=32u;if(strlen(value)==0u || strlen(value)>=sizeof g.platform)return 0;
            memcpy(g.platform,value,strlen(value)+1u);
        } else if(strcmp(key,"format")==0) {
            bit=64u;if(strcmp(value,"1")!=0){if(error)*error="Unsupported package format (requires 1)";return 0;}
        } else if(strcmp(key,"profile")==0) {
            bit=128u;if(strcmp(value,"pixellica-dual-v1")!=0){if(error)*error="Unsupported device profile";return 0;}
        } else if(strcmp(key,"top")==0) {
            bit=256u;if(strcmp(value,"320x240")!=0){if(error)*error="Top display must be 320x240";return 0;}
        } else if(strcmp(key,"bottom")==0) {
            bit=512u;if(strcmp(value,"320x80")!=0){if(error)*error="Bottom display must be 320x80";return 0;}
        } else if(strcmp(key,"input")==0) {
            bit=1024u;if(strcmp(value,"buttons")!=0){if(error)*error="This profile supports buttons only";return 0;}
        } else if(strcmp(key,"fps")==0) {
            bit=2048u;if(strcmp(value,"60")!=0){if(error)*error="Update rate must be 60 Hz";return 0;}
        } else if(strcmp(key,"abi")==0) {
            bit=4096u;if(strcmp(value,"1")!=0){if(error)*error="Unsupported native game ABI";return 0;}
        } else if (strcmp(key,"color")==0) {
            char *end; unsigned long color; size_t j;
            bit=8u; if (strlen(value)!=6u) return 0;
            for(j=0;j<6u;++j) if(!isxdigit((unsigned char)value[j])) return 0;
            color=strtoul(value,&end,16); if (*end!=0 || color>0xffffffu) return 0;
            g.color=(unsigned)color;
        } else return 0;
        if ((seen&bit)!=0u) return 0;
        seen|=bit;
    }
    if ((seen&8183u)!=8183u){if(error)*error="Missing required package/profile fields";return 0;}
    *out=g;if(error)*error=NULL;return 1;
}
size_t console_page_count(size_t games) { return games/6u+1u; }
size_t console_page_items(size_t games, size_t page)
{
    size_t start=page*6u;
    if (page>=console_page_count(games)) return 0u;
    return games+1u-start<6u ? games+1u-start : 6u;
}
void console_move(ConsoleMenu *m,int dx,int dy)
{
    if (m->footer_focus) {
        if (dy<0) m->footer_focus=0;
        if (dx<0 && m->footer>0) --m->footer;
        if (dx>0 && m->footer<4) ++m->footer;
    } else if (m->all && m->count!=0u) {
        if (dx<0 && m->grid>0u) --m->grid;
        if (dx>0 && m->grid+1u<m->count) ++m->grid;
        if (dy<0 && m->grid>=4u) m->grid-=4u;
        if (dy>0) {
            if (m->grid+4u<m->count) m->grid+=4u;
            else m->footer_focus=1;
        }
    } else {
        if (dx<0 && m->selected>0u) --m->selected;
        if (dx>0 && m->selected<m->count) ++m->selected;
        if (dy>0) m->footer_focus=1;
    }
}
int console_activate(ConsoleMenu *m)
{
    if (m->all && m->count!=0u) return (int)m->grid;
    if (m->selected==m->count) { m->all=1; m->grid=0u; return -1; }
    return (int)m->selected;
}
