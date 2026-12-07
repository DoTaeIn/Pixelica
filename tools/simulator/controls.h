#ifndef CONSOLE_CONTROLS_H
#define CONSOLE_CONTROLS_H
#include <SDL3/SDL.h>
#define CONSOLE_CONTROL_COUNT 11
#define CONSOLE_CONTROL_ALIASES 3
#define CONSOLE_CONTROL_HOME (1u<<8)
#define CONSOLE_CONTROL_UI (1u<<9)
#define CONSOLE_CONTROL_MENU (1u<<10)
typedef struct ConsoleControls { SDL_Scancode keys[CONSOLE_CONTROL_COUNT][CONSOLE_CONTROL_ALIASES]; } ConsoleControls;
const char *console_control_name(int action);
void console_controls_default(ConsoleControls *controls);
Uint32 console_controls_poll(const ConsoleControls *controls,const bool *keys);
/* Reject reserved/conflicting keys. On failure controls stay unchanged. */
bool console_controls_assign(ConsoleControls *controls,int action,SDL_Scancode key);
bool console_controls_parse(const char *text,size_t size,ConsoleControls *controls);
bool console_controls_load(const char *path,ConsoleControls *controls);
bool console_controls_save(const char *path,const ConsoleControls *controls);
/* Logical coordinates shared by drawing and mouse hit testing. */
void console_control_position(int action,int *x,int *y);
int console_control_hit(float x,float y);
#endif
