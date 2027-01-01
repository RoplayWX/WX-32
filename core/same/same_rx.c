#include "same_rx.h"
#include "radio/beep.h"
#include "settings/settings.h"
#include "hal_time.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>


#define SAMPLE_RATE     8000.0f
#define BIT_RATE        520.8333f
#define SAMPLES_PER_BIT (SAMPLE_RATE / BIT_RATE)
#define GOERTZEL_N      15

#define COEFF_MARK_Q14   (-2143) // 2083.33 Hz
#define COEFF_SPACE_Q14  (11036) // 1562.50 Hz
#define COEFF_1050_Q14   (22246) // 1050.00 Hz

static int16_t ring_buf[GOERTZEL_N];
static uint8_t ring_idx = 0;
static float bit_phase = 0.0f;

static uint8_t shift_reg = 0;
static uint8_t bit_count = 0;
static bool synced = false;
static uint8_t ab_streak = 0;

#define MAX_MSG_LEN 260
static char burst_buf[MAX_MSG_LEN];
static uint16_t burst_len = 0;
static uint8_t nnnn_count = 0;

static same_message_t current_msg;
static bool alert_active = false;
static uint32_t alert_start_ms = 0;
static uint32_t last_siren_ms = 0;
static uint8_t siren_repeats = 0;
static uint32_t total_decoded = 0;
static bool filter_all_counties = false;
static char configured_fips[7] = "012105";
static char watchlist_fips[5][7] = {"", "", "", "", ""};
static same_severity_t min_severity = SAME_SEV_TEST;
static uint8_t audio_mode = 0;
static bool enable_1050hz = true;
static bool enable_eom = true;
static uint32_t last_burst_activity_ms = 0;
static bool autoscan_enabled = true;
static uint8_t saved_wx_idx = 6;
static uint8_t wx_scan_mask = 0x7Fu;
static uint8_t alert_vol_pct = 85u;
static same_message_t history_buf[SAME_HISTORY_MAX];
static uint8_t history_cnt = 0;



/* WX-32 v1.2 state */
static uint8_t scroll_speed = 1;      // 0=Slow (42ms), 1=Normal (25ms), 2=Fast (12ms)
static uint8_t brightness_pct = 100;  // 20, 40, 70, 100
static bool night_mode = false;
static bool dual_watch_on = false;
static uint32_t dual_watch_hz = 1u; // Secondary WX channel index 0..6 (default WX2)
static uint32_t saved_bcast_fm_hz = 98500000u;
static uint32_t clock_base_sec = 10u * 3600u + 21u * 60u;
static uint32_t clock_base_ms = 0u;
static uint16_t afsk_quality_accum = 0;
static same_county_tally_t county_tally[SAME_COUNTY_TALLY_MAX];
static uint8_t county_tally_cnt = 0;

static void same_save_settings(void) {
    uint32_t now = hal_millis();
    settings_t *s = settings_begin();
    if (!s) return;
    s->same_fips5 = (uint32_t)strtoul(configured_fips + 1, NULL, 10);
    s->same_flags = (uint8_t)((filter_all_counties ? 1u : 0u) |
                              (enable_1050hz ? 2u : 0u) |
                              (autoscan_enabled ? 4u : 0u) | (enable_eom ? 8u : 0u) | 16u | 0x80u);
    s->same_min_sev = (uint8_t)min_severity;
    s->same_audio_mode = audio_mode;
    s->same_wx_idx = saved_wx_idx;
    for (int i = 0; i < 5; i++) {
        if (strlen(watchlist_fips[i]) == 6) {
            s->same_watchlist[i] = 0x80000000u | (uint32_t)strtoul(watchlist_fips[i] + 1, NULL, 10);
        } else {
            s->same_watchlist[i] = 0u;
        }
    }
    s->same_wx_mask = (uint8_t)(0x80u | (wx_scan_mask & 0x7Fu));
    s->same_alert_vol = (uint8_t)(0x80u | (alert_vol_pct & 0x7Fu));
    s->same_brightness = (uint8_t)(0x80u | (brightness_pct & 0x7Fu));
    s->same_night_scroll = (uint8_t)(0x80u | (night_mode ? 1u : 0u) | ((scroll_speed & 3u) << 1) | (dual_watch_on ? 8u : 0u));
    uint32_t clk_min = ((clock_base_sec / 60u) % 1440u);
    s->same_dual_hz = 0x80000000u | (dual_watch_hz & 0x07u) | (((saved_bcast_fm_hz / 100000u) & 0x7FFu) << 8) | ((clk_min & 0x7FFu) << 19);
    settings_end(now);
    settings_flush();
}

static uint16_t tone_1050_hits = 0;

// Exact 10-second sirens (Warning, Watch, Advisory, Test) + 5-second high-pitch 1050Hz
static const beep_seg_t SIREN_WARNING[] = {
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166},
    {853, 166}, {960, 166}, {853, 166}, {960, 166}, {853, 166}, {960, 166}
};
static const beep_seg_t SIREN_1050[] = {
    {1480, 300}, {0, 100}, {1480, 300}, {0, 100},
    {1480, 300}, {0, 100}, {1480, 300}, {0, 100},
    {1480, 300}, {0, 100}, {1480, 300}, {0, 100},
    {1480, 200}
};
static const beep_seg_t SIREN_WATCH[] = {
    {980, 400}, {740, 400}, {980, 400}, {740, 400}, {980, 400},
    {740, 400}, {980, 400}, {740, 400}, {980, 400}, {740, 400},
    {980, 400}, {740, 400}, {980, 400}, {740, 400}, {980, 400},
    {740, 400}, {980, 400}, {740, 400}, {980, 400}, {740, 400},
    {980, 400}, {740, 400}, {980, 400}, {740, 400}, {980, 400}
};
static const beep_seg_t SIREN_ADVISORY[] = {
    {880, 200}, {0, 120}, {880, 200}, {0, 120}, {880, 360}, {0, 666},
    {880, 200}, {0, 120}, {880, 200}, {0, 120}, {880, 360}, {0, 666},
    {880, 200}, {0, 120}, {880, 200}, {0, 120}, {880, 360}, {0, 666},
    {880, 200}, {0, 120}, {880, 200}, {0, 120}, {880, 360}, {0, 666}
};
static const beep_seg_t SIREN_TEST[] = {
    {1000, 750}, {0, 250}, {1000, 750}, {0, 250},
    {1000, 750}, {0, 250}, {1000, 750}, {0, 250},
    {1000, 750}, {0, 250}, {1000, 750}, {0, 250},
    {1000, 750}, {0, 250}, {1000, 750}, {0, 250},
    {1000, 750}, {0, 250}, {1000, 750}, {0, 250}
};

