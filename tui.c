#define _POSIX_C_SOURCE 200809L

#include "tui.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static struct termios g_orig_termios;
static bool g_raw_active = false;
static bool g_zoomed = false;

static void try_zoom_enter(void) {
    const char *env_sz = getenv("TTYPE_FONT_SIZE");
    int size = (env_sz && env_sz[0]) ? atoi(env_sz) : 28;
    if (size <= 0) return;

    /* Same-terminal live font zoom for Kitty (restored automatically on exit) */
    if (getenv("KITTY_WINDOW_ID") != NULL) {
        char cmd[128];
        snprintf(cmd, sizeof(cmd), "kitty @ set-font-size %d >/dev/null 2>&1", size);
        if (system(cmd) == 0) {
            g_zoomed = true;
            struct timespec ts = { 0, 80000000L };
            nanosleep(&ts, NULL);
        }
    }
}

static void try_zoom_leave(void) {
    if (!g_zoomed) return;
    g_zoomed = false;
    if (getenv("KITTY_WINDOW_ID") != NULL) {
        (void)system("kitty @ set-font-size 0 >/dev/null 2>&1");
    }
}

static const int TIME_OPTS[4] = { 15, 30, 60, 120 };
static const int WORD_OPTS[4] = { 10, 25, 50, 100 };
static const char *const LANG_OPTS[5] = { "c", "py", "js", "rs", "sh" };
static const char *const TYPED_NAMES[4] = { "keep", "fade", "hide", "dots" };
static const char *const TAPE_NAMES[3] = { "off", "letter", "word" };
static const char *const PACE_NAMES[5] = { "off", "pb", "avg", "last", "custom" };
static const char *const SPARK_BLOCKS[8] = { "▁", "▂", "▃", "▄", "▅", "▆", "▇", "█" };

static const char *const BIG_DIGITS[10][3] = {
    { "█▀█", "█ █", "▀▀▀" },
    { " ▀█", "  █", "  ▀" },
    { "▀▀█", "█▀▀", "▀▀▀" },
    { "▀▀█", " ▀█", "▀▀▀" },
    { "█ █", "▀▀█", "  ▀" },
    { "█▀▀", "▀▀█", "▀▀▀" },
    { "█▀▀", "█▀█", "▀▀▀" },
    { "▀▀█", "  █", "  ▀" },
    { "█▀█", "█▀█", "▀▀▀" },
    { "█▀█", "▀▀█", "▀▀▀" }
};

typedef struct {
    char data[131072];
    size_t len;
} FrameBuf;

static void fb_append(FrameBuf *fb, const char *s) {
    size_t n = strlen(s);
    if (fb->len + n >= sizeof(fb->data)) return;
    memcpy(fb->data + fb->len, s, n);
    fb->len += n;
}

static void fb_printf(FrameBuf *fb, const char *fmt, ...) {
    if (fb->len >= sizeof(fb->data) - 1) return;
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(fb->data + fb->len, sizeof(fb->data) - fb->len, fmt, ap);
    va_end(ap);
    if (w > 0) {
        size_t add = (size_t)w;
        if (fb->len + add >= sizeof(fb->data)) fb->len = sizeof(fb->data) - 1;
        else fb->len += add;
    }
}

static void fb_move(FrameBuf *fb, int r, int c) {
    if (r < 1) r = 1;
    if (c < 1) c = 1;
    fb_printf(fb, "\x1b[%d;%dH", r, c);
}

static void fb_repeat(FrameBuf *fb, const char *s, int count) {
    for (int i = 0; i < count; i++) fb_append(fb, s);
}

static void fb_flush(const FrameBuf *fb) {
    size_t sent = 0;
    while (sent < fb->len) {
        ssize_t n = write(STDOUT_FILENO, fb->data + sent, fb->len - sent);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static void restore_atexit(void) {
    tui_leave();
}

void tui_enter(void) {
    if (g_raw_active) return;
    if (tcgetattr(STDIN_FILENO, &g_orig_termios) == -1) return;
    struct termios raw = g_orig_termios;
    raw.c_iflag &= ~(unsigned long)(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_oflag &= ~(unsigned long)(OPOST);
    raw.c_cflag |= (unsigned long)(CS8);
    raw.c_lflag &= ~(unsigned long)(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) return;
    g_raw_active = true;
    atexit(restore_atexit);

    try_zoom_enter();
    const char *seq = "\x1b[?1049h\x1b[?25l\x1b[2J";
    (void)write(STDOUT_FILENO, seq, strlen(seq));
}

void tui_leave(void) {
    if (!g_raw_active) return;
    g_raw_active = false;
    const char *seq = "\x1b[0m\x1b[0 q\x1b[?25h\x1b[?1049l";
    (void)write(STDOUT_FILENO, seq, strlen(seq));
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig_termios);
    try_zoom_leave();
}

void tui_get_size(int *rows, int *cols) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 0 && ws.ws_col > 0) {
        *rows = ws.ws_row;
        *cols = ws.ws_col;
    } else {
        *rows = 24;
        *cols = 80;
    }
}

