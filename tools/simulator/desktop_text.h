#ifndef DESKTOP_TEXT_H
#define DESKTOP_TEXT_H
#include <SDL3/SDL.h>
typedef struct ConsoleDesktopFont ConsoleDesktopFont;
/* Only the bundled, pinned font is loaded (not arbitrary game-provided TTFs). */
ConsoleDesktopFont *console_desktop_font_open(const char *path);
void console_desktop_font_close(ConsoleDesktopFont *font);
SDL_Surface *console_desktop_text(ConsoleDesktopFont *font,const char *utf8,int pixel_height);
#endif
