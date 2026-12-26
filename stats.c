#define _POSIX_C_SOURCE 200809L

#include "stats.h"
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void history_path(char *out, size_t n) {
    char dir[512];
    get_data_dir(dir, sizeof(dir));
    mkdir_p(dir);
    snprintf(out, n, "%s/history.csv", dir);
}

static void weak_path(char *out, size_t n) {
    char dir[512];
    get_data_dir(dir, sizeof(dir));
    mkdir_p(dir);
    snprintf(out, n, "%s/weak.dat", dir);
}

double stats_get_pb(const char *mode_key) {
    char path[600];
    history_path(path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return 0.0;

    double best = 0.0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        long ts = 0;
        char key[24] = {0};
        double net = 0, raw = 0, acc = 0, con = 0, el = 0;
        int cor = 0, inc = 0, ext = 0, mis = 0;
        if (sscanf(line, "%ld,%23[^,],%lf,%lf,%lf,%lf,%lf,%d,%d,%d,%d",
                   &ts, key, &net, &raw, &acc, &con, &el, &cor, &inc, &ext, &mis) >= 5) {
            if (strcmp(key, mode_key) == 0 && net > best) best = net;
        }
    }
    fclose(f);
    return best;
}

double stats_get_avg_last(const char *mode_key, size_t n) {
    HistoryEntry rec[MAX_HISTORY];
    size_t count = stats_load_recent(rec, MAX_HISTORY);
    double sum = 0.0;
    size_t matched = 0;
    for (size_t i = count; i > 0 && matched < n; i--) {
        if (strcmp(rec[i - 1].mode_key, mode_key) == 0) {
            sum += rec[i - 1].net_wpm;
            matched++;
        }
    }
    return matched > 0 ? (sum / (double)matched) : 0.0;
}

double stats_get_last(const char *mode_key) {
    HistoryEntry rec[MAX_HISTORY];
    size_t count = stats_load_recent(rec, MAX_HISTORY);
    for (size_t i = count; i > 0; i--) {
        if (strcmp(rec[i - 1].mode_key, mode_key) == 0) {
            return rec[i - 1].net_wpm;
        }
    }
    return 0.0;
}

bool stats_append_and_check_pb(const HistoryEntry *e) {
    double prev_pb = stats_get_pb(e->mode_key);
    bool is_pb = (e->net_wpm > prev_pb && e->net_wpm > 0.0);

    char path[600];
    history_path(path, sizeof(path));
    bool need_header = false;
    FILE *check = fopen(path, "r");
    if (!check) need_header = true;
    else fclose(check);

    FILE *f = fopen(path, "a");
    if (!f) return is_pb;
    if (need_header) {
        fprintf(f, "#ts,mode,net_wpm,raw_wpm,acc,consistency,elapsed_s,correct,incorrect,extra,missed\n");
    }
    fprintf(f, "%ld,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%d\n",
            e->timestamp, e->mode_key, e->net_wpm, e->raw_wpm,
            e->accuracy, e->consistency, e->elapsed_s,
            e->correct, e->incorrect, e->extra, e->missed);
    fclose(f);
    return is_pb;
}

size_t stats_load_recent(HistoryEntry *out, size_t max_out) {
    char path[600];
    history_path(path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return 0;

    HistoryEntry all[MAX_HISTORY];
    size_t count = 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        HistoryEntry e;
        memset(&e, 0, sizeof(e));
        if (sscanf(line, "%ld,%23[^,],%lf,%lf,%lf,%lf,%lf,%d,%d,%d,%d",
                   &e.timestamp, e.mode_key, &e.net_wpm, &e.raw_wpm,
                   &e.accuracy, &e.consistency, &e.elapsed_s,
                   &e.correct, &e.incorrect, &e.extra, &e.missed) >= 5) {
            if (count < MAX_HISTORY) {
                all[count++] = e;
            } else {
                memmove(all, all + 1, sizeof(HistoryEntry) * (MAX_HISTORY - 1));
                all[MAX_HISTORY - 1] = e;
            }
        }
    }
    fclose(f);

    size_t n = count < max_out ? count : max_out;
    size_t start = count - n;
    for (size_t i = 0; i < n; i++) out[i] = all[start + i];
    return n;
}