static uint32_t last_alert_sig = 0;
static uint32_t last_alert_sig_ms = 0;

static uint32_t msg_signature(const same_message_t *m) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < 3 && m->org[i]; i++) h = (h ^ (uint8_t)m->org[i]) * 16777619u;
    for (int i = 0; i < 3 && m->event[i]; i++) h = (h ^ (uint8_t)m->event[i]) * 16777619u;
    if (m->fips_count > 0) {
        for (int i = 0; i < 6; i++) h = (h ^ (uint8_t)m->fips[0][i]) * 16777619u;
    }
    return h;
}

static void play_severity_siren(const same_message_t *m) {
    if (audio_mode == 2) return;
    uint8_t lvl = (alert_vol_pct > 0u) ? alert_vol_pct : 85u;
    if (strcmp(m->event, "1050") == 0) {
        beep_play_custom(SIREN_1050, 13, lvl, false);
        return;
    }
    switch (m->severity) {
        case SAME_SEV_WARNING:  beep_play_custom(SIREN_WARNING, 60, lvl, false); break;
        case SAME_SEV_WATCH:    beep_play_custom(SIREN_WATCH, 25, lvl, false); break;
        case SAME_SEV_ADVISORY: beep_play_custom(SIREN_ADVISORY, 24, lvl, false); break;
        default:                beep_play_custom(SIREN_TEST, 20, lvl, false); break;
    }
}

typedef struct {
    const char *code;
    same_severity_t sev;
    const char *name;
} same_event_def_t;

