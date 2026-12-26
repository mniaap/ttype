#define _POSIX_C_SOURCE 200809L

#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

void mkdir_p(const char *path) {
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0700);
            *p = '/';
        }
    }
    mkdir(tmp, 0700);
}

static void get_config_dir(char *out, size_t n) {
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    if (xdg && xdg[0] != '\0') snprintf(out, n, "%s/ttype", xdg);
    else if (home && home[0] != '\0') snprintf(out, n, "%s/.config/ttype", home);
    else snprintf(out, n, ".ttype");
}

void get_data_dir(char *out, size_t n) {
    const char *xdg = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    if (xdg && xdg[0] != '\0') snprintf(out, n, "%s/ttype", xdg);
    else if (home && home[0] != '\0') snprintf(out, n, "%s/.local/share/ttype", home);
    else snprintf(out, n, ".ttype");
}

void config_defaults(Config *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    snprintf(cfg->theme, sizeof(cfg->theme), "%s", "terminal");
    cfg->mode = MODE_TIME;
    cfg->time_idx = 1;       /* 30s */
    cfg->words_idx = 1;      /* 25w */
    cfg->lang_idx = 0;       /* c */
    cfg->cursor = CURSOR_BAR;
    cfg->typed_effect = TYPED_KEEP;
    cfg->pace_mode = PACE_OFF;
    cfg->pace_custom_wpm = 60;
    cfg->tape_mode = TAPE_OFF;
    cfg->max_width = 0;
    cfg->strict_mode = false;
    cfg->punctuation = false;
    cfg->numbers = false;
    cfg->zen_mode = false;
}

static void trim(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    char *start = s;
    while (*start == ' ' || *start == '\t') start++;
    if (start != s) memmove(s, start, strlen(start) + 1);
}

void config_load(Config *cfg) {
    config_defaults(cfg);
    char dir[512], path[600];
    get_config_dir(dir, sizeof(dir));
    snprintf(path, sizeof(path), "%s/config.conf", dir);

    FILE *f = fopen(path, "r");
    if (!f) return;

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = line, *v = eq + 1;
        trim(k);
        trim(v);
        if (strcmp(k, "theme") == 0 && v[0]) snprintf(cfg->theme, sizeof(cfg->theme), "%s", v);
        else if (strcmp(k, "mode") == 0) {
            int m = atoi(v);
            if (m >= MODE_TIME && m <= MODE_WEAK) cfg->mode = (TestMode)m;
        } else if (strcmp(k, "time_idx") == 0) {
            int x = atoi(v);
            if (x >= 0 && x <= 3) cfg->time_idx = x;
        } else if (strcmp(k, "words_idx") == 0) {
            int x = atoi(v);
            if (x >= 0 && x <= 3) cfg->words_idx = x;
        } else if (strcmp(k, "lang_idx") == 0) {
            int x = atoi(v);
            if (x >= 0 && x <= 4) cfg->lang_idx = x;
        } else if (strcmp(k, "cursor") == 0) {
            int x = atoi(v);
            if (x >= 0 && x <= 2) cfg->cursor = (CursorStyle)x;
        } else if (strcmp(k, "typed_effect") == 0) {
            int x = atoi(v);
            if (x >= 0 && x <= 3) cfg->typed_effect = (TypedEffect)x;
        } else if (strcmp(k, "pace_mode") == 0) {
            int x = atoi(v);
            if (x >= 0 && x <= 4) cfg->pace_mode = (PaceMode)x;
        } else if (strcmp(k, "pace_custom_wpm") == 0) {
            int x = atoi(v);
            if (x >= 10 && x <= 300) cfg->pace_custom_wpm = x;
        } else if (strcmp(k, "tape_mode") == 0) {
            int x = atoi(v);
            if (x >= 0 && x <= 2) cfg->tape_mode = (TapeMode)x;
        } else if (strcmp(k, "max_width") == 0) {
            int x = atoi(v);
            if (x == 0 || (x >= 32 && x <= 120)) cfg->max_width = x;
        } else if (strcmp(k, "strict") == 0) {
            cfg->strict_mode = (strcmp(v, "1") == 0 || strcmp(v, "true") == 0);
        } else if (strcmp(k, "punctuation") == 0) {
            cfg->punctuation = (strcmp(v, "1") == 0 || strcmp(v, "true") == 0);
        } else if (strcmp(k, "numbers") == 0) {
            cfg->numbers = (strcmp(v, "1") == 0 || strcmp(v, "true") == 0);
        } else if (strcmp(k, "zen_mode") == 0) {
            cfg->zen_mode = (strcmp(v, "1") == 0 || strcmp(v, "true") == 0);
        }
    }
    fclose(f);
}

void config_save(const Config *cfg) {
    char dir[512], path[600];
    get_config_dir(dir, sizeof(dir));
    mkdir_p(dir);
    snprintf(path, sizeof(path), "%s/config.conf", dir);

    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "# ttype configuration\n");
    fprintf(f, "theme=%s\n", cfg->theme);
    fprintf(f, "mode=%d\n", (int)cfg->mode);
    fprintf(f, "time_idx=%d\n", cfg->time_idx);
    fprintf(f, "words_idx=%d\n", cfg->words_idx);
    fprintf(f, "lang_idx=%d\n", cfg->lang_idx);
    fprintf(f, "cursor=%d\n", (int)cfg->cursor);
    fprintf(f, "typed_effect=%d\n", (int)cfg->typed_effect);
    fprintf(f, "pace_mode=%d\n", (int)cfg->pace_mode);
    fprintf(f, "pace_custom_wpm=%d\n", cfg->pace_custom_wpm);
    fprintf(f, "tape_mode=%d\n", (int)cfg->tape_mode);
    fprintf(f, "max_width=%d\n", cfg->max_width);
    fprintf(f, "strict=%s\n", cfg->strict_mode ? "true" : "false");
    fprintf(f, "punctuation=%s\n", cfg->punctuation ? "true" : "false");
    fprintf(f, "numbers=%s\n", cfg->numbers ? "true" : "false");
    fprintf(f, "zen_mode=%s\n", cfg->zen_mode ? "true" : "false");
    fclose(f);
}
