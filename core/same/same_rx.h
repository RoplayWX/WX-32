#ifndef RFOUNDRY_SAME_RX_H
#define RFOUNDRY_SAME_RX_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    SAME_SEV_NONE = 0,
    SAME_SEV_TEST,
    SAME_SEV_ADVISORY,
    SAME_SEV_WATCH,
    SAME_SEV_WARNING
} same_severity_t;

typedef struct {
    char org[4];
    char event[5];
    char fips[16][7];
    uint8_t fips_count;
    char duration[5];
    char timestamp[8];
    char callsign[9];
    same_severity_t severity;
} same_message_t;

typedef struct {
    char fips[7];
    uint16_t count;
} same_county_tally_t;

void same_rx_init(void);
void same_reload_settings(void);
void same_rx_process_pcm(const int16_t *samples, size_t count, uint32_t now_ms);
void same_rx_tick(uint32_t now_ms);

bool same_is_alert_active(void);
const same_message_t *same_current_alert(void);
const char *same_event_name(const char *eee);
void same_ack_alert(void);
void same_trigger_test(same_severity_t sev, uint32_t now_ms);

bool same_all_counties(void);
void same_toggle_all_counties(void);
const char *same_target_fips(void);
uint32_t same_decoded_count(void);

#define SAME_WATCHLIST_MAX 6
void same_set_target_fips(const char *fips6);
const char *same_watchlist_get(uint8_t slot);
void same_watchlist_set(uint8_t slot, const char *fips6);
void same_watchlist_clear(uint8_t slot);
uint8_t same_watchlist_active_count(void);

same_severity_t same_min_severity(void);
void same_cycle_min_severity(void);
uint8_t same_audio_mode(void);
void same_cycle_audio_mode(void);
bool same_1050hz_enabled(void);
void same_toggle_1050hz(void);

uint8_t same_alert_volume(void);
void same_cycle_alert_volume(void);

#define SAME_HISTORY_MAX 10
uint8_t same_history_count(void);
const same_message_t *same_history_get(uint8_t idx);
bool same_autoscan_enabled(void);
void same_toggle_autoscan(void);
uint8_t same_wx_idx(void);
void same_set_wx_idx(uint8_t idx);
uint8_t same_wx_scan_mask(void);
void same_toggle_wx_scan_ch(uint8_t ch);
uint8_t same_next_enabled_wx(uint8_t cur);

bool same_voice_has_recording(uint8_t hist_idx);
uint8_t same_voice_seconds(void);
bool same_voice_is_playing(void);
void same_voice_play(void);
void same_voice_stop(void);
bool same_voice_mix(int16_t *spk, unsigned count);

/* WX-32 v1.2: Scroll Speed, Clock, Brightness, Night Mode, Reception Quality, Dual-Watch & County Tally */
uint8_t same_scroll_speed(void);
void same_cycle_scroll_speed(void);
uint8_t same_brightness(void);
void same_cycle_brightness(void);
bool same_night_mode(void);
void same_toggle_night_mode(void);

void same_clock_set(uint8_t hh, uint8_t mm, uint32_t now_ms);
void same_clock_get(uint32_t now_ms, uint8_t *hh, uint8_t *mm, uint8_t *ss);

uint8_t same_afsk_quality_pct(void);

bool same_dual_watch_enabled(void);
void same_toggle_dual_watch(void);
uint32_t same_dual_watch_hz(void);
void same_set_dual_watch_hz(uint32_t hz);
uint32_t same_bcast_fm_hz(void);
void same_set_bcast_fm_hz(uint32_t hz);

#define SAME_COUNTY_TALLY_MAX 16
uint8_t same_county_tally_count(void);
const same_county_tally_t *same_county_tally_get(uint8_t idx);
void same_county_tally_reset(void);

void same_play_active_siren(void);
void same_silence_alert(void);
bool same_is_silenced(void);
bool same_eom_enabled(void);
void same_toggle_eom(void);
bool same_is_receiving_burst(uint32_t now_ms);
void same_play_boot_chime(void);
#endif
