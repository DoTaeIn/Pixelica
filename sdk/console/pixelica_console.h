/* Pixelica Virtual Console native game ABI, version 1. C11, no SDL dependency.
 * Native modules must match host architecture and ABI. Not a sandbox.
 * Games may also keep their own .app/.exe frontends. This is an optional host adapter. */
#ifndef PIXELICA_CONSOLE_H
#define PIXELICA_CONSOLE_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PIXELICA_CONSOLE_ABI 1u
#define PIXELICA_CONSOLE_FRAME_OK 0
#define PIXELICA_CONSOLE_FRAME_ERROR 1
#define PIXELICA_CONSOLE_FRAME_HOME 2 /* Deprecated: does not exit the game; HOME is host-owned. */
#define PIXELICA_CONSOLE_WIDTH 320u
#define PIXELICA_CONSOLE_HEIGHT 240u
#define PIXELICA_CONSOLE_LOWER_WIDTH 320u
#define PIXELICA_CONSOLE_LOWER_HEIGHT 80u
#define PIXELICA_CONSOLE_UP (1u << 0)
#define PIXELICA_CONSOLE_DOWN (1u << 1)
#define PIXELICA_CONSOLE_LEFT (1u << 2)
#define PIXELICA_CONSOLE_RIGHT (1u << 3)
#define PIXELICA_CONSOLE_A (1u << 4)
#define PIXELICA_CONSOLE_B (1u << 5)
#define PIXELICA_CONSOLE_X (1u << 6)
#define PIXELICA_CONSOLE_Y (1u << 7)
typedef struct PIXELICA_ConsoleInput {
    uint32_t held, pressed;
    int32_t pointer_x, pointer_y; /* reserved: always -1 in buttons-only profile */
    uint32_t pointer_down, pointer_pressed;
    int32_t lower_pointer_x, lower_pointer_y; /* reserved: always -1 in buttons-only profile */
    uint32_t lower_pointer_down, lower_pointer_pressed;
    uint32_t menu_pressed, menu_held; /* Esc/Start, game-owned menu action; never console HOME */
} PIXELICA_ConsoleInput;
typedef struct PIXELICA_ConsoleHost {
    uint32_t abi, size, width, height;
    const char *game_id; /* borrowed until destroy */
    const char *save_root; /* existing UTF-8 directory; isolate saves by game_id */
    uint32_t lower_width, lower_height; /* optional extension; check host.size */
    uint32_t input_size; /* check host.size before reading; enables menu_* input extension */
} PIXELICA_ConsoleHost;
typedef struct PIXELICA_ConsoleGame {
    uint32_t abi, size;
    void *(*create)(const PIXELICA_ConsoleHost *host);
    /* dt fixed 1/60; RGB565 buffer width*height, tightly packed, host-owned.
     * Return FRAME_OK on success. FRAME_HOME is deprecated and cannot close the game.
     * Only the console HOME action closes it. Other values freeze on error. */
    int (*frame)(void *state, double dt, const PIXELICA_ConsoleInput *input, uint16_t *pixels);
    /* Return 0 on success. Save errors are shown; failed checkpoint blocks switching/quit. */
    int (*checkpoint)(void *state);
    void (*destroy)(void *state);
    /* Size-gated extension, required by pixellica-dual-v1. Render only (no second state update).
     * RGB565 lower_width*lower_height. No HOME tiles are overlaid while playing.
     * Packages missing this member cannot run in the dual-screen profile. */
    int (*lower_frame)(void *state, const PIXELICA_ConsoleInput *input, uint16_t *pixels);
} PIXELICA_ConsoleGame;
typedef const PIXELICA_ConsoleGame *(*PIXELICA_ConsoleEntry)(void);
#if defined(_WIN32)
#define PIXELICA_CONSOLE_EXPORT __declspec(dllexport)
#else
#define PIXELICA_CONSOLE_EXPORT __attribute__((visibility("default")))
#endif
/* Export precisely this symbol, with C linkage. Table lives until module unload. */
PIXELICA_CONSOLE_EXPORT const PIXELICA_ConsoleGame *pixelica_console_game_v1(void);
#ifdef __cplusplus
}
#endif
#endif
