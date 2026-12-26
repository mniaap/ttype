#define _POSIX_C_SOURCE 200809L

#include "config.h"
#include "engine.h"
#include "stats.h"
#include "themes.h"
#include "tui.h"

#include <ctype.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t g_running = 1;
static volatile sig_atomic_t g_resized = 0;

static void on_sigint(int sig) {
    (void)sig;
    g_running = 0;
}

static void on_sigwinch(int sig) {
    (void)sig;
    g_resized = 1;
}

enum CmdId {
    CMD_MODE_TIME = 1, CMD_MODE_WORDS, CMD_MODE_QUOTE, CMD_MODE_CODE, CMD_MODE_WEAK,
    CMD_T15, CMD_T30, CMD_T60, CMD_T120,
    CMD_W10, CMD_W25, CMD_W50, CMD_W100,
    CMD_LANG_C, CMD_LANG_PY, CMD_LANG_JS, CMD_LANG_RS, CMD_LANG_SH,
    CMD_PUNCT, CMD_NUMS, CMD_ZEN, CMD_BIGRAM_DRILL, CMD_ERR_FREE, CMD_ERR_STRICT,
    CMD_TYPED_KEEP, CMD_TYPED_FADE, CMD_TYPED_HIDE, CMD_TYPED_DOTS,
    CMD_TAPE_OFF, CMD_TAPE_LETTER, CMD_TAPE_WORD,
    CMD_PACE_OFF, CMD_PACE_PB, CMD_PACE_AVG, CMD_PACE_LAST, CMD_PACE_60, CMD_PACE_80, CMD_PACE_100,
    CMD_CURSOR_BAR, CMD_CURSOR_BLOCK, CMD_CURSOR_LINE,
    CMD_TH_SERIKA, CMD_TH_ANSI, CMD_TH_TOKYO, CMD_TH_CAT, CMD_TH_GRUV, CMD_TH_ROSE, CMD_TH_MONO,
    CMD_WIDTH_48, CMD_WIDTH_58, CMD_WIDTH_72, CMD_WIDTH_90,
    CMD_HISTORY
};

static const PaletteItem PALETTE_ITEMS[] = {
    { CMD_MODE_TIME,  "mode: time" },
    { CMD_MODE_WORDS, "mode: words" },
    { CMD_MODE_QUOTE, "mode: quote" },
    { CMD_MODE_CODE,  "mode: code" },
    { CMD_MODE_WEAK,  "mode: weak-key drill" },
    { CMD_T15,        "time: 15s" },
    { CMD_T30,        "time: 30s" },
    { CMD_T60,        "time: 60s" },
    { CMD_T120,       "time: 120s" },
    { CMD_W10,        "words: 10" },
    { CMD_W25,        "words: 25" },
    { CMD_W50,        "words: 50" },
    { CMD_W100,       "words: 100" },
    { CMD_LANG_C,     "code: c" },
    { CMD_LANG_PY,    "code: python" },
    { CMD_LANG_JS,    "code: javascript" },
    { CMD_LANG_RS,    "code: rust" },
    { CMD_LANG_SH,    "code: bash" },
    { CMD_PUNCT,      "toggle: punctuation" },
    { CMD_NUMS,       "toggle: numbers" },
    { CMD_ZEN,        "toggle: zen / focus mode" },
    { CMD_BIGRAM_DRILL,"mode: slowest-bigram drill" },
    { CMD_ERR_FREE,   "error mode: free-flow" },
    { CMD_ERR_STRICT, "error mode: strict (stop on error)" },
    { CMD_TYPED_KEEP, "typed effect: keep" },
    { CMD_TYPED_FADE, "typed effect: fade" },
    { CMD_TYPED_HIDE, "typed effect: hide" },
    { CMD_TYPED_DOTS, "typed effect: dots" },
    { CMD_TAPE_OFF,   "tape mode: off" },
    { CMD_TAPE_LETTER,"tape mode: letter" },
    { CMD_TAPE_WORD,  "tape mode: word" },
    { CMD_PACE_OFF,   "pace caret: off" },
    { CMD_PACE_PB,    "pace caret: personal best (pb)" },
    { CMD_PACE_AVG,   "pace caret: average (last 10)" },
    { CMD_PACE_LAST,  "pace caret: previous test" },
    { CMD_PACE_60,    "pace caret: 60 wpm" },
    { CMD_PACE_80,    "pace caret: 80 wpm" },
    { CMD_PACE_100,   "pace caret: 100 wpm" },
    { CMD_CURSOR_BAR, "caret style: bar" },
    { CMD_CURSOR_BLOCK,"caret style: block" },
    { CMD_CURSOR_LINE,"caret style: underline" },
    { CMD_TH_SERIKA,  "theme: serika" },
    { CMD_TH_ANSI,    "theme: terminal" },
    { CMD_TH_TOKYO,   "theme: tokyo-night" },
    { CMD_TH_CAT,     "theme: catppuccin" },
    { CMD_TH_GRUV,    "theme: gruvbox" },
    { CMD_TH_ROSE,    "theme: rose-pine" },
    { CMD_TH_MONO,    "theme: monochrome" },
    { CMD_WIDTH_48,   "line width: 48 (compact focus)" },
    { CMD_WIDTH_58,   "line width: auto (fills terminal)" },
    { CMD_WIDTH_72,   "line width: 72 (wide)" },
    { CMD_WIDTH_90,   "line width: 90 (extra wide)" },
    { CMD_HISTORY,    "view: history & personal bests" }
};
static const int PALETTE_COUNT = (int)(sizeof(PALETTE_ITEMS) / sizeof(PALETTE_ITEMS[0]));