typedef struct {
    size_t start;
    size_t end;
} LineSpan;

static int wrap_text(const char *text, size_t len, int max_w, LineSpan *lines, int max_lines) {
    int nlines = 0;
    size_t i = 0;
    while (i < len && nlines < max_lines) {
        size_t line_start = i;
        size_t last_space = (size_t)-1;
        int col = 0;
        while (i < len) {
            char c = text[i];
            if (c == '\n') {
                lines[nlines].start = line_start;
                lines[nlines].end = i + 1;
                nlines++;
                i++;
                goto next_line;
            }
            if (c == ' ') last_space = i;
            col++;
            if (col > max_w) {
                if (last_space != (size_t)-1 && last_space > line_start) {
                    lines[nlines].start = line_start;
                    lines[nlines].end = last_space + 1;
                    i = last_space + 1;
                } else {
                    lines[nlines].start = line_start;
                    lines[nlines].end = i;
                }
                nlines++;
                goto next_line;
            }
            i++;
        }
        lines[nlines].start = line_start;
        lines[nlines].end = len;
        nlines++;
    next_line:
        ;
    }
    return nlines;
}

static bool ci_contains(const char *hay, const char *needle) {
    if (!needle || !needle[0]) return true;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t k = 0;
        while (k < nlen && p[k] && tolower((unsigned char)p[k]) == tolower((unsigned char)needle[k])) {
            k++;
        }
        if (k == nlen) return true;
    }
    return false;
}

static void render_big_number(FrameBuf *fb, int num, int top_row, int left_col,
                              const char *color, const char *suffix, const char *dim_color) {
    if (num < 0) num = 0;
    char digits[16];
    snprintf(digits, sizeof(digits), "%d", num);
    size_t len = strlen(digits);

    for (int r = 0; r < 3; r++) {
        fb_move(fb, top_row + r, left_col);
        fb_append(fb, color);
        for (size_t i = 0; i < len; i++) {
            int d = digits[i] - '0';
            if (d >= 0 && d <= 9) {
                fb_append(fb, BIG_DIGITS[d][r]);
                fb_append(fb, " ");
            }
        }
        if (r == 1 && suffix && suffix[0]) {
            fb_printf(fb, "%s %s", dim_color, suffix);
        }
        fb_append(fb, "\x1b[0m");
    }
}

static void render_sparkline(FrameBuf *fb, const double *vals, int count, int max_width, const Theme *t) {
    if (count <= 0) {
        fb_printf(fb, "%s(not enough samples)\x1b[0m", t->dim);
        return;
    }
    double max_v = 10.0;
    for (int i = 0; i < count; i++) {
        if (vals[i] > max_v) max_v = vals[i];
    }
    int n = count < max_width ? count : max_width;
    fb_append(fb, t->accent);
    for (int i = 0; i < n; i++) {
        int idx = (count <= max_width) ? i : (int)((double)i * (count - 1) / (double)(n - 1));
        int level = (int)((vals[idx] / max_v) * 7.0 + 0.5);
        if (level < 0) level = 0;
        if (level > 7) level = 7;
        fb_append(fb, SPARK_BLOCKS[level]);
    }
    fb_append(fb, "\x1b[0m");
}

