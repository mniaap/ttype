#define _POSIX_C_SOURCE 200809L

#include "engine.h"
#include "words.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const int TIME_OPTIONS[4] = { 15, 30, 60, 120 };
static const int WORD_OPTIONS[4] = { 10, 25, 50, 100 };
static const char *const LANG_NAMES[5] = { "c", "py", "js", "rs", "sh" };

uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

void engine_mode_key(const Config *cfg, char *out, size_t n) {
    switch (cfg->mode) {
        case MODE_TIME:   snprintf(out, n, "time:%d", TIME_OPTIONS[cfg->time_idx]); break;
        case MODE_WORDS:  snprintf(out, n, "words:%d", WORD_OPTIONS[cfg->words_idx]); break;
        case MODE_QUOTE:  snprintf(out, n, "quote"); break;
        case MODE_CODE:   snprintf(out, n, "code:%s", LANG_NAMES[cfg->lang_idx]); break;
        case MODE_WEAK:   snprintf(out, n, "weak"); break;
        case MODE_CUSTOM: snprintf(out, n, "custom"); break;
    }
}

static void append_str(char *out, size_t out_size, size_t *used, const char *s) {
    size_t len = strlen(s);
    if (*used + len + 1 >= out_size) return;
    memcpy(out + *used, s, len);
    *used += len;
    out[*used] = '\0';
}

static void generate_word_stream(char *out, size_t out_size, size_t count,
                                 bool punct, bool nums, unsigned int *s) {
    size_t used = 0;
    out[0] = '\0';
    bool cap_next = punct;
    const char *punct_marks[] = { ",", ".", ".", ";", "?", "!" };

    for (size_t i = 0; i < count; i++) {
        if (i > 0) append_str(out, out_size, &used, " ");

        if (nums && (rand_r(s) % 10 == 0)) {
            char nb[16];
            snprintf(nb, sizeof(nb), "%d", rand_r(s) % 1000);
            append_str(out, out_size, &used, nb);
            continue;
        }

        char word[64];
        snprintf(word, sizeof(word), "%s", COMMON_WORDS[rand_r(s) % COMMON_WORDS_COUNT]);
        if (cap_next && isalpha((unsigned char)word[0])) {
            word[0] = (char)toupper((unsigned char)word[0]);
            cap_next = false;
        }
        append_str(out, out_size, &used, word);

        if (punct && i + 1 < count && (rand_r(s) % 6 == 0)) {
            const char *pm = punct_marks[rand_r(s) % 6];
            append_str(out, out_size, &used, pm);
            if (pm[0] == '.' || pm[0] == '?' || pm[0] == '!') cap_next = true;
        }
    }
    if (punct && used > 0 && out[used - 1] != '.' && out[used - 1] != '?' && out[used - 1] != '!') {
        append_str(out, out_size, &used, ".");
    }
}

static void generate_weak_drill(char *out, size_t out_size, const WeakProfile *wp, unsigned int *s) {
    char weak_chars[8];
    size_t wc = weak_top_chars(wp, weak_chars, 5);
    if (wc == 0) {
        generate_word_stream(out, out_size, 30, false, false, s);
        return;
    }

    const char *matches[COMMON_WORDS_COUNT];
    size_t mc = 0;
    for (size_t i = 0; i < COMMON_WORDS_COUNT; i++) {
        for (size_t j = 0; j < wc; j++) {
            if (strchr(COMMON_WORDS[i], weak_chars[j]) != NULL) {
                matches[mc++] = COMMON_WORDS[i];
                break;
            }
        }
    }
    if (mc < 5) {
        generate_word_stream(out, out_size, 30, false, false, s);
        return;
    }

    size_t used = 0;
    out[0] = '\0';
    for (size_t i = 0; i < 30; i++) {
        if (i > 0) append_str(out, out_size, &used, " ");
        append_str(out, out_size, &used, matches[rand_r(s) % mc]);
    }
}


void engine_generate_bigram_drill(TypingEngine *e, const Config *cfg,
                                  const char bigrams[3][3], int bigram_count, unsigned int seed) {
    memset(e, 0, sizeof(*e));
    e->strict_mode = cfg->strict_mode;
    unsigned int s = seed ? seed : (unsigned int)time(NULL);

    if (bigram_count <= 0) {
        generate_word_stream(e->text, sizeof(e->text), 25, false, false, &s);
        e->text_len = strlen(e->text);
        return;
    }

    const char *matches[COMMON_WORDS_COUNT];
    size_t mc = 0;
    for (size_t i = 0; i < COMMON_WORDS_COUNT; i++) {
        for (int b = 0; b < bigram_count; b++) {
            if (bigrams[b][0] && bigrams[b][1] && strstr(COMMON_WORDS[i], bigrams[b]) != NULL) {
                matches[mc++] = COMMON_WORDS[i];
                break;
            }
        }
    }

    if (mc < 3) {
        generate_word_stream(e->text, sizeof(e->text), 25, false, false, &s);
        e->text_len = strlen(e->text);
        return;
    }

    size_t used = 0;
    e->text[0] = '\0';
    for (size_t i = 0; i < 25; i++) {
        if (i > 0) append_str(e->text, sizeof(e->text), &used, " ");
        append_str(e->text, sizeof(e->text), &used, matches[rand_r(&s) % mc]);
    }
    e->text_len = strlen(e->text);
}