static bool ci_match(const char *hay, const char *needle) {
    if (!needle[0]) return true;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t k = 0;
        while (k < nlen && p[k] && tolower((unsigned char)p[k]) == tolower((unsigned char)needle[k])) k++;
        if (k == nlen) return true;
    }
    return false;
}

static int palette_match_count(const UiMeta *meta) {
    int cnt = 0;
    for (int i = 0; i < meta->pal_count; i++) {
        if (ci_match(meta->pal_items[i].label, meta->pal_query)) cnt++;
    }
    return cnt;
}

static int palette_selected_id(const UiMeta *meta) {
    int idx = 0;
    for (int i = 0; i < meta->pal_count; i++) {
        if (!ci_match(meta->pal_items[i].label, meta->pal_query)) continue;
        if (idx == meta->pal_selected) return meta->pal_items[i].id;
        idx++;
    }
    return -1;
}

static double resolve_pace_wpm(const Config *cfg, const char *mode_key) {
    switch (cfg->pace_mode) {
        case PACE_PB:     return stats_get_pb(mode_key);
        case PACE_AVG:    return stats_get_avg_last(mode_key, 10);
        case PACE_LAST:   return stats_get_last(mode_key);
        case PACE_CUSTOM: return (double)cfg->pace_custom_wpm;
        default:          return 0.0;
    }
}

static void start_new_test(UiMeta *meta, const Config *cfg, TypingEngine *eng, const WeakProfile *wp) {
    unsigned int seed = (unsigned int)(now_ms() ^ (uint64_t)getpid() ^ (uint64_t)time(NULL));
    engine_generate(eng, cfg, wp, seed);
    engine_mode_key(cfg, meta->mode_key, sizeof(meta->mode_key));
    meta->pace_wpm = resolve_pace_wpm(cfg, meta->mode_key);
    meta->ghost_count = (cfg->pace_mode == PACE_PB) ? stats_load_ghost(meta->mode_key, meta->ghost_pos, MAX_GHOST_SAMPLES) : 0;
    meta->ghost_count = (cfg->pace_mode == PACE_PB) ? stats_load_ghost(meta->mode_key, meta->ghost_pos, MAX_GHOST_SAMPLES) : 0;
    meta->new_pb = false;
    meta->force_clear = true;
    meta->screen = SCREEN_TYPING;
}