size_t stats_load_pbs(PbEntry *out, size_t max_out) {
    char path[600];
    history_path(path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return 0;

    size_t count = 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        long ts = 0;
        char key[24] = {0};
        double net = 0, raw = 0, acc = 0;
        if (sscanf(line, "%ld,%23[^,],%lf,%lf,%lf", &ts, key, &net, &raw, &acc) >= 5) {
            bool found = false;
            for (size_t i = 0; i < count; i++) {
                if (strcmp(out[i].mode_key, key) == 0) {
                    if (net > out[i].best_wpm) {
                        out[i].best_wpm = net;
                        out[i].acc = acc;
                    }
                    found = true;
                    break;
                }
            }
            if (!found && count < max_out) {
                snprintf(out[count].mode_key, sizeof(out[count].mode_key), "%s", key);
                out[count].best_wpm = net;
                out[count].acc = acc;
                count++;
            }
        }
    }
    fclose(f);
    return count;
}

void weak_load(WeakProfile *wp) {
    memset(wp, 0, sizeof(*wp));
    char path[600];
    weak_path(path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return;
    int ch = 0;
    unsigned int cnt = 0;
    while (fscanf(f, "%d %u", &ch, &cnt) == 2) {
        if (ch >= 33 && ch < 127) wp->char_errors[ch] = cnt;
    }
    fclose(f);
}

void weak_save(const WeakProfile *wp) {
    char path[600];
    weak_path(path, sizeof(path));
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int ch = 33; ch < 127; ch++) {
        if (wp->char_errors[ch] > 0) {
            fprintf(f, "%d %u\n", ch, wp->char_errors[ch]);
        }
    }
    fclose(f);
}

void weak_record_error(WeakProfile *wp, char expected_ch) {
    unsigned char uc = (unsigned char)expected_ch;
    if (uc >= 33 && uc < 127) wp->char_errors[uc]++;
}

size_t weak_top_chars(const WeakProfile *wp, char *out, size_t max_out) {
    bool used[128] = {false};
    size_t n = 0;
    while (n < max_out) {
        int best = -1;
        uint32_t best_cnt = 0;
        for (int c = 33; c < 127; c++) {
            if (used[c]) continue;
            if (wp->char_errors[c] > best_cnt) {
                best_cnt = wp->char_errors[c];
                best = c;
            }
        }
        if (best < 0) break;
        used[best] = true;
        out[n++] = (char)best;
    }
    return n;
}

static void ghost_path(char *out, size_t n) {
    char dir[512];
    get_data_dir(dir, sizeof(dir));
    mkdir_p(dir);
    snprintf(out, n, "%s/ghosts.csv", dir);
}

void stats_save_ghost(const char *mode_key, const uint16_t *pos_samples, int count) {
    if (!mode_key || !mode_key[0] || !pos_samples || count < 2) return;
    if (count > MAX_GHOST_SAMPLES) count = MAX_GHOST_SAMPLES;

    char path[600], tmp_path[620];
    ghost_path(path, sizeof(path));
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);

    FILE *fin = fopen(path, "r");
    FILE *fout = fopen(tmp_path, "w");
    if (!fout) {
        if (fin) fclose(fin);
        return;
    }

    size_t klen = strlen(mode_key);
    if (fin) {
        char line[2048];
        while (fgets(line, sizeof(line), fin)) {
            if (strncmp(line, mode_key, klen) == 0 && line[klen] == ',') continue;
            fputs(line, fout);
        }
        fclose(fin);
    }

    fprintf(fout, "%s", mode_key);
    for (int i = 0; i < count; i++) {
        fprintf(fout, ",%u", (unsigned int)pos_samples[i]);
    }
    fputc('\n', fout);
    fclose(fout);
    rename(tmp_path, path);
}

int stats_load_ghost(const char *mode_key, uint16_t *pos_out, int max_out) {
    if (!mode_key || !mode_key[0] || !pos_out || max_out <= 0) return 0;
    char path[600];
    ghost_path(path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return 0;

    size_t klen = strlen(mode_key);
    char line[2048];
    int count = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, mode_key, klen) != 0 || line[klen] != ',') continue;
        char *p = line + klen + 1;
        while (*p && count < max_out) {
            char *end = NULL;
            unsigned long v = strtoul(p, &end, 10);
            if (end == p) break;
            pos_out[count++] = (uint16_t)(v > 65535UL ? 65535UL : v);
            p = end;
            if (*p == ',') p++;
            else break;
        }
        break;
    }
    fclose(f);
    return count;
}