static void render_dual_chart(FrameBuf *fb, const double *net_vals, const double *raw_vals, int count,
                              int top_row, int left_col, int width, int height, const Theme *t) {
    if (count <= 0 || height < 2) {
        fb_move(fb, top_row, left_col);
        fb_printf(fb, "%s(complete a slightly longer test to plot the WPM curve)\x1b[0m", t->dim);
        return;
    }
    double max_v = 10.0;
    for (int i = 0; i < count; i++) {
        if (net_vals[i] > max_v) max_v = net_vals[i];
        if (raw_vals[i] > max_v) max_v = raw_vals[i];
    }
    int cols = width - 7;
    if (cols > count * 2) cols = count * 2;
    if (cols < 12) cols = 12;
    if (cols > width - 7) cols = width - 7;

    for (int r = 0; r < height; r++) {
        double level_val = max_v * (double)(height - r) / (double)height;
        double cell_top = (double)(height - r) / (double)height;
        double cell_bot = (double)(height - r - 1) / (double)height;

        fb_move(fb, top_row + r, left_col);
        if (r == 0 || r == height - 1 || r == height / 2) {
            fb_printf(fb, "%s%4.0f │ ", t->dim, level_val);
        } else {
            fb_printf(fb, "%s     │ ", t->dim);
        }
        for (int c = 0; c < cols; c++) {
            int idx = (cols == 1) ? 0 : (int)((double)c * (count - 1) / (double)(cols - 1));
            double nn = net_vals[idx] / max_v;
            double nr = raw_vals[idx] / max_v;

            bool raw_here = (nr >= cell_bot && nr <= cell_top);
            if (nn >= cell_top) {
                fb_printf(fb, "%s█", t->accent);
            } else if (nn > cell_bot) {
                int frac = (int)(((nn - cell_bot) / (cell_top - cell_bot)) * 7.0);
                if (frac < 0) frac = 0;
                if (frac > 7) frac = 7;
                fb_printf(fb, "%s%s", t->accent, SPARK_BLOCKS[frac]);
            } else if (raw_here) {
                fb_printf(fb, "%s•", t->dim);
            } else {
                fb_append(fb, " ");
            }
        }
        fb_append(fb, "\x1b[0m");
    }
    fb_move(fb, top_row + height, left_col);
    fb_printf(fb, "%s     └", t->dim);
    fb_repeat(fb, "─", cols + 1);
    fb_printf(fb, "  %s█%s wpm   %s•%s raw\x1b[0m", t->accent, t->dim, t->dim, t->dim);
}

static int calc_focus_width(const Config *cfg, int term_cols) {
    int w = cfg->max_width;
    if (w <= 0) {
        w = (int)(term_cols * 0.78);
        if (w > 100) w = 100;
        if (w < 56) w = term_cols - 6;
    }
    if (w > term_cols - 6) w = term_cols - 6;
    if (w < 24) w = 24;
    return w;
}

static size_t calc_pace_pos(const UiMeta *meta, const Config *cfg, const TypingEngine *eng, uint64_t ts_ms) {
    if (!eng->started || cfg->pace_mode == PACE_OFF) return (size_t)-1;
    uint64_t elapsed_ms = (ts_ms > eng->start_ms) ? (ts_ms - eng->start_ms) : 0;
    double chars = 0.0;
    if (cfg->pace_mode == PACE_PB && meta->ghost_count >= 2) {
        double sec = (double)elapsed_ms / 1000.0;
        int idx = (int)sec;
        double frac = sec - (double)idx;
        if (idx <= 0) {
            chars = (double)meta->ghost_pos[0] * sec;
        } else if (idx >= meta->ghost_count) {
            chars = (double)meta->ghost_pos[meta->ghost_count - 1];
        } else {
            double a = (double)meta->ghost_pos[idx - 1];
            double b = (double)meta->ghost_pos[idx];
            chars = a + (b - a) * frac;
        }
    } else if (meta->pace_wpm > 0.0) {
        chars = (meta->pace_wpm * 5.0) * ((double)elapsed_ms / 60000.0);
    } else {
        return (size_t)-1;
    }
    if (chars < 0.0) chars = 0.0;
    size_t p = (size_t)chars;
    if (p >= eng->text_len) p = eng->text_len > 0 ? eng->text_len - 1 : 0;
    return p;
}