static void apply_command(int id, UiMeta *meta, Config *cfg, TypingEngine *eng,
                          const WeakProfile *wp, size_t *t_idx, const Theme **theme) {
    bool restart = true;
    switch (id) {
        case CMD_MODE_TIME:  cfg->mode = MODE_TIME; break;
        case CMD_MODE_WORDS: cfg->mode = MODE_WORDS; break;
        case CMD_MODE_QUOTE: cfg->mode = MODE_QUOTE; break;
        case CMD_MODE_CODE:  cfg->mode = MODE_CODE; break;
        case CMD_MODE_WEAK:  cfg->mode = MODE_WEAK; break;
        case CMD_T15:  cfg->mode = MODE_TIME; cfg->time_idx = 0; break;
        case CMD_T30:  cfg->mode = MODE_TIME; cfg->time_idx = 1; break;
        case CMD_T60:  cfg->mode = MODE_TIME; cfg->time_idx = 2; break;
        case CMD_T120: cfg->mode = MODE_TIME; cfg->time_idx = 3; break;
        case CMD_W10:  cfg->mode = MODE_WORDS; cfg->words_idx = 0; break;
        case CMD_W25:  cfg->mode = MODE_WORDS; cfg->words_idx = 1; break;
        case CMD_W50:  cfg->mode = MODE_WORDS; cfg->words_idx = 2; break;
        case CMD_W100: cfg->mode = MODE_WORDS; cfg->words_idx = 3; break;
        case CMD_LANG_C:  cfg->mode = MODE_CODE; cfg->lang_idx = 0; break;
        case CMD_LANG_PY: cfg->mode = MODE_CODE; cfg->lang_idx = 1; break;
        case CMD_LANG_JS: cfg->mode = MODE_CODE; cfg->lang_idx = 2; break;
        case CMD_LANG_RS: cfg->mode = MODE_CODE; cfg->lang_idx = 3; break;
        case CMD_LANG_SH: cfg->mode = MODE_CODE; cfg->lang_idx = 4; break;
        case CMD_PUNCT: cfg->punctuation = !cfg->punctuation; break;
        case CMD_NUMS:  cfg->numbers = !cfg->numbers; break;
        case CMD_ZEN:   cfg->zen_mode = !cfg->zen_mode; restart = false; break;
        case CMD_BIGRAM_DRILL: {
            unsigned int seed = (unsigned int)(now_ms() ^ (uint64_t)getpid() ^ (uint64_t)time(NULL));
            engine_generate_bigram_drill(eng, cfg, meta->last_weak_bigrams, meta->last_weak_count, seed);
            meta->pace_wpm = 0.0;
            meta->ghost_count = 0;
            meta->screen = SCREEN_TYPING;
            meta->force_clear = true;
            return;
        }
        case CMD_ERR_FREE:   cfg->strict_mode = false; eng->strict_mode = false; restart = false; break;
        case CMD_ERR_STRICT: cfg->strict_mode = true; eng->strict_mode = true; restart = false; break;
        case CMD_TYPED_KEEP: cfg->typed_effect = TYPED_KEEP; restart = false; break;
        case CMD_TYPED_FADE: cfg->typed_effect = TYPED_FADE; restart = false; break;
        case CMD_TYPED_HIDE: cfg->typed_effect = TYPED_HIDE; restart = false; break;
        case CMD_TYPED_DOTS: cfg->typed_effect = TYPED_DOTS; restart = false; break;
        case CMD_TAPE_OFF:    cfg->tape_mode = TAPE_OFF; restart = false; break;
        case CMD_TAPE_LETTER: cfg->tape_mode = TAPE_LETTER; restart = false; break;
        case CMD_TAPE_WORD:   cfg->tape_mode = TAPE_WORD; restart = false; break;
        case CMD_PACE_OFF:  cfg->pace_mode = PACE_OFF; restart = false; break;
        case CMD_PACE_PB:   cfg->pace_mode = PACE_PB; restart = false; break;
        case CMD_PACE_AVG:  cfg->pace_mode = PACE_AVG; restart = false; break;
        case CMD_PACE_LAST: cfg->pace_mode = PACE_LAST; restart = false; break;
        case CMD_PACE_60:   cfg->pace_mode = PACE_CUSTOM; cfg->pace_custom_wpm = 60; restart = false; break;
        case CMD_PACE_80:   cfg->pace_mode = PACE_CUSTOM; cfg->pace_custom_wpm = 80; restart = false; break;
        case CMD_PACE_100:  cfg->pace_mode = PACE_CUSTOM; cfg->pace_custom_wpm = 100; restart = false; break;
        case CMD_CURSOR_BAR:   cfg->cursor = CURSOR_BAR; restart = false; break;
        case CMD_CURSOR_BLOCK: cfg->cursor = CURSOR_BLOCK; restart = false; break;
        case CMD_CURSOR_LINE:  cfg->cursor = CURSOR_UNDERLINE; restart = false; break;
        case CMD_TH_SERIKA: snprintf(cfg->theme, sizeof(cfg->theme), "serika"); restart = false; break;
        case CMD_TH_ANSI:   snprintf(cfg->theme, sizeof(cfg->theme), "terminal"); restart = false; break;
        case CMD_TH_TOKYO:  snprintf(cfg->theme, sizeof(cfg->theme), "tokyo-night"); restart = false; break;
        case CMD_TH_CAT:    snprintf(cfg->theme, sizeof(cfg->theme), "catppuccin"); restart = false; break;
        case CMD_TH_GRUV:   snprintf(cfg->theme, sizeof(cfg->theme), "gruvbox"); restart = false; break;
        case CMD_TH_ROSE:   snprintf(cfg->theme, sizeof(cfg->theme), "rose-pine"); restart = false; break;
        case CMD_TH_MONO:   snprintf(cfg->theme, sizeof(cfg->theme), "monochrome"); restart = false; break;
        
        case CMD_WIDTH_48: cfg->max_width = 48; restart = false; break;
        case CMD_WIDTH_58: cfg->max_width = 0; restart = false; break;
        case CMD_WIDTH_72: cfg->max_width = 72; restart = false; break;
        case CMD_WIDTH_90: cfg->max_width = 90; restart = false; break;
        case CMD_HISTORY:
            meta->force_clear = true;
            meta->screen = SCREEN_HISTORY;
            return;
        default:
            meta->screen = SCREEN_TYPING;
            return;
    }

    *t_idx = theme_index(cfg->theme);
    *theme = &THEMES[*t_idx];
    config_save(cfg);
    meta->pace_wpm = resolve_pace_wpm(cfg, meta->mode_key);
    if (restart) start_new_test(meta, cfg, eng, wp);
    else { meta->force_clear = true; meta->screen = SCREEN_TYPING; }
}