static const same_event_def_t SAME_EVENT_TABLE[] = {
        {"BHW", SAME_SEV_WARNING,  "BIOLOGICAL HAZARD WARNING"},
    {"BWW", SAME_SEV_WARNING,  "BOIL WATER WARNING"},
    {"CHW", SAME_SEV_WARNING,  "CHEMICAL HAZARD WARNING"},
    {"CWW", SAME_SEV_WARNING,  "CONTAMINATED WATER WARNING"},
    {"POS", SAME_SEV_ADVISORY, "POWER OUTAGE ADVISORY"},
    {"TXB", SAME_SEV_ADVISORY, "TRANSMITTER BACKUP ON"},
    {"TXF", SAME_SEV_ADVISORY, "TRANSMITTER CARRIER OFF"},
    {"TXO", SAME_SEV_ADVISORY, "TRANSMITTER CARRIER ON"},
    {"TXP", SAME_SEV_ADVISORY, "TRANSMITTER PRIMARY ON"},
    {"105", SAME_SEV_WARNING,  "1050HZ WARNING TONE"},
    {"ADR", SAME_SEV_ADVISORY, "ADMINISTRATIVE MESSAGE"},
    {"AFW", SAME_SEV_WARNING,  "ASHFALL WARNING"},
    {"AFY", SAME_SEV_ADVISORY, "ASHFALL ADVISORY"},
    {"AQY", SAME_SEV_ADVISORY, "AIR QUALITY ALERT"},
    {"ASW", SAME_SEV_WARNING,  "AIR STAGNATION WARNING"},
    {"ASY", SAME_SEV_ADVISORY, "AIR STAGNATION ADVISORY"},
    {"AVA", SAME_SEV_WATCH,    "AVALANCHE WATCH"},
    {"AVW", SAME_SEV_WARNING,  "AVALANCHE WARNING"},
    {"AVY", SAME_SEV_ADVISORY, "AVALANCHE ADVISORY"},
    {"BHS", SAME_SEV_ADVISORY, "BEACH HAZARDS STATEMENT"},
    {"BLU", SAME_SEV_WARNING,  "BLUE ALERT"},
    {"BZA", SAME_SEV_WATCH,    "BLIZZARD WATCH"},
    {"BZW", SAME_SEV_WARNING,  "BLIZZARD WARNING"},
    {"CAE", SAME_SEV_ADVISORY, "CHILD ABDUCTION EMERGENCY"},
    {"CDW", SAME_SEV_WARNING,  "CIVIL DANGER WARNING"},
    {"CEM", SAME_SEV_WARNING,  "CIVIL EMERGENCY MESSAGE"},
    {"CFA", SAME_SEV_WATCH,    "COASTAL FLOOD WATCH"},
    {"CFS", SAME_SEV_ADVISORY, "COASTAL FLOOD STATEMENT"},
    {"CFW", SAME_SEV_WARNING,  "COASTAL FLOOD WARNING"},
    {"CFY", SAME_SEV_ADVISORY, "COASTAL FLOOD ADVISORY"},
    {"DBA", SAME_SEV_WATCH,    "DAM WATCH"},
    {"DBW", SAME_SEV_WARNING,  "DAM BREAK WARNING"},
    {"DEW", SAME_SEV_WARNING,  "CONTAGIOUS DISEASE WARNING"},
    {"DMO", SAME_SEV_TEST,     "PRACTICE/DEMO WARNING"},
    {"DSA", SAME_SEV_WATCH,    "DUST STORM WATCH"},
    {"DSW", SAME_SEV_WARNING,  "DUST STORM WARNING"},
    {"DUY", SAME_SEV_ADVISORY, "BLOWING DUST ADVISORY"},
    {"EAN", SAME_SEV_WARNING,  "NATIONAL EMERGENCY MESSAGE"},
    {"EAT", SAME_SEV_ADVISORY, "EMERGENCY ACTION TERMINATION"},
    {"ECA", SAME_SEV_WATCH,    "EXTREME COLD WATCH"},
    {"ECW", SAME_SEV_WARNING,  "EXTREME COLD WARNING"},
    {"EHA", SAME_SEV_WATCH,    "EXCESSIVE HEAT WATCH"},
    {"EHW", SAME_SEV_WARNING,  "EXCESSIVE HEAT WARNING"},
    {"EQW", SAME_SEV_WARNING,  "EARTHQUAKE WARNING"},
    {"EVA", SAME_SEV_WATCH,    "EVACUATION WATCH"},
    {"EVI", SAME_SEV_WARNING,  "EVACUATION IMMEDIATE"},
    {"EWA", SAME_SEV_WATCH,    "EXTREME WIND WATCH"},
    {"EWW", SAME_SEV_WARNING,  "EXTREME WIND WARNING"},
    {"FCW", SAME_SEV_WARNING,  "FOOD CONTAMINATION WARNING"},
    {"FFA", SAME_SEV_WATCH,    "FLASH FLOOD WATCH"},
    {"FFS", SAME_SEV_ADVISORY, "FLASH FLOOD STATEMENT"},
    {"FFW", SAME_SEV_WARNING,  "FLASH FLOOD WARNING"},
    {"FLA", SAME_SEV_WATCH,    "FLOOD WATCH"},
    {"FLS", SAME_SEV_ADVISORY, "FLOOD STATEMENT"},
    {"FLW", SAME_SEV_WARNING,  "FLOOD WARNING"},
    {"FLY", SAME_SEV_ADVISORY, "FLOOD ADVISORY"},
    {"FRW", SAME_SEV_WARNING,  "FIRE WARNING"},
    {"FRY", SAME_SEV_ADVISORY, "FROST ADVISORY"},
    {"FSW", SAME_SEV_WARNING,  "FLASH FREEZE WARNING"},
    {"FWA", SAME_SEV_WATCH,    "FIRE WEATHER WATCH"},
    {"FWW", SAME_SEV_WARNING,  "RED FLAG WARNING"},
    {"FZA", SAME_SEV_WATCH,    "FREEZE WATCH"},
    {"FZW", SAME_SEV_WARNING,  "FREEZE WARNING"},
    {"GLA", SAME_SEV_WATCH,    "GALE WATCH"},
    {"GLW", SAME_SEV_WARNING,  "GALE WARNING"},
    {"HLS", SAME_SEV_ADVISORY, "HURRICANE LOCAL STATEMENT"},
    {"HMW", SAME_SEV_WARNING,  "HAZARDOUS MATERIALS WARNING"},
    {"HTA", SAME_SEV_ADVISORY, "HEAT ADVISORY"},
    {"HTW", SAME_SEV_WARNING,  "HEAT WARNING"},
    {"HTY", SAME_SEV_ADVISORY, "HEAT ADVISORY"},
    {"HUA", SAME_SEV_WATCH,    "HURRICANE WATCH"},
    {"HUW", SAME_SEV_WARNING,  "HURRICANE WARNING"},
    {"HWA", SAME_SEV_WATCH,    "HIGH WIND WATCH"},
    {"HWW", SAME_SEV_WARNING,  "HIGH WIND WARNING"},
    {"HZA", SAME_SEV_WATCH,    "HARD FREEZE WATCH"},
    {"HZW", SAME_SEV_WARNING,  "HARD FREEZE WARNING"},
    {"IBW", SAME_SEV_WARNING,  "ICEBERG WARNING"},
    {"IFW", SAME_SEV_WARNING,  "INDUSTRIAL FIRE WARNING"},
    {"ISW", SAME_SEV_WARNING,  "ICE STORM WARNING"},
    {"LAE", SAME_SEV_ADVISORY, "LOCAL AREA EMERGENCY"},
    {"LEA", SAME_SEV_WATCH,    "LAKE EFFECT SNOW WATCH"},
    {"LEW", SAME_SEV_WARNING,  "LAW ENFORCEMENT WARNING"},
    {"LEY", SAME_SEV_ADVISORY, "LAKE EFFECT SNOW ADVISORY"},
    {"LSA", SAME_SEV_WATCH,    "LAKESHORE FLOOD WATCH"},
    {"LSS", SAME_SEV_ADVISORY, "LAKESHORE FLOOD STATEMENT"},
    {"LSW", SAME_SEV_WARNING,  "LANDSLIDE WARNING"},
    {"LSY", SAME_SEV_ADVISORY, "LAKESHORE FLOOD ADVISORY"},
    {"MAW", SAME_SEV_WARNING,  "SPECIAL MARINE WARNING"},
    {"MEP", SAME_SEV_ADVISORY, "MISSING AND ENDANGERED PERSONS"},
    {"MWS", SAME_SEV_ADVISORY, "MARINE WEATHER STATEMENT"},
    {"NAT", SAME_SEV_TEST,     "NATIONAL AUDIBLE TEST"},
    {"NIC", SAME_SEV_ADVISORY, "NATIONAL INFORMATION CENTER"},
    {"NMN", SAME_SEV_ADVISORY, "NETWORK NOTIFICATION MESSAGE"},
    {"NPT", SAME_SEV_TEST,     "NATIONWIDE TEST OF THE EAS"},
    {"NST", SAME_SEV_TEST,     "NATIONAL SILENT TEST"},
    {"NUW", SAME_SEV_WARNING,  "NUCLEAR POWER PLANT WARNING"},
    {"RHW", SAME_SEV_WARNING,  "RADIOLOGICAL HAZARD WARNING"},
    {"RMT", SAME_SEV_TEST,     "REQUIRED MONTHLY TEST"},
    {"RWT", SAME_SEV_TEST,     "REQUIRED WEEKLY TEST"},
    {"SCY", SAME_SEV_ADVISORY, "SMALL CRAFT ADVISORY"},
    {"SEW", SAME_SEV_WARNING,  "HAZARDOUS SEAS WARNING"},
    {"SEY", SAME_SEV_ADVISORY, "HAZARDOUS SEAS ADVISORY"},
    {"SMW", SAME_SEV_WARNING,  "SPECIAL MARINE WARNING"},
    {"SPS", SAME_SEV_ADVISORY, "SPECIAL WEATHER STATEMENT"},
    {"SPW", SAME_SEV_WARNING,  "SHELTER IN-PLACE WARNING"},
    {"SQW", SAME_SEV_WARNING,  "SNOW SQUALL WARNING"},
    {"SRA", SAME_SEV_WATCH,    "STORM WATCH"},
    {"SRW", SAME_SEV_WARNING,  "STORM WARNING"},
    {"SSA", SAME_SEV_WATCH,    "STORM SURGE WATCH"},
    {"SSW", SAME_SEV_WARNING,  "STORM SURGE WARNING"},
    {"SVA", SAME_SEV_WATCH,    "SEVERE THUNDERSTORM WATCH"},
    {"SVR", SAME_SEV_WARNING,  "SEVERE THUNDERSTORM WARNING"},
    {"SVS", SAME_SEV_ADVISORY, "SEVERE WEATHER STATEMENT"},
    {"TOA", SAME_SEV_WATCH,    "TORNADO WATCH"},
    {"TOE", SAME_SEV_ADVISORY, "911 TELEPHONE OUTAGE EMERGENCY"},
    {"TOR", SAME_SEV_WARNING,  "TORNADO WARNING"},
    {"TRA", SAME_SEV_WATCH,    "TROPICAL STORM WATCH"},
    {"TRW", SAME_SEV_WARNING,  "TROPICAL STORM WARNING"},
    {"TSA", SAME_SEV_WATCH,    "TSUNAMI WATCH"},
    {"TSW", SAME_SEV_WARNING,  "TSUNAMI WARNING"},
    {"VOW", SAME_SEV_WARNING,  "VOLCANO WARNING"},
    {"VOA", SAME_SEV_WATCH,    "VOLCANO WATCH"},
    {"WFA", SAME_SEV_WATCH,    "WILDFIRE WATCH"},
    {"WFW", SAME_SEV_WARNING,  "WILDFIRE WARNING"},
    {"WIY", SAME_SEV_ADVISORY, "WIND ADVISORY"},
    {"WSA", SAME_SEV_WATCH,    "WINTER STORM WATCH"},
    {"WSW", SAME_SEV_WARNING,  "WINTER STORM WARNING"},
    {"WWY", SAME_SEV_ADVISORY, "WINTER WEATHER ADVISORY"},
    {"WZA", SAME_SEV_WATCH,    "WINTER WEATHER WATCH"},
    {"WZW", SAME_SEV_WARNING,  "WINTER WEATHER WARNING"},
    {"WZY", SAME_SEV_ADVISORY, "WINTER WEATHER ADVISORY"}
};