static void render_char_styled(FrameBuf *fb, const TypingEngine *eng, const Config *cfg,
                               const Theme *t, size_t i, size_t word_start, size_t pace_pos,
                               uint64_t ts_ms) {
    char ch = eng->text[i];
    char display = (ch == '\n') ? ' ' : ch;
    bool is_cur = (i == eng->pos);
    bool is_pace = (i == pace_pos && !is_cur);

    if (is_cur) {
        bool err_flash = (eng->flash_err_ms > 0 && ts_ms >= eng->flash_err_ms && (ts_ms - eng->flash_err_ms) < 140);
        if (eng->strict_mode && eng->strict_locked) {
            char show = eng->strict_err_char >= 32 ? eng->strict_err_char : display;
            fb_printf(fb, "%s%c\x1b[0m", t->err, show);
        } else if (err_flash) {
            fb_printf(fb, "%s\x1b[4m%c\x1b[0m", t->err, display);
        } else if (cfg->cursor == CURSOR_BLOCK) {
            fb_printf(fb, "\x1b[7m%c\x1b[0m", display);
        } else if (cfg->cursor == CURSOR_UNDERLINE) {
            fb_printf(fb, "%s\x1b[4m%c\x1b[0m", t->accent, display);
        } else {
            /* Zero-shift bold underline highlight for bar caret */
            fb_printf(fb, "%s\x1b[1;4m%c\x1b[0m", t->accent, display);
        }
        return;
    }

    if (is_pace) {
        fb_printf(fb, "%s\x1b[7m%c\x1b[0m", t->dim, display);
        return;
    }

    if (eng->state[i] == CHAR_CORRECT) {
        bool completed_word = (i < word_start);
        bool word_flash = (eng->flash_word_ms > 0 && ts_ms >= eng->flash_word_ms &&
                           (ts_ms - eng->flash_word_ms) < 180 &&
                           i >= eng->flash_word_start && i < eng->flash_word_end);
        if (word_flash && display != ' ') {
            fb_printf(fb, "%s\x1b[1m%c\x1b[0m", t->accent, display);
        } else if (completed_word && cfg->typed_effect == TYPED_HIDE) {
            fb_append(fb, " ");
        } else if (completed_word && cfg->typed_effect == TYPED_DOTS && display != ' ') {
            fb_printf(fb, "%s•\x1b[0m", t->dim);
        } else if (completed_word && cfg->typed_effect == TYPED_FADE) {
            fb_printf(fb, "%s\x1b[2m%c\x1b[0m", t->dim, display);
        } else {
            fb_printf(fb, "%s%c\x1b[0m", t->fg, display);
        }
    } else if (eng->state[i] == CHAR_WRONG) {
        fb_printf(fb, "%s%c\x1b[0m", t->err, display);
    } else {
        fb_printf(fb, "%s%c\x1b[0m", t->dim, display);
    }
}