static void print_help(void) {
    printf("ttype — minimal Monkeytype-inspired terminal typing trainer\n\n");
    printf("Usage: ttype [options]\n");
    printf("  --mode <time|words|quote|code|weak>\n");
    printf("  --time <15|30|60|120>\n");
    printf("  --words <10|25|50|100>\n");
    printf("  --lang <c|py|js|rs|sh>\n");
    printf("  --file <path>          practice typing your own text file\n");
    printf("  --theme <name>         terminal, serika, tokyo-night, catppuccin, gruvbox, rose-pine, monochrome\n");
    printf("  --tape <off|letter|word>\n");
    printf("  --typed <keep|fade|hide|dots>\n");
    printf("  --pace <off|pb|avg|last|WPM>\n");
    printf("  --width <32-110>       focus column width\n");
    printf("  --punct / --nums       mix punctuation or numbers into word tests\n");
    printf("  --zen                  focus mode (hide timer, WPM, and footer)\n");
    printf("  --strict / --free      toggle stop-on-error vs free-flow\n");
    printf("  --help                 show this help\n");
}

static void parse_args(int argc, char **argv, Config *cfg) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0) {
            print_help();
            exit(0);
        } else if (strcmp(argv[i], "--file") == 0 && i + 1 < argc) {
            cfg->mode = MODE_CUSTOM;
            snprintf(cfg->custom_file, sizeof(cfg->custom_file), "%s", argv[++i]);
        } else if (strcmp(argv[i], "--theme") == 0 && i + 1 < argc) {
            snprintf(cfg->theme, sizeof(cfg->theme), "%s", argv[++i]);
        } else if (strcmp(argv[i], "--strict") == 0) {
            cfg->strict_mode = true;
        } else if (strcmp(argv[i], "--free") == 0) {
            cfg->strict_mode = false;
        } else if (strcmp(argv[i], "--punct") == 0) {
            cfg->punctuation = true;
        } else if (strcmp(argv[i], "--nums") == 0) {
            cfg->numbers = true;
        } else if (strcmp(argv[i], "--zen") == 0) {
            cfg->zen_mode = true;
        } else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
            int w = atoi(argv[++i]);
            if (w >= 32 && w <= 110) cfg->max_width = w;
        } else if (strcmp(argv[i], "--tape") == 0 && i + 1 < argc) {
            const char *v = argv[++i];
            if (strcmp(v, "letter") == 0) cfg->tape_mode = TAPE_LETTER;
            else if (strcmp(v, "word") == 0) cfg->tape_mode = TAPE_WORD;
            else cfg->tape_mode = TAPE_OFF;
        } else if (strcmp(argv[i], "--typed") == 0 && i + 1 < argc) {
            const char *v = argv[++i];
            if (strcmp(v, "fade") == 0) cfg->typed_effect = TYPED_FADE;
            else if (strcmp(v, "hide") == 0) cfg->typed_effect = TYPED_HIDE;
            else if (strcmp(v, "dots") == 0) cfg->typed_effect = TYPED_DOTS;
            else cfg->typed_effect = TYPED_KEEP;
        } else if (strcmp(argv[i], "--pace") == 0 && i + 1 < argc) {
            const char *v = argv[++i];
            if (strcmp(v, "pb") == 0) cfg->pace_mode = PACE_PB;
            else if (strcmp(v, "avg") == 0) cfg->pace_mode = PACE_AVG;
            else if (strcmp(v, "last") == 0) cfg->pace_mode = PACE_LAST;
            else if (strcmp(v, "off") == 0) cfg->pace_mode = PACE_OFF;
            else {
                int w = atoi(v);
                if (w >= 10 && w <= 300) {
                    cfg->pace_mode = PACE_CUSTOM;
                    cfg->pace_custom_wpm = w;
                }
            }
        } else if (strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            const char *m = argv[++i];
            if (strcmp(m, "time") == 0) cfg->mode = MODE_TIME;
            else if (strcmp(m, "words") == 0) cfg->mode = MODE_WORDS;
            else if (strcmp(m, "quote") == 0) cfg->mode = MODE_QUOTE;
            else if (strcmp(m, "code") == 0) cfg->mode = MODE_CODE;
            else if (strcmp(m, "weak") == 0) cfg->mode = MODE_WEAK;
        } else if (strcmp(argv[i], "--time") == 0 && i + 1 < argc) {
            int t = atoi(argv[++i]);
            cfg->mode = MODE_TIME;
            if (t == 15) cfg->time_idx = 0;
            else if (t == 30) cfg->time_idx = 1;
            else if (t == 60) cfg->time_idx = 2;
            else if (t == 120) cfg->time_idx = 3;
        } else if (strcmp(argv[i], "--words") == 0 && i + 1 < argc) {
            int w = atoi(argv[++i]);
            cfg->mode = MODE_WORDS;
            if (w == 10) cfg->words_idx = 0;
            else if (w == 25) cfg->words_idx = 1;
            else if (w == 50) cfg->words_idx = 2;
            else if (w == 100) cfg->words_idx = 3;
        } else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            const char *l = argv[++i];
            cfg->mode = MODE_CODE;
            if (strcmp(l, "c") == 0) cfg->lang_idx = 0;
            else if (strcmp(l, "py") == 0) cfg->lang_idx = 1;
            else if (strcmp(l, "js") == 0) cfg->lang_idx = 2;
            else if (strcmp(l, "rs") == 0) cfg->lang_idx = 3;
            else if (strcmp(l, "sh") == 0) cfg->lang_idx = 4;
        }
    }
}

