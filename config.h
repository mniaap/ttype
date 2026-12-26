#ifndef TTYPE_CONFIG_H
#define TTYPE_CONFIG_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    MODE_TIME = 0,
    MODE_WORDS,
    MODE_QUOTE,
    MODE_CODE,
    MODE_WEAK,
    MODE_CUSTOM
} TestMode;

typedef enum {
    CURSOR_BLOCK = 0,
    CURSOR_UNDERLINE,
    CURSOR_BAR
} CursorStyle;

typedef enum {
    TYPED_KEEP = 0,
    TYPED_FADE,
    TYPED_HIDE,
    TYPED_DOTS
} TypedEffect;

typedef enum {
    PACE_OFF = 0,
    PACE_PB,
    PACE_AVG,
    PACE_LAST,
    PACE_CUSTOM
} PaceMode;

typedef enum {
    TAPE_OFF = 0,
    TAPE_LETTER,
    TAPE_WORD
} TapeMode;

typedef struct {
    char theme[32];
    TestMode mode;
    int time_idx;         /* 0=15, 1=30, 2=60, 3=120 */
    int words_idx;        /* 0=10, 1=25, 2=50, 3=100 */
    int lang_idx;         /* 0=c, 1=py, 2=js, 3=rs, 4=sh */
    CursorStyle cursor;
    TypedEffect typed_effect;
    PaceMode pace_mode;
    int pace_custom_wpm;
    TapeMode tape_mode;
    int max_width;        /* focus column width in chars (default 58) */
    bool strict_mode;     /* false=free-flow, true=stop-on-error */
    bool punctuation;
    bool numbers;
    bool zen_mode;
    char custom_file[512];
} Config;

void config_defaults(Config *cfg);
void config_load(Config *cfg);
void config_save(const Config *cfg);
void get_data_dir(char *out, size_t n);
void mkdir_p(const char *path);

#endif
