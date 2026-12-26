#ifndef TTYPE_ENGINE_H
#define TTYPE_ENGINE_H

#include "config.h"
#include "stats.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_TEXT_LEN 4096
#define MAX_WPM_SAMPLES 180
#define MAX_BIGRAMS 256

typedef enum {
    CHAR_PENDING = 0,
    CHAR_CORRECT,
    CHAR_WRONG
} CharState;

typedef struct {
    char pair[3];
    uint32_t total_ms;
    uint32_t count;
    uint32_t errors;
} BigramStat;

typedef struct {
    char text[MAX_TEXT_LEN];
    size_t text_len;
    CharState state[MAX_TEXT_LEN];
    char typed[MAX_TEXT_LEN];
    size_t pos;

    bool strict_mode;
    bool strict_locked;
    char strict_err_char;

    int time_limit_s;      /* >0 for MODE_TIME */
    uint64_t start_ms;
    uint64_t last_key_ms;
    uint64_t end_ms;
    bool started;
    bool finished;

    uint32_t total_keys;
    uint32_t correct_keys;
    uint32_t error_keys;

    /* Per-second cumulative WPM + momentary raw WPM curves */
    double wpm_samples[MAX_WPM_SAMPLES];
    double raw_samples[MAX_WPM_SAMPLES];
    uint16_t pos_samples[MAX_WPM_SAMPLES];
    uint32_t last_sample_keys;
    int sample_count;
    int last_sample_sec;

    /* Subtle visual flash timers */
    uint64_t flash_word_ms;
    size_t flash_word_start;
    size_t flash_word_end;
    uint64_t flash_err_ms;

    BigramStat bigrams[MAX_BIGRAMS];
    size_t bigram_count;
} TypingEngine;

typedef struct {
    double net_wpm;
    double raw_wpm;
    double accuracy;
    double consistency;
    double elapsed_s;
    double remaining_s;
    int correct;
    int incorrect;
    int extra;
    int missed;
    char weak_bigrams[3][8];
    char weak_bigram_raw[3][3];
    int weak_count;
} TestMetrics;

uint64_t now_ms(void);
void engine_mode_key(const Config *cfg, char *out, size_t n);
void engine_generate(TypingEngine *e, const Config *cfg, const WeakProfile *wp, unsigned int seed);
void engine_generate_bigram_drill(TypingEngine *e, const Config *cfg, const char bigrams[3][3], int bigram_count, unsigned int seed);
void engine_tick(TypingEngine *e, uint64_t ts_ms);
bool engine_handle_key(TypingEngine *e, char ch, uint64_t ts_ms, WeakProfile *wp);
void engine_delete_word(TypingEngine *e);
TestMetrics engine_metrics(const TypingEngine *e, uint64_t current_ms);

#endif