static void finalize_test(UiMeta *meta, const Config *cfg, const TypingEngine *eng, WeakProfile *wp) {
    weak_save(wp);
    TestMetrics m = engine_metrics(eng, now_ms());
    engine_mode_key(cfg, meta->mode_key, sizeof(meta->mode_key));
    meta->prev_pb = stats_get_pb(meta->mode_key);

    HistoryEntry he;
    memset(&he, 0, sizeof(he));
    he.timestamp = (long)time(NULL);
    snprintf(he.mode_key, sizeof(he.mode_key), "%s", meta->mode_key);
    he.net_wpm = m.net_wpm;
    he.raw_wpm = m.raw_wpm;
    he.accuracy = m.accuracy;
    he.consistency = m.consistency;
    he.elapsed_s = m.elapsed_s;
    he.correct = m.correct;
    he.incorrect = m.incorrect;
    he.extra = m.extra;
    he.missed = m.missed;

    meta->last_weak_count = m.weak_count;
    for (int i = 0; i < m.weak_count && i < 3; i++) {
        snprintf(meta->last_weak_bigrams[i], sizeof(meta->last_weak_bigrams[0]), "%s", m.weak_bigram_raw[i]);
    }
    meta->new_pb = stats_append_and_check_pb(&he);
    if (meta->new_pb) {
        stats_save_ghost(meta->mode_key, eng->pos_samples, eng->sample_count);
    }
    meta->force_clear = true;
    meta->screen = SCREEN_RESULT;
}