static void render_typing(FrameBuf *fb, const UiMeta *meta, const Config *cfg,
                          const TypingEngine *eng, const Theme *t) {
    int max_w = calc_focus_width(cfg, meta->cols);
    int left = (meta->cols - max_w) / 2;
    if (left < 2) left = 2;

    bool compact_h = (meta->rows < 20);
    bool compact_w = (max_w < 60);
    int row_step = compact_h ? 1 : 2;
    int block_h = (cfg->tape_mode != TAPE_OFF) ? 1 : (1 + 2 * row_step);
    int mid_row = (meta->rows - block_h) / 2 + 1;
    int min_top = compact_h ? 4 : 6;
    if (mid_row < min_top) mid_row = min_top;

    uint64_t ts_ms = now_ms();
    TestMetrics m = engine_metrics(eng, ts_ms);
    size_t pace_pos = calc_pace_pos(meta, cfg, eng, ts_ms);

    size_t word_start = eng->pos;
    while (word_start > 0 && eng->text[word_start - 1] != ' ' && eng->text[word_start - 1] != '\n') {
        word_start--;
    }

    /* Calm single-line header (never wraps at 28pt) */
    if (!eng->started && !cfg->zen_mode) {
        fb_move(fb, compact_h ? 1 : 2, left);
        fb_printf(fb, "%sttype\x1b[0m", t->accent);

        if (compact_w) {
            const char *mn[6] = { "time", "words", "quote", "code", "weak", "file" };
            fb_printf(fb, "   %s%s", t->accent, mn[(int)cfg->mode]);
            if (cfg->mode == MODE_TIME) fb_printf(fb, " %ds", TIME_OPTS[cfg->time_idx]);
            else if (cfg->mode == MODE_WORDS) fb_printf(fb, " %dw", WORD_OPTS[cfg->words_idx]);
            else if (cfg->mode == MODE_CODE) fb_printf(fb, " %s", LANG_OPTS[cfg->lang_idx]);
            fb_printf(fb, "  %s(%s)\x1b[0m", t->dim, cfg->strict_mode ? "strict" : "free");
        } else {
            const char *mode_names[5] = { "time", "words", "quote", "code", "weak" };
            fb_append(fb, "   ");
            for (int i = 0; i < 5; i++) {
                bool sel = ((int)cfg->mode == i);
                fb_printf(fb, "%s%s\x1b[0m  ", sel ? t->accent : t->dim, mode_names[i]);
            }
            fb_printf(fb, "%s│  ", t->dim);
            if (cfg->mode == MODE_TIME) {
                for (int i = 0; i < 4; i++) {
                    bool sel = (cfg->time_idx == i);
                    fb_printf(fb, "%s%d\x1b[0m  ", sel ? t->accent : t->dim, TIME_OPTS[i]);
                }
            } else if (cfg->mode == MODE_WORDS) {
                for (int i = 0; i < 4; i++) {
                    bool sel = (cfg->words_idx == i);
                    fb_printf(fb, "%s%d\x1b[0m  ", sel ? t->accent : t->dim, WORD_OPTS[i]);
                }
            } else if (cfg->mode == MODE_CODE) {
                for (int i = 0; i < 5; i++) {
                    bool sel = (cfg->lang_idx == i);
                    fb_printf(fb, "%s%s\x1b[0m  ", sel ? t->accent : t->dim, LANG_OPTS[i]);
                }
            } else if (cfg->mode == MODE_CUSTOM) {
                fb_printf(fb, "%sfile\x1b[0m", t->accent);
            }
            if (cfg->punctuation) fb_printf(fb, " %s@punct\x1b[0m", t->accent);
            if (cfg->numbers) fb_printf(fb, " %s#nums\x1b[0m", t->accent);
        }
    }

    /* Timer / progress right above text (hidden in zen mode) */
    if (!cfg->zen_mode) {
    int hud_row = mid_row - (compact_h ? 2 : 3);
    if (hud_row < 2) hud_row = 2;
    fb_move(fb, hud_row, left);
    if (cfg->mode == MODE_TIME) {
        int disp = (int)(eng->started ? m.remaining_s + 0.99 : TIME_OPTS[cfg->time_idx]);
        fb_printf(fb, "%s%d\x1b[0m", t->accent, disp);
    } else {
        fb_printf(fb, "%s%zu/%zu\x1b[0m", t->accent, eng->pos, eng->text_len);
    }
    if (eng->started) {
        fb_printf(fb, "   %s%.0f wpm   %.0f%%\x1b[0m", t->dim, m.net_wpm, m.accuracy);
    } else if (meta->pace_wpm > 0.0) {
        fb_printf(fb, "   %space %.0f\x1b[0m", t->dim, meta->pace_wpm);
    }
    if (eng->strict_mode && eng->strict_locked) {
        fb_printf(fb, "   %sbackspace\x1b[0m", t->err);
    }

    /* Thin progress line directly under timer */
    double prog = 0.0;
    if (cfg->mode == MODE_TIME) {
        prog = eng->started ? (m.elapsed_s / (double)TIME_OPTS[cfg->time_idx]) : 0.0;
    } else {
        prog = eng->text_len > 0 ? ((double)eng->pos / (double)eng->text_len) : 0.0;
    }
    if (prog < 0.0) prog = 0.0;
    if (prog > 1.0) prog = 1.0;
    int filled = (int)(prog * max_w + 0.5);
    if (filled > max_w) filled = max_w;
    fb_move(fb, hud_row + 1, left);
    fb_append(fb, t->accent);
    fb_repeat(fb, "━", filled);
    fb_append(fb, t->dim);
    fb_repeat(fb, "─", max_w - filled);
    fb_append(fb, "\x1b[0m");
    } /* !cfg->zen_mode */

    if (cfg->tape_mode != TAPE_OFF) {
        size_t anchor = eng->pos;
        if (cfg->tape_mode == TAPE_WORD) anchor = word_start;
        int caret_col = max_w / 2;
        size_t win_start = (anchor > (size_t)caret_col) ? (anchor - (size_t)caret_col) : 0;
        int start_x = left + (caret_col - (int)(anchor - win_start));

        fb_move(fb, mid_row, start_x);
        for (size_t i = win_start; i < eng->text_len && (int)(i - win_start) + (start_x - left) < max_w; i++) {
            render_char_styled(fb, eng, cfg, t, i, word_start, pace_pos, ts_ms);
        }
    } else {
        LineSpan lines[256];
        int total_lines = wrap_text(eng->text, eng->text_len, max_w, lines, 256);
        int cur_line = 0;
        for (int l = 0; l < total_lines; l++) {
            if (eng->pos >= lines[l].start && eng->pos < lines[l].end) {
                cur_line = l;
                break;
            }
            if (l == total_lines - 1) cur_line = l;
        }
        int view_start = (cur_line > 0) ? cur_line - 1 : 0;
        if (view_start + 3 > total_lines && total_lines > 3) view_start = total_lines - 3;
        int view_end = view_start + 3;
        if (view_end > total_lines) view_end = total_lines;

        for (int l = view_start; l < view_end; l++) {
            int r = mid_row + (l - view_start) * row_step;
            if (r >= meta->rows - 1) break;
            fb_move(fb, r, left);
            for (size_t i = lines[l].start; i < lines[l].end; i++) {
                render_char_styled(fb, eng, cfg, t, i, word_start, pace_pos, ts_ms);
            }
        }
    }

    /* Compact-safe footer */
    if (!eng->started && !cfg->zen_mode && meta->rows >= 10) {
        if (!compact_h) {
            fb_move(fb, meta->rows - 2, left);
            fb_printf(fb, "%s%s · %s · typed:%s · tape:%s · pace:%s\x1b[0m",
                      t->dim, t->name, cfg->strict_mode ? "strict" : "free",
                      TYPED_NAMES[cfg->typed_effect], TAPE_NAMES[cfg->tape_mode],
                      PACE_NAMES[cfg->pace_mode]);
        }
        fb_move(fb, meta->rows - (compact_h ? 0 : 1), left);
        if (compact_w) {
            fb_printf(fb, "%stab:next  esc:menu  ^h:stats  ^q:quit\x1b[0m", t->dim);
        } else {
            fb_printf(fb, "%stab - restart   esc - command line   ^t - theme   ^h - stats   ^q - quit\x1b[0m", t->dim);
        }
        if (meta->notice[0] && meta->rows >= 14) {
            fb_move(fb, meta->rows - (compact_h ? 1 : 3), left);
            fb_printf(fb, "%s%s\x1b[0m", t->accent, meta->notice);
        }
    }
}