static const same_event_def_t *lookup_event_def(const char *eee) {
    if (!eee || strlen(eee) < 3) return NULL;
    char up[4];
    for (int k = 0; k < 3; k++) {
        char ch = eee[k];
        up[k] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
    }
    up[3] = '\0';
    for (size_t i = 0; i < sizeof(SAME_EVENT_TABLE) / sizeof(SAME_EVENT_TABLE[0]); i++) {
        if (strncmp(up, SAME_EVENT_TABLE[i].code, 3) == 0) return &SAME_EVENT_TABLE[i];
    }
    return NULL;
}

static same_severity_t classify_event(const char *eee) {
    const same_event_def_t *def = lookup_event_def(eee);
    if (def) return def->sev;
    if (!eee || strlen(eee) < 3) return SAME_SEV_TEST;
    char sfx = (eee[2] >= 'a' && eee[2] <= 'z') ? (char)(eee[2] - 32) : eee[2];
    if (sfx == 'W') return SAME_SEV_WARNING;
    if (sfx == 'A') return SAME_SEV_WATCH;
    if (sfx == 'Y' || sfx == 'S' || sfx == 'E') return SAME_SEV_ADVISORY;
    return SAME_SEV_TEST;
}

const char *same_event_name(const char *eee) {
    const same_event_def_t *def = lookup_event_def(eee);
    if (def) return def->name;
    if (eee && strlen(eee) >= 3) {
        char sfx = (eee[2] >= 'a' && eee[2] <= 'z') ? (char)(eee[2] - 32) : eee[2];
        if (sfx == 'W') return "UNRECOGNIZED WARNING";
        if (sfx == 'A') return "UNRECOGNIZED WATCH";
        if (sfx == 'E') return "UNRECOGNIZED EMERGENCY";
        if (sfx == 'S') return "UNRECOGNIZED STATEMENT";
    }
    return eee ? eee : "UNKNOWN ALERT";
}

static bool fips_matches_one(const char *msg_fips, const char *watch_fips) {
    if (!watch_fips || strlen(watch_fips) != 6) return false;
    return (strcmp(msg_fips, watch_fips) == 0) || (strcmp(msg_fips + 1, watch_fips + 1) == 0);
}

static bool fips_matches(const same_message_t *msg) {
    if (filter_all_counties) return true;
    if (strcmp(msg->event, "EAN") == 0 || strcmp(msg->event, "NPT") == 0 ||
        strcmp(msg->event, "NAT") == 0 || strcmp(msg->event, "NST") == 0 ||
        strcmp(msg->event, "NIC") == 0 || strcmp(msg->event, "ADR") == 0 || strcmp(msg->event, "1050") == 0) return true;
    for (uint8_t i = 0; i < msg->fips_count; i++) {
        if (strcmp(msg->fips[i], "000000") == 0) return true;
        if (fips_matches_one(msg->fips[i], configured_fips)) return true;
        for (int w = 0; w < 5; w++) {
            if (fips_matches_one(msg->fips[i], watchlist_fips[w])) return true;
        }
    }
    return false;
}