int main(int argc, char **argv) {
    Config cfg;
    config_load(&cfg);
    parse_args(argc, argv, &cfg);

    size_t t_idx = theme_index(cfg.theme);
    const Theme *theme = &THEMES[t_idx];

    WeakProfile wp;
    weak_load(&wp);

    TypingEngine eng;
    UiMeta meta;
    memset(&meta, 0, sizeof(meta));
    meta.pal_items = PALETTE_ITEMS;
    meta.pal_count = PALETTE_COUNT;
    start_new_test(&meta, &cfg, &eng, &wp);

    signal(SIGINT, on_sigint);
    signal(SIGTERM, on_sigint);
    signal(SIGWINCH, on_sigwinch);

    tui_enter();
    tui_get_size(&meta.rows, &meta.cols);

    bool dirty = true;
    uint64_t last_render = 0;

    while (g_running) {
        if (g_resized) {
            g_resized = 0;
            tui_get_size(&meta.rows, &meta.cols);
            meta.force_clear = true;
            dirty = true;
        }

        uint64_t t = now_ms();
        if (meta.screen == SCREEN_TYPING && eng.started && !eng.finished) {
            engine_tick(&eng, t);
            if (eng.finished) {
                finalize_test(&meta, &cfg, &eng, &wp);
                dirty = true;
            } else if (t - last_render >= 80) {
                dirty = true;
            }
        }
        if (meta.screen == SCREEN_TYPING && !dirty) {
            if ((eng.flash_word_ms > 0 && t >= eng.flash_word_ms && (t - eng.flash_word_ms) < 220 && last_render < eng.flash_word_ms + 185) ||
                (eng.flash_err_ms > 0 && t >= eng.flash_err_ms && (t - eng.flash_err_ms) < 180 && last_render < eng.flash_err_ms + 145)) {
                dirty = true;
            }
        }

        if (dirty) {
            tui_render(&meta, &cfg, &eng, &wp, theme);
            meta.force_clear = false;
            last_render = t;
            dirty = false;
        }

        struct pollfd pfd = { .fd = STDIN_FILENO, .events = POLLIN };
        int pr = poll(&pfd, 1, 50);
        if (pr <= 0 || !(pfd.revents & POLLIN)) continue;

        char buf[64];
        ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
        if (n <= 0) continue;
        uint64_t kt = now_ms();

        for (ssize_t i = 0; i < n; i++) {
            char c = buf[i];

            if (c == 3 || c == 17) { /* Ctrl+C or Ctrl+Q */
                g_running = 0;
                break;
            }

            if (meta.screen == SCREEN_PALETTE) {
                /* Handle arrow keys ESC [ A / B */
                if (c == 27) {
                    if (i + 2 < n && buf[i + 1] == '[') {
                        int mc = palette_match_count(&meta);
                        if (buf[i + 2] == 'A' && meta.pal_selected > 0) meta.pal_selected--;
                        else if (buf[i + 2] == 'B' && meta.pal_selected + 1 < mc) meta.pal_selected++;
                        i += 2;
                        dirty = true;
                        continue;
                    }
                    meta.force_clear = true;
                    meta.screen = SCREEN_TYPING;
                    dirty = true;
                    continue;
                }
                if (c == 127 || c == 8) {
                    size_t ql = strlen(meta.pal_query);
                    if (ql > 0) meta.pal_query[ql - 1] = '\0';
                    meta.pal_selected = 0;
                    dirty = true;
                } else if (c == '\r' || c == '\n') {
                    int id = palette_selected_id(&meta);
                    if (id >= 0) apply_command(id, &meta, &cfg, &eng, &wp, &t_idx, &theme);
                    else { meta.force_clear = true; meta.screen = SCREEN_TYPING; }
                    dirty = true;
                } else if (c == 14) { /* Ctrl+N down */
                    int mc = palette_match_count(&meta);
                    if (meta.pal_selected + 1 < mc) meta.pal_selected++;
                    dirty = true;
                } else if (c == 16) { /* Ctrl+P up */
                    if (meta.pal_selected > 0) meta.pal_selected--;
                    dirty = true;
                } else if (c >= 32 && c < 127) {
                    size_t ql = strlen(meta.pal_query);
                    if (ql + 1 < sizeof(meta.pal_query)) {
                        meta.pal_query[ql] = c;
                        meta.pal_query[ql + 1] = '\0';
                        meta.pal_selected = 0;
                        dirty = true;
                    }
                }
                continue;
            }

            if (meta.screen == SCREEN_HISTORY) {
                if (c == 'q' || c == 'Q') { g_running = 0; break; }
                if (c == 27 || c == 'h' || c == 'H' || c == '\r' || c == '\n' || c == '\t') {
                    meta.force_clear = true;
                    meta.screen = SCREEN_TYPING;
                    dirty = true;
                }
                continue;
            }

            if (meta.screen == SCREEN_RESULT) {
                if (c == 'q' || c == 'Q') { g_running = 0; break; }
                else if (c == 'h' || c == 'H') { meta.force_clear = true; meta.screen = SCREEN_HISTORY; dirty = true; }
                else if (c == 'w' || c == 'W') {
                    cfg.mode = MODE_WEAK;
                    config_save(&cfg);
                    start_new_test(&meta, &cfg, &eng, &wp);
                    dirty = true;
                } else if (c == 'b' || c == 'B') {
                    unsigned int seed = (unsigned int)(now_ms() ^ (uint64_t)getpid() ^ (uint64_t)time(NULL));
                    engine_generate_bigram_drill(&eng, &cfg, meta.last_weak_bigrams, meta.last_weak_count, seed);
                    meta.pace_wpm = 0.0;
                    meta.ghost_count = 0;
                    meta.screen = SCREEN_TYPING;
                    meta.force_clear = true;
                    dirty = true;
                } else if (c == '\t' || c == '\r' || c == '\n') {
                    start_new_test(&meta, &cfg, &eng, &wp);
                    dirty = true;
                }
                continue;
            }

            /* SCREEN_TYPING */
            if (c == '\t') {
                start_new_test(&meta, &cfg, &eng, &wp);
                dirty = true;
                continue;
            }
            if (c == 27) { /* ESC opens searchable command palette */
                meta.pal_query[0] = '\0';
                meta.pal_selected = 0;
                meta.force_clear = true;
                meta.screen = SCREEN_PALETTE;
                dirty = true;
                continue;
            }
            if (c == 20) { /* Ctrl+T cycle theme */
                t_idx = (t_idx + 1) % THEME_COUNT;
                theme = &THEMES[t_idx];
                snprintf(cfg.theme, sizeof(cfg.theme), "%s", theme->name);
                config_save(&cfg);
                dirty = true;
                continue;
            }
            if (c == 8 && !eng.started) { /* Ctrl+H history */
                meta.force_clear = true;
                meta.screen = SCREEN_HISTORY;
                dirty = true;
                continue;
            }

            if (engine_handle_key(&eng, c, kt, &wp)) {
                meta.notice[0] = '\0';
                dirty = true;
                if (eng.finished) {
                    finalize_test(&meta, &cfg, &eng, &wp);
                }
            }
        }
    }

    weak_save(&wp);
    tui_leave();
    return 0;
}