static void render_palette(FrameBuf *fb, const UiMeta *meta, const Config *cfg, const Theme *t) {
    int pw = 54;
    if (pw > meta->cols - 6) pw = meta->cols - 6;
    int left = (meta->cols - pw) / 2;
    if (left < 1) left = 1;
    int max_show = meta->rows - 6;
    if (max_show > 10) max_show = 10;
    if (max_show < 3) max_show = 3;
    int top = (meta->rows - (max_show + 4)) / 2;
    if (top < 1) top = 1;

    fb_move(fb, top, left);
    fb_printf(fb, "%scommand line  %s(type to filter, enter to apply, esc to close)\x1b[0m", t->accent, t->dim);
    fb_move(fb, top + 1, left);
    fb_printf(fb, "%s> %s%s_\x1b[0m", t->accent, t->fg, meta->pal_query);
    fb_move(fb, top + 2, left);
    fb_append(fb, t->dim);
    fb_repeat(fb, "─", pw);
    fb_append(fb, "\x1b[0m");

    int shown = 0;
    int match_idx = 0;
    for (int i = 0; i < meta->pal_count; i++) {
        if (!ci_contains(meta->pal_items[i].label, meta->pal_query)) continue;
        if (match_idx >= meta->pal_selected - max_show + 1 && shown < max_show) {
            bool sel = (match_idx == meta->pal_selected);
            fb_move(fb, top + 3 + shown, left);
            fb_printf(fb, "%s%s %s\x1b[0m",
                      sel ? t->accent : t->dim,
                      sel ? "▸" : " ",
                      meta->pal_items[i].label);
            shown++;
        }
        match_idx++;
    }
    if (match_idx == 0) {
        fb_move(fb, top + 3, left);
        fb_printf(fb, "%s  no matching commands\x1b[0m", t->dim);
    }

    (void)cfg;
}