static bool load_custom_file(const char *path, char *out, size_t out_size) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    size_t n = fread(out, 1, out_size - 1, f);
    fclose(f);
    /* Normalize whitespace/newlines lightly */
    size_t w = 0;
    bool prev_nl = false;
    for (size_t i = 0; i < n && w + 1 < out_size; i++) {
        char c = out[i];
        if (c == '\r') continue;
        if (c == '\n') {
            if (!prev_nl && w > 0) out[w++] = '\n';
            prev_nl = true;
        } else if (c >= 32 && c < 127) {
            out[w++] = c;
            prev_nl = false;
        }
    }
    while (w > 0 && (out[w - 1] == ' ' || out[w - 1] == '\n')) w--;
    out[w] = '\0';
    return w > 0;
}

void engine_generate(TypingEngine *e, const Config *cfg, const WeakProfile *wp, unsigned int seed) {
    memset(e, 0, sizeof(*e));
    e->strict_mode = cfg->strict_mode;
    unsigned int s = seed ? seed : (unsigned int)time(NULL);

    switch (cfg->mode) {
        case MODE_TIME: {
            e->time_limit_s = TIME_OPTIONS[cfg->time_idx];
            size_t count = (size_t)(e->time_limit_s * 3);
            if (count > 260) count = 260;
            generate_word_stream(e->text, sizeof(e->text), count, cfg->punctuation, cfg->numbers, &s);
            break;
        }
        case MODE_WORDS:
            generate_word_stream(e->text, sizeof(e->text), (size_t)WORD_OPTIONS[cfg->words_idx],
                                 cfg->punctuation, cfg->numbers, &s);
            break;
        case MODE_QUOTE:
            snprintf(e->text, sizeof(e->text), "%s", QUOTES[rand_r(&s) % QUOTES_COUNT]);
            break;
        case MODE_CODE: {
            const char *snip = NULL;
            switch (cfg->lang_idx) {
                case 0: snip = CODE_C[rand_r(&s) % (sizeof(CODE_C) / sizeof(CODE_C[0]))]; break;
                case 1: snip = CODE_PY[rand_r(&s) % (sizeof(CODE_PY) / sizeof(CODE_PY[0]))]; break;
                case 2: snip = CODE_JS[rand_r(&s) % (sizeof(CODE_JS) / sizeof(CODE_JS[0]))]; break;
                case 3: snip = CODE_RS[rand_r(&s) % (sizeof(CODE_RS) / sizeof(CODE_RS[0]))]; break;
                default: snip = CODE_SH[rand_r(&s) % (sizeof(CODE_SH) / sizeof(CODE_SH[0]))]; break;
            }
            snprintf(e->text, sizeof(e->text), "%s", snip);
            break;
        }
        case MODE_WEAK:
            generate_weak_drill(e->text, sizeof(e->text), wp, &s);
            break;
        case MODE_CUSTOM:
            if (!load_custom_file(cfg->custom_file, e->text, sizeof(e->text))) {
                snprintf(e->text, sizeof(e->text), "%s",
                         "Could not read custom file. Pass --file path/to/file.txt or switch mode.");
            }
            break;
    }
    e->text_len = strlen(e->text);
}

static void record_bigram(TypingEngine *e, char a, char b, uint32_t dt_ms, bool is_err) {
    if (a == '\n' || b == '\n' || a == ' ' || b == ' ' || a == '\0' || b == '\0') return;
    for (size_t i = 0; i < e->bigram_count; i++) {
        if (e->bigrams[i].pair[0] == a && e->bigrams[i].pair[1] == b) {
            e->bigrams[i].total_ms += dt_ms;
            e->bigrams[i].count++;
            if (is_err) e->bigrams[i].errors++;
            return;
        }
    }
    if (e->bigram_count < MAX_BIGRAMS) {
        BigramStat *bs = &e->bigrams[e->bigram_count++];
        bs->pair[0] = a;
        bs->pair[1] = b;
        bs->pair[2] = '\0';
        bs->total_ms = dt_ms;
        bs->count = 1;
        bs->errors = is_err ? 1 : 0;
    }
}