static bool parse_same_ascii(const char *raw, same_message_t *msg) {
    const char *start = strstr(raw, "ZCZC-");
    if (!start) return false;

    char copy[MAX_MSG_LEN];
    strncpy(copy, start + 5, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = '\0';

    char *saveptr;
    char *tok = strtok_r(copy, "-", &saveptr);
    if (!tok || strlen(tok) != 3) return false;
    for (int k = 0; k < 3; k++) {
        char ch = tok[k];
        msg->org[k] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
    }
    msg->org[3] = '\0';

    tok = strtok_r(NULL, "-", &saveptr);
    if (!tok || strlen(tok) != 3) return false;
    for (int k = 0; k < 3; k++) {
        char ch = tok[k];
        msg->event[k] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
    }
    msg->event[3] = '\0';

    msg->fips_count = 0;
    while ((tok = strtok_r(NULL, "-", &saveptr)) != NULL) {
        char *plus = strchr(tok, '+');
        if (plus) {
            *plus = '\0';
            size_t tlen = strlen(tok);
            if (tlen >= 6 && msg->fips_count < 16) {
                const char *f6 = tok + (tlen - 6);
                bool ok6 = true;
                for (int d = 0; d < 6; d++) if (f6[d] < '0' || f6[d] > '9') ok6 = false;
                if (ok6) { memcpy(msg->fips[msg->fips_count], f6, 6); msg->fips[msg->fips_count][6] = '\0'; msg->fips_count++; }
            }
            if (strlen(plus + 1) >= 4) {
                strncpy(msg->duration, plus + 1, 4);
                msg->duration[4] = '\0';
            }
            break;
        }
        size_t tlen = strlen(tok);
        if (tlen >= 6 && msg->fips_count < 16) {
            const char *f6 = tok + (tlen - 6);
            bool ok6 = true;
            for (int d = 0; d < 6; d++) if (f6[d] < '0' || f6[d] > '9') ok6 = false;
            if (ok6) { memcpy(msg->fips[msg->fips_count], f6, 6); msg->fips[msg->fips_count][6] = '\0'; msg->fips_count++; }
        }
    }
    if (msg->fips_count == 0 && strlen(msg->duration) == 4) {
        strcpy(msg->fips[0], "000000");
        msg->fips_count = 1;
    }

    tok = strtok_r(NULL, "-", &saveptr);
    if (tok && strlen(tok) >= 7) {
        strncpy(msg->timestamp, tok, 7);
        msg->timestamp[7] = '\0';
    } else {
        strcpy(msg->timestamp, "0000000");
    }

    tok = strtok_r(NULL, "-", &saveptr);
    if (tok) {
        strncpy(msg->callsign, tok, 8);
        msg->callsign[8] = '\0';
    } else {
        strcpy(msg->callsign, "NOAA WXR");
    }

    msg->severity = classify_event(msg->event);
    return (msg->fips_count > 0);
}

static bool silenced_flag = false;
static bool skip_history_log = false;
static void activate_alert(const same_message_t *msg, uint32_t now_ms) {
    if (msg->severity < min_severity) return;

    bool internal_only = (strcmp(msg->event, "TXB") == 0 || strcmp(msg->event, "TXF") == 0 ||
                          strcmp(msg->event, "TXO") == 0 || strcmp(msg->event, "TXP") == 0);
    if (internal_only) {
        for (int i = SAME_HISTORY_MAX - 1; i > 0; i--) history_buf[i] = history_buf[i - 1];
        history_buf[0] = *msg;
        if (history_cnt < SAME_HISTORY_MAX) history_cnt++;
        total_decoded++;
        return;
    }

    uint32_t sig = msg_signature(msg);
    if (last_alert_sig_ms != 0 && sig == last_alert_sig && (now_ms - last_alert_sig_ms) < 60000u) {
        return; // Deduplicate 3x SAME header bursts
    }
    last_alert_sig = sig;
    last_alert_sig_ms = now_ms;
    current_msg = *msg;
    alert_active = true; silenced_flag = false;
    alert_start_ms = now_ms;
    last_siren_ms = now_ms;
    siren_repeats = 0; // Single 3-second siren before voice broadcast
    if (skip_history_log) return;
    total_decoded++;
    for (int i = SAME_HISTORY_MAX - 1; i > 0; i--) {
        history_buf[i] = history_buf[i - 1];
    }
    history_buf[0] = *msg;
    if (history_cnt < SAME_HISTORY_MAX) history_cnt++;
    for (uint8_t fi = 0; fi < msg->fips_count; fi++) {
        if (strlen(msg->fips[fi]) != 6) continue;
        int found = -1;
        for (uint8_t ti = 0; ti < county_tally_cnt; ti++) {
            if (strcmp(county_tally[ti].fips, msg->fips[fi]) == 0) { found = (int)ti; break; }
        }
        if (found >= 0) {
            county_tally[found].count++;
        } else if (county_tally_cnt < SAME_COUNTY_TALLY_MAX) {
            memcpy(county_tally[county_tally_cnt].fips, msg->fips[fi], 7);
            county_tally[county_tally_cnt].count = 1;
            county_tally_cnt++;
        }
        for (uint8_t a = 0; a < county_tally_cnt; a++) {
            for (uint8_t b = (uint8_t)(a + 1); b < county_tally_cnt; b++) {
                if (county_tally[b].count > county_tally[a].count) {
                    same_county_tally_t tmp = county_tally[a];
                    county_tally[a] = county_tally[b];
                    county_tally[b] = tmp;
                }
            }
        }
    }
}
void same_play_boot_chime(void) {
    static const beep_seg_t boot_chime[] = {
        {880, 90}, {0, 30}, {1175, 90}, {0, 30}, {1568, 160}
    };
    beep_play_custom(boot_chime, 5, 70, false);
}
void same_play_active_siren(void) { if (alert_active) play_severity_siren(&current_msg); }

static void finalize_burst(uint32_t now_ms) {
    const char *z = strstr(burst_buf, "ZCZC-");
    if (z != NULL && burst_len >= 20) {
        same_message_t candidate;
        if (parse_same_ascii(z, &candidate)) {
            nnnn_count = 0;
            if (fips_matches(&candidate)) {
                activate_alert(&candidate, now_ms);
            }
            burst_len = 0;
            return;
        }
    }

    if (burst_len >= 4 && strstr(burst_buf, "NNNN") != NULL) {
        if (alert_active && enable_eom) {
            alert_active = false;
            nnnn_count = 0;
        }
        last_alert_sig = 0;
        last_alert_sig_ms = 0;
        burst_len = 0;
        return;
    }
    burst_len = 0;
}

static uint8_t glitch_bytes = 0;

static void on_byte_decoded(uint8_t byte, uint32_t now_ms) {
    if (byte == 0xAB) {
        if (++ab_streak >= 2) {
            synced = true;
            glitch_bytes = 0;
            last_burst_activity_ms = now_ms;
            if (burst_len > 0) finalize_burst(now_ms);
        }
        return;
    }
    if (!synced) {
        ab_streak = 0;
        return;
    }
    ab_streak = 0;

    if (byte >= 0x20 && byte <= 0x7E) {
        glitch_bytes = 0;
        if (burst_len < MAX_MSG_LEN - 1) {
            burst_buf[burst_len++] = (char)byte;
            burst_buf[burst_len] = '\0';
            const char *z = strstr(burst_buf, "ZCZC-");
            if (z != NULL) {
                const char *plus = strchr(z, '+');
                if (plus != NULL) {
                    int post_dashes = 0;
                    const char *last_dash = NULL;
                    for (const char *p = plus; *p; p++) {
                        if (*p == '-') { post_dashes++; last_dash = p; }
                    }
                    if (post_dashes >= 3 || (post_dashes == 2 && last_dash != NULL && strlen(last_dash + 1) >= 8)) {
                        synced = false;
                        finalize_burst(now_ms);
                    }
                }
            } else if (burst_len >= 4 && strstr(burst_buf, "NNNN") != NULL) {
                synced = false;
                finalize_burst(now_ms);
            }
        }
    } else {
        const char *z = strstr(burst_buf, "ZCZC-");
        if (z != NULL && strchr(z, '+') == NULL && ++glitch_bytes < 3) {
            return; /* Tolerate up to 2 isolated static bytes before '+' duration */
        }
        synced = false;
        glitch_bytes = 0;
        finalize_burst(now_ms);
    }
}

static bool inited = false;

static int32_t goertzel_mag_sq(int32_t coeff_q14) {
    int32_t s_prev = 0, s_prev2 = 0;
    uint8_t idx = ring_idx;
    for (int i = 0; i < GOERTZEL_N; i++) {
        int32_t x = ring_buf[idx];
        if (++idx >= GOERTZEL_N) idx = 0;
        int32_t s = x + ((coeff_q14 * s_prev) >> 14) - s_prev2;
        s_prev2 = s_prev;
        s_prev = s;
    }
    int32_t p1 = s_prev >> 6;
    int32_t p2 = s_prev2 >> 6;
    return p1 * p1 + p2 * p2 - ((p1 * p2 * coeff_q14) >> 14);
}

static void same_load_settings(void) {
    uint8_t flags = SETTINGS_FIELD(same_flags);
    if ((flags & 0x80u) == 0) return;
    uint32_t fips5 = SETTINGS_FIELD(same_fips5);
    if (fips5 <= 99999u) {
        snprintf(configured_fips, sizeof(configured_fips), "0%05lu", (unsigned long)fips5);
    }
    filter_all_counties = (flags & 1u) != 0;
    enable_1050hz = (flags & 2u) != 0;
    autoscan_enabled = (flags & 4u) != 0;
    enable_eom = ((flags & 16u) == 0u) ? ((flags & 8u) != 0 || true) : ((flags & 8u) != 0);
    uint8_t sev = SETTINGS_FIELD(same_min_sev);
    if (sev <= SAME_SEV_WARNING) min_severity = (same_severity_t)sev;
    uint8_t am = SETTINGS_FIELD(same_audio_mode);
    if (am <= 2u) audio_mode = am;
    uint8_t wx = SETTINGS_FIELD(same_wx_idx);
    if (wx < 7u) saved_wx_idx = wx;
    for (int i = 0; i < 5; i++) {
        uint32_t wf = SETTINGS_FIELD(same_watchlist[i]);
        if ((wf & 0x80000000u) != 0) {
            snprintf(watchlist_fips[i], sizeof(watchlist_fips[i]), "0%05lu", (unsigned long)(wf % 100000u));
        } else {
            watchlist_fips[i][0] = '\0';
        }
    }
    uint8_t wm = SETTINGS_FIELD(same_wx_mask);
    if ((wm & 0x80u) != 0 && (wm & 0x7Fu) != 0) wx_scan_mask = (uint8_t)(wm & 0x7Fu);
    uint8_t av = SETTINGS_FIELD(same_alert_vol);
    if ((av & 0x80u) != 0) alert_vol_pct = (uint8_t)(av & 0x7Fu);
    uint8_t br = SETTINGS_FIELD(same_brightness);
    if ((br & 0x80u) != 0 && (br & 0x7Fu) >= 10u && (br & 0x7Fu) <= 100u) brightness_pct = (uint8_t)(br & 0x7Fu);
    uint8_t ns = SETTINGS_FIELD(same_night_scroll);
    if ((ns & 0x80u) != 0) {
        night_mode = (ns & 1u) != 0;
        scroll_speed = (uint8_t)((ns >> 1) & 3u);
        if (scroll_speed > 2u) scroll_speed = 1u;
        dual_watch_on = (ns & 8u) != 0;
    }
    uint32_t dhz = SETTINGS_FIELD(same_dual_hz);
    if ((dhz & 0x80000000u) != 0u) {
        if ((dhz & 0x07u) < 7u) dual_watch_hz = (dhz & 0x07u);
        uint32_t fm_t = (dhz >> 8) & 0x7FFu;
        if (fm_t >= 875u && fm_t <= 1080u) saved_bcast_fm_hz = fm_t * 100000u;
        uint32_t saved_min = (dhz >> 19) & 0x7FFu;
        if (saved_min < 1440u) { clock_base_sec = saved_min * 60u; clock_base_ms = 0u; }
    } else if (dhz < 7u) {
        dual_watch_hz = dhz;
    }
}

void same_reload_settings(void) { same_load_settings(); }

void same_rx_init(void) {
    if (inited) return;
    inited = true;
    same_load_settings();
    memset(ring_buf, 0, sizeof(ring_buf));
    memset(burst_buf, 0, sizeof(burst_buf));
    ring_idx = 0;
    bit_phase = 0.0f;
    synced = false;
    ab_streak = 0;
    alert_active = false;
}

void same_rx_process_pcm(const int16_t *samples, size_t count, uint32_t now_ms) {
    if (!inited) same_rx_init();
    for (size_t i = 0; i < count; i++) {
        ring_buf[ring_idx] = samples[i];
        if (++ring_idx >= GOERTZEL_N) ring_idx = 0;

        bit_phase += 1.0f;
        if (bit_phase >= SAMPLES_PER_BIT) {
            bit_phase -= SAMPLES_PER_BIT;

            int32_t mag_mark = goertzel_mag_sq(COEFF_MARK_Q14);
            int32_t mag_space = goertzel_mag_sq(COEFF_SPACE_Q14);
            int32_t hi_m = (mag_mark > mag_space) ? mag_mark : mag_space;
            int32_t lo_m = (mag_mark > mag_space) ? mag_space : mag_mark;
            if (hi_m > 40000 && hi_m > (lo_m * 3)) {
                if (afsk_quality_accum < 1000) afsk_quality_accum += 4;
            } else if (afsk_quality_accum > 0) {
                afsk_quality_accum--;
            }

            int32_t mag_1050 = goertzel_mag_sq(COEFF_1050_Q14);
            if (now_ms >= 3500u && enable_1050hz && mag_1050 > 75000 && mag_1050 > (mag_mark * 3) && mag_1050 > (mag_space * 3)) {
                if (alert_active || (last_alert_sig_ms != 0 && (now_ms - last_alert_sig_ms) < 60000u)) {
                    tone_1050_hits = 0;
                } else if (++tone_1050_hits > 650) {
                    last_burst_activity_ms = now_ms;
                    tone_1050_hits = 0;
                    same_message_t tone_msg;
                    memset(&tone_msg, 0, sizeof(tone_msg));
                    strcpy(tone_msg.org, "WXR");
                    strcpy(tone_msg.event, "1050");
                    strcpy(tone_msg.fips[0], "000000");
                    tone_msg.fips_count = 0;
                    strcpy(tone_msg.duration, "0030");
                    strcpy(tone_msg.callsign, "1050HZ");
                    tone_msg.severity = SAME_SEV_WARNING;
                    activate_alert(&tone_msg, now_ms);
                }
            } else if (tone_1050_hits > 0) {
                tone_1050_hits = (tone_1050_hits > 2) ? (uint16_t)(tone_1050_hits - 2) : 0;
            }

            static uint64_t raw_shift64 = 0;
            uint8_t bit = (mag_mark > mag_space) ? 1 : 0;
            raw_shift64 = (raw_shift64 >> 1) | ((uint64_t)bit << 63);
            uint16_t raw_shift16 = (uint16_t)(raw_shift64 >> 48);

            /* 1. Unconditional bit-level 0xABAB preamble lock (flushes any prior static in burst_buf) */
            if (raw_shift16 == 0xABABu) {
                if (burst_len > 0) finalize_burst(now_ms);
                synced = true;
                ab_streak = 2;
                bit_count = 0;
                shift_reg = 0xAB;
                last_burst_activity_ms = now_ms;
                continue;
            }

            /* 2. 40-bit "ZCZC-" self-sync backup if squelch or back-to-back audio clipped the 0xAB preamble */
            if (((raw_shift64 >> 24) == 0x2D435A435AULL) && strstr(burst_buf, "ZCZC-") == NULL) {
                memcpy(burst_buf, "ZCZC-", 5);
                burst_len = 5;
                burst_buf[5] = '\0';
                synced = true;
                ab_streak = 0;
                glitch_bytes = 0;
                bit_count = 0;
                last_burst_activity_ms = now_ms;
                continue;
            }

            /* 3. 32-bit "NNNN" EOM sliding catch for instant back-to-back alert readiness */
            if (((uint32_t)(raw_shift64 >> 32) == 0x4E4E4E4EU) && alert_active && enable_eom) {
                alert_active = false;
                nnnn_count = 0;
                last_alert_sig = 0;
                last_alert_sig_ms = 0;
                synced = false;
                burst_len = 0;
                bit_count = 0;
                continue;
            }

            if (!synced) {
                shift_reg = (shift_reg >> 1) | (bit << 7);
                if (shift_reg == 0xAB) {
                    synced = true;
                    ab_streak = 1;
                    bit_count = 0;
                }
            } else {
                shift_reg = (shift_reg >> 1) | (bit << 7);
                if (++bit_count == 8) {
                    bit_count = 0;
                    on_byte_decoded(shift_reg, now_ms);
                }
            }
        }
    }
}

void same_rx_tick(uint32_t now_ms) {
    if (!inited) same_rx_init();
if (!alert_active) return;
if (siren_repeats > 0 && (now_ms - last_siren_ms) >= 2200u) {
siren_repeats--;
last_siren_ms = now_ms;
play_severity_siren(&current_msg);
}
uint32_t max_dur_ms = 180000u;
if ((now_ms - alert_start_ms) >= max_dur_ms) {
alert_active = false;
}
}
bool same_is_alert_active(void) { return alert_active; }
const same_message_t *same_current_alert(void) { return &current_msg; }
bool same_is_silenced(void) { return silenced_flag; }
void same_ack_alert(void) {
    alert_active = false;
    silenced_flag = false;
    synced = false;
    ab_streak = 0;
    burst_len = 0;
    glitch_bytes = 0;
    tone_1050_hits = 0;
    last_alert_sig = 0;
    last_alert_sig_ms = 0;
}
void same_silence_alert(void) { silenced_flag = true; static const beep_seg_t mute_seg[] = {{0, 20}}; beep_play_custom(mute_seg, 1, 1, false); }
bool same_all_counties(void) { return filter_all_counties; }
void same_toggle_all_counties(void) { filter_all_counties = !filter_all_counties; same_save_settings(); }
const char *same_target_fips(void) { return configured_fips; }
uint32_t same_decoded_count(void) { return total_decoded; }
void same_trigger_test(same_severity_t sev, uint32_t now_ms) {
static same_message_t test_msg;
memset(&test_msg, 0, sizeof(test_msg));
strcpy(test_msg.org, "WXR");
strcpy(test_msg.fips[0], configured_fips);
test_msg.fips_count = 1;
strcpy(test_msg.duration, "0030");
strcpy(test_msg.callsign, "KHB32");
test_msg.severity = sev;
if (sev == SAME_SEV_WARNING) strcpy(test_msg.event, "TOR");
else if (sev == SAME_SEV_WATCH) strcpy(test_msg.event, "TOA");
else if (sev == SAME_SEV_ADVISORY) strcpy(test_msg.event, "FLS");
else strcpy(test_msg.event, "RWT");
skip_history_log = true;
    activate_alert(&test_msg, now_ms);
    skip_history_log = false;
}

void same_set_target_fips(const char *fips6) {
    if (!fips6 || strlen(fips6) != 6) return;
    for (int i = 0; i < 6; i++) if (fips6[i] < '0' || fips6[i] > '9') return;
    memcpy(configured_fips, fips6, 6);
    configured_fips[6] = '\0';
    same_save_settings();
}
same_severity_t same_min_severity(void) { return min_severity; }
void same_cycle_min_severity(void) {
    min_severity = (min_severity >= SAME_SEV_WARNING) ? SAME_SEV_TEST : (same_severity_t)(min_severity + 1);
    same_save_settings();
}
uint8_t same_audio_mode(void) { return audio_mode; }
void same_cycle_audio_mode(void) { audio_mode = (audio_mode + 1u) % 3u; same_save_settings(); }
bool same_1050hz_enabled(void) { return enable_1050hz; }
void same_toggle_1050hz(void) { enable_1050hz = !enable_1050hz; same_save_settings(); }

uint8_t same_history_count(void) { return history_cnt; }
const same_message_t *same_history_get(uint8_t idx) { return (idx < history_cnt) ? &history_buf[idx] : NULL; }
bool same_autoscan_enabled(void) { return autoscan_enabled; }
void same_toggle_autoscan(void) { autoscan_enabled = !autoscan_enabled; same_save_settings(); }
uint8_t same_wx_idx(void) { return saved_wx_idx; }
void same_set_wx_idx(uint8_t idx) { if (idx < 7u) { saved_wx_idx = idx; same_save_settings(); } }

const char *same_watchlist_get(uint8_t slot) {
    if (slot == 0) return configured_fips;
    if (slot < SAME_WATCHLIST_MAX) return watchlist_fips[slot - 1];
    return "";
}

void same_watchlist_set(uint8_t slot, const char *fips6) {
    if (!fips6 || strlen(fips6) != 6) return;
    for (int i = 0; i < 6; i++) if (fips6[i] < '0' || fips6[i] > '9') return;
    if (slot == 0) memcpy(configured_fips, fips6, 7);
    else if (slot < SAME_WATCHLIST_MAX) memcpy(watchlist_fips[slot - 1], fips6, 7);
    same_save_settings();
}

void same_watchlist_clear(uint8_t slot) {
    if (slot >= 1 && slot < SAME_WATCHLIST_MAX) {
        watchlist_fips[slot - 1][0] = '\0';
        same_save_settings();
    }
}

uint8_t same_watchlist_active_count(void) {
    uint8_t n = 1;
    for (int i = 0; i < 5; i++) if (strlen(watchlist_fips[i]) == 6) n++;
    return n;
}

uint8_t same_alert_volume(void) { return alert_vol_pct; }
void same_cycle_alert_volume(void) {
    if (alert_vol_pct == 0) alert_vol_pct = 70u;
    else if (alert_vol_pct == 70u) alert_vol_pct = 85u;
    else if (alert_vol_pct == 85u) alert_vol_pct = 100u;
    else alert_vol_pct = 0u;
    same_save_settings();
}

uint8_t same_wx_scan_mask(void) { return wx_scan_mask; }
void same_toggle_wx_scan_ch(uint8_t ch) {
    if (ch >= 7u) return;
    uint8_t next = (uint8_t)(wx_scan_mask ^ (1u << ch));
    if ((next & 0x7Fu) == 0) return;
    wx_scan_mask = next;
    same_save_settings();
}

uint8_t same_next_enabled_wx(uint8_t cur) {
    for (uint8_t step = 1; step <= 7; step++) {
        uint8_t cand = (uint8_t)((cur + step) % 7u);
        if ((wx_scan_mask & (1u << cand)) != 0) return cand;
    }
    return cur;
}

bool same_voice_has_recording(uint8_t hist_idx) { (void)hist_idx; return false; }
uint8_t same_voice_seconds(void) { return 0; }
bool same_voice_is_playing(void) { return false; }
void same_voice_play(void) {}
void same_voice_stop(void) {}
bool same_voice_mix(int16_t *spk, unsigned count) { (void)spk; (void)count; return false; }

uint8_t same_scroll_speed(void) { return scroll_speed; }
void same_cycle_scroll_speed(void) { scroll_speed = (uint8_t)((scroll_speed + 1u) % 3u); same_save_settings(); }

uint8_t same_brightness(void) { return brightness_pct; }
void same_cycle_brightness(void) {
    if (brightness_pct <= 20u) brightness_pct = 40u;
    else if (brightness_pct <= 40u) brightness_pct = 70u;
    else if (brightness_pct <= 70u) brightness_pct = 100u;
    else brightness_pct = 20u;
    same_save_settings();
}

bool same_night_mode(void) { return night_mode; }
void same_toggle_night_mode(void) { night_mode = !night_mode; same_save_settings(); }

void same_clock_set(uint8_t hh, uint8_t mm, uint32_t now_ms) {
    if (hh > 23u) hh = 0u;
    if (mm > 59u) mm = 0u;
    clock_base_sec = (uint32_t)hh * 3600u + (uint32_t)mm * 60u;
    clock_base_ms = now_ms;
    same_save_settings();
}

void same_clock_get(uint32_t now_ms, uint8_t *hh, uint8_t *mm, uint8_t *ss) {
    uint32_t el_s = (now_ms >= clock_base_ms) ? ((now_ms - clock_base_ms) / 1000u) : 0u;
    uint32_t tot = (clock_base_sec + el_s) % 86400u;
    if (hh) *hh = (uint8_t)(tot / 3600u);
    if (mm) *mm = (uint8_t)((tot % 3600u) / 60u);
    if (ss) *ss = (uint8_t)(tot % 60u);
}

uint8_t same_afsk_quality_pct(void) {
    uint32_t pct = (afsk_quality_accum * 100u) / 1000u;
    return (pct > 100u) ? 100u : (uint8_t)pct;
}

bool same_dual_watch_enabled(void) { return dual_watch_on; }
void same_toggle_dual_watch(void) { dual_watch_on = !dual_watch_on; same_save_settings(); }
uint32_t same_dual_watch_hz(void) { return dual_watch_hz; }
void same_set_dual_watch_hz(uint32_t hz) {
    if (hz < 7u) { dual_watch_hz = hz; same_save_settings(); }
}

uint8_t same_county_tally_count(void) { return county_tally_cnt; }
const same_county_tally_t *same_county_tally_get(uint8_t idx) {
    return (idx < county_tally_cnt) ? &county_tally[idx] : NULL;
}
void same_county_tally_reset(void) { county_tally_cnt = 0; }

bool same_eom_enabled(void) { return enable_eom; }
void same_toggle_eom(void) { enable_eom = !enable_eom; same_save_settings(); }
bool same_is_receiving_burst(uint32_t now_ms) {
    return (synced && ab_streak >= 2u) || (tone_1050_hits > 350u) || (last_burst_activity_ms != 0u && (now_ms - last_burst_activity_ms) < 4000u);
}

uint32_t same_bcast_fm_hz(void) { return saved_bcast_fm_hz; }
void same_set_bcast_fm_hz(uint32_t hz) {
    if (hz >= 87500000u && hz <= 108000000u) { saved_bcast_fm_hz = hz; same_save_settings(); }
}