static void render_result(FrameBuf *fb, const UiMeta *meta, const Config *cfg,
                          const TypingEngine *eng, const WeakProfile *wp, const Theme *t) {
    (void)cfg;
    int max_w = meta->cols - 6;
    if (max_w > 96) max_w = 96;
    if (max_w < 30) max_w = 30;
    int left = (meta->cols - max_w) / 2;
    if (left < 2) left = 2;

    TestMetrics m = engine_metrics(eng, now_ms());
    bool compact = (meta->rows < 22 || max_w < 64);

    fb_move(fb, 1, left);
    fb_printf(fb, "%sttype · results\x1b[0m", t->accent);
    if (meta->new_pb) {
        fb_printf(fb, "   %s★ PB!\x1b[0m", t->ok);
    } else if (meta->prev_pb > 0.0) {
        fb_printf(fb, "   %s(pb %.0f)\x1b[0m", t->dim, meta->prev_pb);
    }

    int next_row;
    if (compact) {
        fb_move(fb, 3, left);
        fb_printf(fb, "%s%.0f wpm   %s%.1f%% acc   %sraw %.0f   con %.0f%%   %.1fs\x1b[0m",
                  t->accent, m.net_wpm, t->fg, m.accuracy,
                  t->dim, m.raw_wpm, m.consistency, m.elapsed_s);
        fb_move(fb, 4, left);
        fb_printf(fb, "%smode %s   chars %d/%d/%d/%d\x1b[0m",
                  t->dim, meta->mode_key, m.correct, m.incorrect, m.extra, m.missed);
        next_row = 6;
    } else {
        render_big_number(fb, (int)(m.net_wpm + 0.5), 3, left, t->accent, "wpm", t->dim);
        render_big_number(fb, (int)(m.accuracy + 0.5), 3, left + max_w / 3, t->fg, "% acc", t->dim);
        fb_move(fb, 4, left + (max_w * 2) / 3);
        fb_printf(fb, "%sraw %s%.0f   %scon %s%.0f%%   %s%.1fs\x1b[0m",
                  t->dim, t->fg, m.raw_wpm,
                  t->dim, t->fg, m.consistency,
                  t->dim, m.elapsed_s);
        fb_move(fb, 7, left);
        fb_printf(fb, "%smode %s%s   %schars %s%d%s/%s%d%s/%s%d/%d\x1b[0m",
                  t->dim, t->fg, meta->mode_key, t->dim,
                  t->fg, m.correct, t->dim, t->err, m.incorrect, t->dim, m.extra, m.missed);
        next_row = 9;
    }

    int chart_h = meta->rows - next_row - 5;
    if (chart_h > 7) chart_h = 7;
    if (chart_h >= 2) {
        render_dual_chart(fb, eng->wpm_samples, eng->raw_samples, eng->sample_count,
                          next_row, left, max_w, chart_h, t);
        next_row += chart_h + 2;
    }

    if (m.weak_count > 0 && next_row < meta->rows - 2) {
        fb_move(fb, next_row, left);
        fb_printf(fb, "%sslowest: ", t->dim);
        for (int i = 0; i < m.weak_count; i++) fb_printf(fb, "%s%s ", t->accent, m.weak_bigrams[i]);
        fb_append(fb, "\x1b[0m");
        next_row++;
    }

    char wchars[6];
    size_t wc = weak_top_chars(wp, wchars, 5);
    if (wc > 0 && next_row < meta->rows - 2) {
        fb_move(fb, next_row, left);
        fb_printf(fb, "%sweak keys (w): ", t->dim);
        for (size_t i = 0; i < wc; i++) fb_printf(fb, "%s'%c' ", t->accent, wchars[i]);
        fb_append(fb, "\x1b[0m");
    }

    fb_move(fb, meta->rows - 1, left);
    if (meta->last_weak_count > 0) {
        fb_printf(fb, "%stab/enter:next  w:weak  b:bigrams  h:stats  q:quit\x1b[0m", t->dim);
    } else {
        fb_printf(fb, "%stab/enter:next  w:weak  h:stats  q:quit\x1b[0m", t->dim);
    }
}