void engine_tick(TypingEngine *e, uint64_t ts_ms) {
    if (!e->started || e->finished) return;
    uint64_t elapsed_ms = (ts_ms > e->start_ms) ? (ts_ms - e->start_ms) : 0;
    int sec = (int)(elapsed_ms / 1000ULL);

    if (sec > e->last_sample_sec && e->sample_count < MAX_WPM_SAMPLES) {
        int dt_sec = sec - e->last_sample_sec;
        e->last_sample_sec = sec;
        TestMetrics m = engine_metrics(e, ts_ms);
        uint32_t delta_keys = e->total_keys - e->last_sample_keys;
        e->last_sample_keys = e->total_keys;
        double momentary_raw = dt_sec > 0 ? ((double)delta_keys / 5.0) / ((double)dt_sec / 60.0) : m.raw_wpm;
        e->wpm_samples[e->sample_count] = m.net_wpm;
        e->raw_samples[e->sample_count] = momentary_raw;
        e->pos_samples[e->sample_count] = (uint16_t)(e->pos > 65535 ? 65535 : e->pos);
        e->sample_count++;
    }

    if (e->time_limit_s > 0 && elapsed_ms >= (uint64_t)e->time_limit_s * 1000ULL) {
        e->finished = true;
        e->end_ms = e->start_ms + (uint64_t)e->time_limit_s * 1000ULL;
    }
}

void engine_delete_word(TypingEngine *e) {
    if (e->finished) return;
    if (e->strict_mode && e->strict_locked) {
        e->strict_locked = false;
        e->strict_err_char = '\0';
        return;
    }
    if (e->pos == 0) return;
    while (e->pos > 0 && e->text[e->pos - 1] == ' ') {
        e->pos--;
        e->state[e->pos] = CHAR_PENDING;
        e->typed[e->pos] = '\0';
    }
    while (e->pos > 0 && e->text[e->pos - 1] != ' ' && e->text[e->pos - 1] != '\n') {
        e->pos--;
        e->state[e->pos] = CHAR_PENDING;
        e->typed[e->pos] = '\0';
    }
}

bool engine_handle_key(TypingEngine *e, char ch, uint64_t ts_ms, WeakProfile *wp) {
    if (e->finished || e->text_len == 0) return false;

    if (ch == 127 || ch == 8) { /* Backspace */
        if (e->strict_mode && e->strict_locked) {
            e->strict_locked = false;
            e->strict_err_char = '\0';
            return true;
        }
        if (e->pos > 0) {
            e->pos--;
            e->state[e->pos] = CHAR_PENDING;
            e->typed[e->pos] = '\0';
            return true;
        }
        return false;
    }

    if (ch == 23) { /* Ctrl+W delete word */
        engine_delete_word(e);
        return true;
    }

    if (ch == '\r') ch = '\n';
    if (ch < 32 && ch != '\n' && ch != '\t') return false;

    if (!e->started) {
        e->started = true;
        e->start_ms = ts_ms;
        e->last_key_ms = ts_ms;
        e->last_sample_sec = 0;
    }

    uint32_t dt = (ts_ms >= e->last_key_ms) ? (uint32_t)(ts_ms - e->last_key_ms) : 0;
    e->last_key_ms = ts_ms;
    e->total_keys++;

    char expected = e->text[e->pos];
    if (e->strict_mode) {
        if (e->strict_locked) {
            e->error_keys++;
            e->strict_err_char = ch;
            if (wp) weak_record_error(wp, expected);
            return true;
        }
        if (ch == expected) {
            e->correct_keys++;
            e->state[e->pos] = CHAR_CORRECT;
            e->typed[e->pos] = ch;
            if (e->pos > 0) record_bigram(e, e->text[e->pos - 1], expected, dt, false);
            if ((expected == ' ' || expected == '\n') && e->pos > 0) {
                size_t ws = e->pos;
                while (ws > 0 && e->text[ws - 1] != ' ' && e->text[ws - 1] != '\n') ws--;
                e->flash_word_start = ws;
                e->flash_word_end = e->pos;
                e->flash_word_ms = ts_ms;
            }
            e->pos++;
        } else {
            e->error_keys++;
            e->strict_locked = true;
            e->strict_err_char = ch;
            e->flash_err_ms = ts_ms;
            if (wp) weak_record_error(wp, expected);
            if (e->pos > 0) record_bigram(e, e->text[e->pos - 1], expected, dt, true);
            return true;
        }
    } else {
        /* Free-flow Monkeytype style */
        e->typed[e->pos] = ch;
        if (ch == expected) {
            e->correct_keys++;
            e->state[e->pos] = CHAR_CORRECT;
            if (e->pos > 0) record_bigram(e, e->text[e->pos - 1], expected, dt, false);
            if ((expected == ' ' || expected == '\n') && e->pos > 0) {
                size_t ws = e->pos;
                while (ws > 0 && e->text[ws - 1] != ' ' && e->text[ws - 1] != '\n') ws--;
                e->flash_word_start = ws;
                e->flash_word_end = e->pos;
                e->flash_word_ms = ts_ms;
            }
        } else {
            e->error_keys++;
            e->state[e->pos] = CHAR_WRONG;
            e->flash_err_ms = ts_ms;
            if (wp) weak_record_error(wp, expected);
            if (e->pos > 0) record_bigram(e, e->text[e->pos - 1], expected, dt, true);
        }
        e->pos++;
    }

    if (e->pos >= e->text_len) {
        e->finished = true;
        e->end_ms = ts_ms;
        if (e->sample_count < MAX_WPM_SAMPLES) {
            TestMetrics m = engine_metrics(e, ts_ms);
            e->wpm_samples[e->sample_count] = m.net_wpm;
            e->raw_samples[e->sample_count] = m.raw_wpm;
            e->pos_samples[e->sample_count] = (uint16_t)(e->pos > 65535 ? 65535 : e->pos);
            e->sample_count++;
        }
    }
    return true;
}

