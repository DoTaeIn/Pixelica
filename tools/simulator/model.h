#ifndef CONSOLE_MODEL_H
#define CONSOLE_MODEL_H
#include <stddef.h>
#define CONSOLE_MAX_GAMES 256u
#define CONSOLE_PAGE_SIZE 6u
typedef struct ConsoleGameInfo {
    char id[65], title[129], library[129], icon[129], platform[65], directory[1024];
    unsigned color;
} ConsoleGameInfo;
typedef struct ConsoleMenu {
    size_t count, selected, grid;
    int all, footer_focus, footer;
} ConsoleMenu;
/* Strict bounded INI; unknown/duplicate keys, unsafe IDs/library paths and bad UTF-8 rejected. */
int console_manifest(const char *data, size_t size, ConsoleGameInfo *out);
int console_manifest_ex(const char *data,size_t size,ConsoleGameInfo *out,const char **error);
size_t console_page_count(size_t games);
size_t console_page_items(size_t games, size_t page);
void console_move(ConsoleMenu *menu, int dx, int dy);
/* -1 = all-games button, otherwise game index. */
int console_activate(ConsoleMenu *menu);
#endif
