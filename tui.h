#ifndef TTYPE_TUI_H
#define TTYPE_TUI_H

#include "config.h"
#include "engine.h"
#include "stats.h"
#include "themes.h"
#include <stdbool.h>

typedef enum {
    SCREEN_TYPING = 0,
    SCREEN_RESULT,
    SCREEN_HISTORY,
    SCREEN_PALETTE
} Screen;

typedef struct {
    int id;
    const char *label;
} PaletteItem;

typedef struct {
    int rows;
    int cols;
    Screen screen;
    bool new_pb;
    double prev_pb;
    double pace_wpm;       /* resolved target WPM for pace caret (0 = off) */
    uint16_t ghost_pos[MAX_GHOST_SAMPLES];
    int ghost_count;
    char last_weak_bigrams[3][3];
    int last_weak_count;
    bool force_clear;
    char mode_key[24];
    char notice[96];

    /* Command palette state */
    char pal_query[64];
    int pal_selected;
    const PaletteItem *pal_items;
    int pal_count;
} UiMeta;

void tui_enter(void);
void tui_leave(void);
void tui_get_size(int *rows, int *cols);
void tui_render(const UiMeta *meta, const Config *cfg, const TypingEngine *eng,
                const WeakProfile *wp, const Theme *theme);

#endif