static double bigram_score(const BigramStat *bs) {
    double avg = bs->count ? ((double)bs->total_ms / (double)bs->count) : 0.0;
    return avg + (double)bs->errors * 250.0;
}

TestMetrics engine_metrics(const TypingEngine *e, uint64_t current_ms) {
    TestMetrics m;
    memset(&m, 0, sizeof(m));

    if (!e->started) {
        m.accuracy = 100.0;
        m.consistency = 100.0;
        m.remaining_s = (double)e->time_limit_s;
        return m;
    }

    uint64_t end_t = e->finished ? e->end_ms : current_ms;
    uint64_t elapsed_ms = (end_t > e->start_ms) ? (end_t - e->start_ms) : 1;
    m.elapsed_s = (double)elapsed_ms / 1000.0;
    if (e->time_limit_s > 0) {
        m.remaining_s = (double)e->time_limit_s - m.elapsed_s;
        if (m.remaining_s < 0.0) m.remaining_s = 0.0;
    }

    for (size_t i = 0; i < e->pos; i++) {
        if (e->state[i] == CHAR_CORRECT) m.correct++;
        else if (e->state[i] == CHAR_WRONG) m.incorrect++;
    }
    if (!e->finished) m.missed = 0;
    else if (e->time_limit_s == 0 && e->pos < e->text_len) m.missed = (int)(e->text_len - e->pos);

    double minutes = m.elapsed_s / 60.0;
    m.raw_wpm = minutes > 0.0 ? ((double)e->total_keys / 5.0) / minutes : 0.0;
    m.net_wpm = minutes > 0.0 ? ((double)m.correct / 5.0) / minutes : 0.0;
    m.accuracy = e->total_keys > 0 ? ((double)e->correct_keys / (double)e->total_keys) * 100.0 : 100.0;

    if (e->sample_count >= 2) {
        double sum = 0.0;
        for (int i = 0; i < e->sample_count; i++) sum += e->wpm_samples[i];
        double mean = sum / (double)e->sample_count;
        double var = 0.0;
        for (int i = 0; i < e->sample_count; i++) {
            double d = e->wpm_samples[i] - mean;
            var += d * d;
        }
        double sd = sqrt(var / (double)e->sample_count);
        double cv = mean > 0.0 ? (sd / mean) : 0.0;
        m.consistency = 100.0 - cv * 100.0;
        if (m.consistency < 0.0) m.consistency = 0.0;
        if (m.consistency > 100.0) m.consistency = 100.0;
    } else {
        m.consistency = 100.0;
    }

    bool used[MAX_BIGRAMS] = {false};
    for (int k = 0; k < 3 && (size_t)k < e->bigram_count; k++) {
        int best = -1;
        double best_sc = -1.0;
        for (size_t i = 0; i < e->bigram_count; i++) {
            if (used[i]) continue;
            double sc = bigram_score(&e->bigrams[i]);
            if (sc > best_sc) {
                best_sc = sc;
                best = (int)i;
            }
        }
        if (best >= 0) {
            used[best] = true;
            snprintf(m.weak_bigrams[m.weak_count], sizeof(m.weak_bigrams[0]),
                     "\"%s\"", e->bigrams[best].pair);
            snprintf(m.weak_bigram_raw[m.weak_count], sizeof(m.weak_bigram_raw[0]),
                     "%s", e->bigrams[best].pair);
            m.weak_count++;
        }
    }

    return m;
}
