#ifndef TTYPE_STATS_H
#define TTYPE_STATS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_HISTORY 128
#define MAX_PB_MODES 24
#define MAX_GHOST_SAMPLES 180

typedef struct {
    long timestamp;
    char mode_key[24];
    double net_wpm;
    double raw_wpm;
    double accuracy;
    double consistency;
    double elapsed_s;
    int correct;
    int incorrect;
    int extra;
    int missed;
} HistoryEntry;

typedef struct {
    char mode_key[24];
    double best_wpm;
    double acc;
} PbEntry;

typedef struct {
    uint32_t char_errors[128];
} WeakProfile;

bool stats_append_and_check_pb(const HistoryEntry *entry);
double stats_get_pb(const char *mode_key);
double stats_get_avg_last(const char *mode_key, size_t n);
double stats_get_last(const char *mode_key);
size_t stats_load_recent(HistoryEntry *out, size_t max_out);
size_t stats_load_pbs(PbEntry *out, size_t max_out);
void stats_save_ghost(const char *mode_key, const uint16_t *pos_samples, int count);
int stats_load_ghost(const char *mode_key, uint16_t *pos_out, int max_out);

void weak_load(WeakProfile *wp);
void weak_save(const WeakProfile *wp);
void weak_record_error(WeakProfile *wp, char expected_ch);
size_t weak_top_chars(const WeakProfile *wp, char *out, size_t max_out);

#endif