static void render_history(FrameBuf *fb, const UiMeta *meta, const Theme *t) {
    bool compact = (meta->rows < 22);
    int max_w = meta->cols - (compact ? 4 : 12);
    if (max_w > 96) max_w = 96;
    if (max_w < 36) max_w = 36;
    int left = (meta->cols - max_w) / 2;
    if (left < 2) left = 2;

    int row = compact ? 1 : 2;
    fb_move(fb, row, left);
    fb_printf(fb, "%sttype · progress & personal bests\x1b[0m", t->accent);
    row += compact ? 1 : 2;

    PbEntry pbs[MAX_PB_MODES];
    size_t npbs = stats_load_pbs(pbs, MAX_PB_MODES);
    fb_move(fb, row, left);
    fb_printf(fb, "%spersonal bests\x1b[0m", t->dim);
    row++;
    int cols_per_row = max_w / 22;
    if (cols_per_row < 2) cols_per_row = 2;
    if (cols_per_row > 4) cols_per_row = 4;

    if (npbs == 0) {
        fb_move(fb, row, left);
        fb_printf(fb, "%s(no completed tests yet)\x1b[0m", t->dim);
        row += compact ? 1 : 2;
    } else {
        size_t pb_limit = compact ? (size_t)cols_per_row : 8;
        if (npbs < pb_limit) pb_limit = npbs;
        int pb_rows = ((int)pb_limit + cols_per_row - 1) / cols_per_row;
        for (size_t i = 0; i < pb_limit; i++) {
            fb_move(fb, row + (int)i / cols_per_row, left + ((int)i % cols_per_row) * 22);
            fb_printf(fb, "%s%-10s %s%3.0f%s wpm",
                      t->dim, pbs[i].mode_key, t->ok, pbs[i].best_wpm, t->dim);
        }
        row += pb_rows + 1;
    }

    HistoryEntry rec[20];
    size_t nrec = stats_load_recent(rec, 20);
    double trend[20];
    for (size_t i = 0; i < nrec; i++) trend[i] = rec[i].net_wpm;

    if (row < meta->rows - 3) {
        fb_move(fb, row, left);
        fb_printf(fb, "%slast %zu trend   ", t->dim, nrec);
        render_sparkline(fb, trend, (int)nrec, max_w - 18, t);
        row += compact ? 1 : 2;
    }

    int footer_row = meta->rows - (compact ? 0 : 1);
    if (row < footer_row - 1) {
        fb_move(fb, row, left);
        if (max_w < 54) {
            fb_printf(fb, "%smode       net   raw   acc   time\x1b[0m", t->dim);
        } else {
            fb_printf(fb, "%smode          net      raw       acc      con      time\x1b[0m", t->dim);
        }
        row++;

        int avail = footer_row - row - (compact ? 0 : 1);
        if (avail < 0) avail = 0;
        int show = (int)(nrec < (size_t)avail ? nrec : (size_t)avail);
        for (int i = 0; i < show; i++) {
            const HistoryEntry *e = &rec[nrec - 1 - (size_t)i];
            fb_move(fb, row + i, left);
            if (max_w < 54) {
                fb_printf(fb, "%s%-10s %s%3.0f   %s%3.0f  %4.0f%%  %4.1fs\x1b[0m",
                          t->dim, e->mode_key, t->fg, e->net_wpm, t->dim,
                          e->raw_wpm, e->accuracy, e->elapsed_s);
            } else {
                fb_printf(fb, "%s%-12s %s%4.0f     %s%4.0f     %5.1f%%     %3.0f%%     %4.1fs\x1b[0m",
                          t->dim, e->mode_key, t->fg, e->net_wpm, t->dim,
                          e->raw_wpm, e->accuracy, e->consistency, e->elapsed_s);
            }
        }
    }

    fb_move(fb, footer_row, left);
    fb_printf(fb, "%sesc / h / enter: back   q: quit\x1b[0m", t->dim);
}

void tui_render(const UiMeta *meta, const Config *cfg, const TypingEngine *eng,
                const WeakProfile *wp, const Theme *theme) {
    static FrameBuf fb;
    fb.len = 0;
    int live_r = meta->rows, live_c = meta->cols;
    tui_get_size(&live_r, &live_c);
    UiMeta snap = *meta;
    snap.rows = live_r;
    snap.cols = live_c;
    meta = &snap;
    if (meta->force_clear) fb_append(&fb, "\x1b[2J");
    fb_append(&fb, "\x1b[H");
    if (theme->bg && theme->bg[0]) fb_append(&fb, theme->bg);
    fb_append(&fb, "\x1b[2J");

    switch (meta->screen) {
        case SCREEN_TYPING:  render_typing(&fb, meta, cfg, eng, theme); break;
        case SCREEN_PALETTE: render_palette(&fb, meta, cfg, theme); break;
        case SCREEN_RESULT:  render_result(&fb, meta, cfg, eng, wp, theme); break;
        case SCREEN_HISTORY: render_history(&fb, meta, theme); break;
    }

    fb_flush(&fb);
}
