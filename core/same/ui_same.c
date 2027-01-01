#include "radio/beep.h"
#include "ui_same.h"
#include "same_rx.h"
#include "us_same_geo.h"
#include "ui/gfx.h"
#include "ui/font.h"
#include "hal_time.h"
extern void ui_brightness_override(uint8_t pct);
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const font_t font_6x12;
extern const font_t font_8x16;
extern const font_t font_12x24;

static const uint32_t NOAA_FREQS[7] = {
    162400000u, 162425000u, 162450000u, 162475000u,
    162500000u, 162525000u, 162550000u
};
static bool booted_tuned = false;

static bool menu_open = false;
static uint8_t menu_idx = 0;
static bool watchlist_open = false;
static uint8_t watchlist_idx = 0;
static bool scanlist_open = false;
static uint8_t scanlist_idx = 0;
static bool signal_open = false;
static bool best_wx_sweeping = false;
static uint8_t best_wx_step = 0;
static uint32_t best_wx_step_ms = 0;
static int16_t wx_rssi_table[7] = {-135, -135, -135, -135, -135, -135, -135};
static uint8_t best_wx_winner = 6;
static bool tally_open = false;
static uint8_t tally_idx = 0;
static bool editing_clock = false;
static char clock_edit_buf[5] = "1022";
static uint8_t clock_edit_pos = 0;
static bool editing_dual = false;
static char dual_edit_buf[7] = "146520";
static uint8_t dual_edit_pos = 0;
static uint32_t dual_last_flip_ms = 0;
static bool dual_on_secondary = false;
static bool bcast_fm_mode = false;
static bool bcast_fm_muted = false;
static bool pre_alert_bcast_fm = false;
static bool pre_alert_monitor = false;
static bool user_monitor_pref = false;
static bool pre_fm_monitor = false;
static uint32_t fm_wx_poll_ms = 0;
static bool fm_wx_checking = false;
static uint8_t fm_wx_check_toggle = 0;
static bool hdr_flash_state = true;
static uint32_t hdr_flash_last_ms = 0;
static uint32_t bcast_fm_hz = 98500000u;
static char bcast_entry[6] = "";
static uint8_t bcast_entry_len = 0;
static bool editing_fips = false;
static char fips_edit_buf[7] = "012105";
static uint8_t fips_edit_pos = 0;

static bool hist_open = false;
static uint8_t hist_idx = 0;
static bool hist_detail = false;

static uint32_t weak_since_ms = 0;
static uint32_t last_scan_step_ms = 0;
static bool scanning_wx = false;
static bool prev_sig_ok = false;
static uint32_t sig_acquired_ms = 0;

static uint32_t active_alert_ms = 0;
static bool was_alert_active = false;
static bool alert_silenced = false;
static uint32_t boot_splash_start_ms = 0;
static bool boot_splash_done = false;

static void draw_line(int x0, int y0, int x1, int y1, color_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (x0 >= 0 && x0 < 220 && y0 >= 0 && y0 < 310) gfx_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void format_duration_human(const char *hhmm, char *out, size_t cap) {
    if (!hhmm || strlen(hhmm) < 4) { snprintf(out, cap, "Unknown"); return; }
    int hh = (hhmm[0] - '0') * 10 + (hhmm[1] - '0');
    int mm = (hhmm[2] - '0') * 10 + (hhmm[3] - '0');
    if (hh < 0 || mm < 0) { snprintf(out, cap, "+%s", hhmm); return; }
    if (hh > 0 && mm > 0) snprintf(out, cap, "%d %s %d Min", hh, (hh == 1) ? "Hour" : "Hours", mm);
    else if (hh > 0) snprintf(out, cap, "%d %s", hh, (hh == 1) ? "Hour" : "Hours");
    else if (mm > 0) snprintf(out, cap, "%d %s", mm, (mm == 1) ? "Minute" : "Minutes");
    else snprintf(out, cap, "Until Cancelled");
}

static void draw_hazard_icon(const char *eee, int x, int y, color_t accent, color_t bg) {
    gfx_round_fill(x, y, 34, 34, bg);
    gfx_rect(x, y, 34, 34, accent);
    int cx = x + 17, cy = y + 17;

    if (strncmp(eee, "BLU", 3) == 0 || strncmp(eee, "LEW", 3) == 0) {
        /* Crisp, Centered Police Officer Cap + Badge + Face + Collar Emblem */
        gfx_fill(cx - 5, y + 4, 10, 2, accent);
        gfx_fill(cx - 9, y + 6, 18, 2, accent);
        gfx_fill(cx - 11, y + 8, 22, 3, accent);
        gfx_fill(cx - 2, y + 7, 4, 3, bg);        /* Cap shield */
        gfx_hline(cx - 10, y + 11, 20, bg);      /* Cap band */
        gfx_fill(cx - 10, y + 12, 20, 2, accent);/* Visor brim */
        gfx_round_fill(cx - 6, y + 15, 12, 8, accent); /* Face */
        gfx_fill(cx - 4, y + 17, 3, 2, bg);      /* Left glass */
        gfx_fill(cx + 1, y + 17, 3, 2, bg);      /* Right glass */
        gfx_round_fill(cx - 11, y + 24, 22, 6, accent); /* Uniform shoulders */
        gfx_fill(cx + 4, y + 25, 3, 3, bg);      /* Chest badge */
    } else if (strncmp(eee, "TOR", 3) == 0 || strncmp(eee, "TOA", 3) == 0) {
        gfx_fill(x + 5, y + 5, 24, 2, accent);
        gfx_fill(x + 7, y + 8, 21, 2, accent);
        gfx_fill(x + 6, y + 12, 18, 2, accent);
        gfx_fill(x + 10, y + 15, 14, 2, accent);
        gfx_fill(x + 12, y + 19, 11, 2, accent);
        gfx_fill(x + 14, y + 22, 7, 2, accent);
        gfx_fill(x + 15, y + 26, 5, 2, accent);
        gfx_fill(x + 14, y + 29, 3, 2, accent);
    } else if (strncmp(eee, "SVR", 3) == 0 || strncmp(eee, "SVA", 3) == 0 || strncmp(eee, "SVS", 3) == 0) {
        gfx_round_fill(x + 8, y + 5, 18, 8, accent);
        gfx_round_fill(x + 5, y + 9, 24, 6, accent);
        draw_line(x + 17, y + 15, x + 11, y + 22, accent);
        draw_line(x + 18, y + 15, x + 12, y + 22, accent);
        draw_line(x + 19, y + 15, x + 13, y + 22, accent);
        gfx_fill(x + 11, y + 21, 11, 2, accent);
        draw_line(x + 19, y + 22, x + 13, y + 30, accent);
        draw_line(x + 20, y + 22, x + 14, y + 30, accent);
    } else if (strncmp(eee, "BHW", 3) == 0 || strncmp(eee, "CHW", 3) == 0 || strncmp(eee, "HMW", 3) == 0 ||
               strncmp(eee, "NUW", 3) == 0 || strncmp(eee, "RHW", 3) == 0 || strncmp(eee, "DEW", 3) == 0) {
        gfx_rect(cx - 2, cy - 2, 5, 5, accent);
        gfx_round_fill(cx - 3, y + 5, 7, 7, accent);
        gfx_round_fill(x + 5, y + 21, 7, 7, accent);
        gfx_round_fill(x + 22, y + 21, 7, 7, accent);
        draw_line(cx, cy, cx, y + 9, accent);
        draw_line(cx, cy, x + 9, y + 24, accent);
        draw_line(cx, cy, x + 25, y + 24, accent);
    } else if (strncmp(eee, "FRW", 3) == 0 || strncmp(eee, "FWW", 3) == 0 || strncmp(eee, "FWA", 3) == 0 ||
               strncmp(eee, "IFW", 3) == 0 || strncmp(eee, "AFW", 3) == 0 || strncmp(eee, "AFY", 3) == 0) {
        /* Detailed 3-Tongue Layered Flame + Carved Inner Teardrop Core */
        for (int dy = 0; dy < 18; dy++) {
            int hw = 1 + (dy * 7) / 18;
            int lean = (dy < 6) ? (2 - dy / 3) : 0;
            gfx_hline(cx - hw + lean, y + 4 + dy, hw * 2 + 1, accent);
        }
        for (int dy = 0; dy < 12; dy++) {
            int hw = 1 + (dy * 4) / 12;
            gfx_hline(cx - 7 - hw / 2, y + 12 + dy, hw * 2, accent);
            gfx_hline(cx + 6 - hw / 2, y + 11 + dy, hw * 2, accent);
        }
        gfx_round_fill(cx - 10, y + 19, 20, 11, accent);
        for (int dy = 0; dy < 9; dy++) {
            int hw = 1 + (dy * 4) / 9;
            gfx_hline(cx - hw, y + 18 + dy, hw * 2 + 1, bg);
        }
        gfx_round_fill(cx - 4, y + 24, 9, 5, bg);
    } else if (strncmp(eee, "EQW", 3) == 0 || strncmp(eee, "VOW", 3) == 0 || strncmp(eee, "VOA", 3) == 0 ||
               strncmp(eee, "LSW", 3) == 0 || strncmp(eee, "AV", 2) == 0 || strncmp(eee, "DB", 2) == 0) {
        for (int dy = 0; dy < 20; dy++) {
            int hw = 1 + (dy * 12) / 20;
            gfx_hline(cx - hw, y + 7 + dy, hw * 2, accent);
        }
        draw_line(cx, y + 9, cx - 3, y + 16, bg);
        draw_line(cx - 3, y + 16, cx + 2, y + 21, bg);
        draw_line(cx + 2, y + 21, cx - 2, y + 27, bg);
    } else if (strncmp(eee, "HW", 2) == 0 || strncmp(eee, "EW", 2) == 0 || strncmp(eee, "WI", 2) == 0 ||
               strncmp(eee, "LW", 2) == 0 || strncmp(eee, "GL", 2) == 0 || strncmp(eee, "SR", 2) == 0) {
        gfx_hline(x + 5, y + 10, 20, accent);
        gfx_hline(x + 5, y + 11, 20, accent);
        gfx_rect(x + 23, y + 6, 5, 5, accent);
        gfx_hline(x + 4, y + 17, 24, accent);
        gfx_hline(x + 4, y + 18, 24, accent);
        gfx_rect(x + 26, y + 13, 5, 5, accent);
        gfx_hline(x + 6, y + 24, 17, accent);
        gfx_hline(x + 6, y + 25, 17, accent);
        gfx_rect(x + 21, y + 25, 5, 5, accent);
    } else if (strncmp(eee, "IBW", 3) == 0) {
        draw_line(x + 16, y + 5, x + 8, y + 17, accent);
        draw_line(x + 17, y + 5, x + 9, y + 17, accent);
        draw_line(x + 17, y + 5, x + 25, y + 17, accent);
        draw_line(x + 18, y + 5, x + 26, y + 17, accent);
        gfx_hline(x + 4, y + 18, 26, accent);
        draw_line(x + 7, y + 20, x + 12, y + 29, accent);
        draw_line(x + 27, y + 20, x + 22, y + 29, accent);
        gfx_hline(x + 12, y + 29, 11, accent);
    } else if (strncmp(eee, "HU", 2) == 0 || strncmp(eee, "HL", 2) == 0 ||
               strncmp(eee, "TR", 2) == 0 || strncmp(eee, "TY", 2) == 0) {
        gfx_rect(cx - 5, cy - 5, 10, 10, accent);
        gfx_rect(cx - 4, cy - 4, 8, 8, accent);
        draw_line(cx - 4, cy - 5, x + 23, y + 5, accent);
        draw_line(cx - 3, cy - 6, x + 26, y + 6, accent);
        draw_line(cx + 4, cy + 5, x + 11, y + 29, accent);
        draw_line(cx + 3, cy + 6, x + 8, y + 28, accent);
    } else if (strncmp(eee, "FF", 2) == 0 || strncmp(eee, "FL", 2) == 0 || strncmp(eee, "CF", 2) == 0 ||
               strncmp(eee, "SS", 2) == 0 || strncmp(eee, "TS", 2) == 0 || strncmp(eee, "SM", 2) == 0 ||
               strncmp(eee, "SU", 2) == 0 || strncmp(eee, "RP", 2) == 0 || strncmp(eee, "BH", 2) == 0 ||
               strncmp(eee, "LSA", 3) == 0 || strncmp(eee, "LSS", 3) == 0 || strncmp(eee, "LSY", 3) == 0) {
        static const int8_t wv[24] = {0,0,1,2,3,3,2,1,0,0,0,0,1,2,3,3,2,1,0,0,0,0,1,2};
        for (int row = 0; row < 3; row++) {
            int wy = y + 7 + row * 8;
            for (int dx = 0; dx < 24; dx++) {
                gfx_pixel(x + 5 + dx, wy + wv[dx], accent);
                gfx_pixel(x + 5 + dx, wy + wv[dx] + 1, accent);
            }
        }
    } else if (strncmp(eee, "BZ", 2) == 0 || strncmp(eee, "WS", 2) == 0 || strncmp(eee, "WW", 2) == 0 ||
               strncmp(eee, "IS", 2) == 0 || strncmp(eee, "SQ", 2) == 0 || strncmp(eee, "LEA", 3) == 0 ||
               strncmp(eee, "LEY", 3) == 0 || strncmp(eee, "FZ", 2) == 0 || strncmp(eee, "FRY", 3) == 0 ||
               strncmp(eee, "HZ", 2) == 0 || strncmp(eee, "WC", 2) == 0 || strncmp(eee, "EC", 2) == 0 ||
               strncmp(eee, "FSW", 3) == 0) {
        gfx_vline(cx, y + 5, 25, accent);
        gfx_hline(x + 5, cy, 25, accent);
        draw_line(x + 8, y + 8, x + 26, y + 26, accent);
        draw_line(x + 26, y + 8, x + 8, y + 26, accent);
        gfx_hline(cx - 3, y + 7, 7, accent);
        gfx_hline(cx - 3, y + 27, 7, accent);
        gfx_vline(x + 7, cy - 3, 7, accent);
        gfx_vline(x + 27, cy - 3, 7, accent);
    } else {
        for (int dy = 0; dy < 24; dy++) {
            int hw = 1 + (dy * 13) / 24;
            gfx_hline(cx - hw, y + 5 + dy, hw * 2, accent);
        }
        gfx_fill(cx - 1, y + 12, 3, 9, bg);
        gfx_fill(cx - 1, y + 23, 3, 3, bg);
    }
}

static void draw_conus_shape(int bx, int by, int bw, int bh, color_t fg) {
    static const int8_t pts[][2] = {
        {8,18},{11,17},{12,20},{14,18},{15,21},{22,21},{30,21},{39,21},{48,21},
        {55,21},{58,24},{62,23},{65,24},{68,27},{70,26},{71,28},{73,27},{74,30},
        {72,33},{73,35},{76,34},{77,31},{75,28},{77,27},{79,28},{81,27},{84,25},
        {87,22},{89,18},{91,14},{93,14},{95,18},{95,21},{92,24},{90,27},{89,30},
        {91,31},{89,33},{87,34},{86,37},{85,40},{84,42},{84,45},{82,47},{81,50},
        {78,53},{76,56},{75,59},{77,64},{79,70},{79,75},{77,77},{75,74},{73,68},
        {72,62},{70,59},{67,59},{64,61},{61,63},{59,64},{57,62},{54,62},{51,64},
        {48,68},{47,74},{46,78},{44,77},{41,72},{39,67},{36,65},{33,66},{30,62},
        {27,60},{24,60},{20,58},{16,57},{13,55},{11,51},{10,46},{9,41},{8,36},
        {8,31},{8,26},{9,21},{8,18}
    };
    int n = (int)(sizeof(pts) / sizeof(pts[0]));
    int pad = 3;
    int iw = bw - pad * 2, ih = bh - pad * 2;
    for (int i = 0; i < n - 1; i++) {
        int x0 = bx + pad + (pts[i][0] * iw) / 100;
        int y0 = by + pad + (pts[i][1] * ih) / 100;
        int x1 = bx + pad + (pts[i + 1][0] * iw) / 100;
        int y1 = by + pad + (pts[i + 1][1] * ih) / 100;
        draw_line(x0, y0, x1, y1, fg);
    }
}

static void draw_multi_county_shape(const same_message_t *m, int bx, int by, int bw, int bh, color_t fg, color_t card_bg) {
    gfx_round_fill(bx, by, bw, bh, card_bg);
    gfx_rect(bx, by, bw, bh, fg);
    if (!m || m->fips_count == 0) return;
    if (strcmp(m->fips[0], "000000") == 0) {
        draw_conus_shape(bx, by, bw, bh, fg);
        return;
    }

    const same_geo_entry_t *geos[16];
    uint8_t gcnt = 0;
    int32_t min_lon = 32767, max_lon = -32768, min_lat = 32767, max_lat = -32768;

    for (uint8_t i = 0; i < m->fips_count && i < 16; i++) {
        const same_geo_entry_t *g = same_geo_lookup_fips(m->fips[i]);
        if (!g || g->pt_count < 2) continue;
        geos[gcnt++] = g;
        if (g->min_lon < min_lon) min_lon = g->min_lon;
        if (g->max_lon > max_lon) max_lon = g->max_lon;
        if (g->min_lat < min_lat) min_lat = g->min_lat;
        if (g->max_lat > max_lat) max_lat = g->max_lat;
    }
    if (gcnt == 0) {
        int qw = gfx_text_width(&font_12x24, "?");
        gfx_text(&font_12x24, bx + (bw - qw) / 2, by + (bh - 24) / 2, "?", fg);
        return;
    }

    int32_t mid_lat_deg = (min_lat + max_lat) / 200;
    int32_t cos_q8 = 256 - (mid_lat_deg * mid_lat_deg) / 28;
    if (cos_q8 < 64) cos_q8 = 64;

    int32_t w_scaled = ((max_lon - min_lon) * cos_q8) >> 8;
    int32_t h_scaled = (max_lat - min_lat);
    int32_t span = (w_scaled > h_scaled) ? w_scaled : h_scaled;
    if (span < 1) span = 1;

    int32_t off_x = (span - w_scaled) / 2;
    int32_t off_y = (span - h_scaled) / 2;
    int pad = 4;
    int side = ((bw < bh) ? bw : bh) - pad * 2;
    int ox = bx + (bw - side) / 2;
    int oy = by + (bh - side) / 2;

    for (uint8_t k = 0; k < gcnt; k++) {
        const same_geo_entry_t *g = geos[k];
        const same_geo_pt_t *pts = same_geo_points(g);
        if (!pts) continue;
        int32_t gw = (int32_t)g->max_lon - (int32_t)g->min_lon;
        int32_t gh = (int32_t)g->max_lat - (int32_t)g->min_lat;
        int fx = 0, fy = 0, px0 = 0, py0 = 0;

        for (uint16_t i = 0; i < g->pt_count; i++) {
            int32_t lon = (int32_t)g->min_lon + ((int32_t)pts[i].x * gw) / 255;
            int32_t lat = (int32_t)g->min_lat + ((int32_t)pts[i].y * gh) / 255;
            int32_t sx = off_x + (((lon - min_lon) * cos_q8) >> 8);
            int32_t sy = off_y + (lat - min_lat);
            int px = ox + (int)((sx * side) / span);
            int py = oy + side - (int)((sy * side) / span);
            if (i == 0) { fx = px; fy = py; }
            else draw_line(px0, py0, px, py, fg);
            px0 = px; py0 = py;
        }
        if (g->pt_count >= 3) draw_line(px0, py0, fx, fy, fg);
    }
}

static color_t ui_c_bar(void)  { return same_night_mode() ? RGB565(0x22, 0x00, 0x00) : RGB565(0x18, 0x18, 0x18); }
static color_t ui_c_card(void) { return same_night_mode() ? RGB565(0x16, 0x00, 0x00) : RGB565(0x12, 0x12, 0x12); }
static color_t ui_c_pill(void) { return same_night_mode() ? RGB565(0x38, 0x00, 0x00) : RGB565(0x34, 0x34, 0x34); }
static color_t ui_c_fg(void)   { return same_night_mode() ? RGB565(0xE0, 0x28, 0x28) : RGB565(0xFF, 0xFF, 0xFF); }
static color_t ui_c_sub(void)  { return same_night_mode() ? RGB565(0x98, 0x1C, 0x1C) : RGB565(0xB8, 0xB8, 0xB8); }

static const char *sev_filter_str(void) {
    switch (same_min_severity()) {
        case SAME_SEV_WARNING:  return "WARNING ONLY";
        case SAME_SEV_WATCH:    return "WATCH + WARN";
        case SAME_SEV_ADVISORY: return "ADVISORY+";
        default:                return "ALL (TEST+)";
    }
}

static const char *audio_mode_str(void) {
    switch (same_audio_mode()) {
        case 1:  return "TONE ONLY";
        case 2:  return "SILENT VISUAL";
        default: return "SIREN + VOICE";
    }
}

static void draw_scrolling_text(const font_t *f, int x, int y, int avail_w, int h,
                                const char *txt, color_t fg, uint32_t now) {
    int tw = gfx_text_width(f, txt);
    gfx_clip(x, y - 1, avail_w, h);
    if (tw <= avail_w) {
        gfx_text(f, x, y, txt, fg);
    } else {
        int gap = 36;
        int cycle = tw + gap;
        uint32_t sp_div = (same_scroll_speed() == 0u) ? 50u : ((same_scroll_speed() == 2u) ? 16u : 33u);
        int shift = (int)((now / sp_div) % (uint32_t)cycle);
        gfx_text(f, x - shift, y, txt, fg);
        gfx_text(f, x - shift + cycle, y, txt, fg);
    }
    gfx_clip_off();
}

static void draw_alert_card(const same_message_t *m, int w, int h, uint32_t now, bool is_hist) {
    color_t bg = RGB565(0x06, 0x26, 0x12), card = RGB565(0x0C, 0x42, 0x20);
    color_t hdr_on = RGB565(0x10, 0x98, 0x44), hdr_off = RGB565(0x08, 0x48, 0x20);
    color_t accent = RGB565(0x80, 0xFF, 0xB0);
    const char *sev_label = "TEST ALERT";
    uint32_t period_ms = 850u;

    if (m->severity == SAME_SEV_WARNING) {
        bg = RGB565(0x24, 0x00, 0x00); card = RGB565(0x48, 0x00, 0x00);
        hdr_on = RGB565(0xE0, 0x00, 0x00); hdr_off = RGB565(0x52, 0x00, 0x00);
        accent = RGB565(0xFF, 0xFF, 0xFF); sev_label = "WARNING"; period_ms = 180u;
    } else if (m->severity == SAME_SEV_WATCH) {
        bg = RGB565(0x28, 0x10, 0x00); card = RGB565(0x58, 0x24, 0x00);
        hdr_on = RGB565(0xE8, 0x62, 0x00); hdr_off = RGB565(0x5E, 0x26, 0x00);
        accent = RGB565(0xFF, 0xFF, 0xFF); sev_label = "WATCH"; period_ms = 320u;
    } else if (m->severity == SAME_SEV_ADVISORY) {
        bg = RGB565(0x26, 0x1E, 0x00); card = RGB565(0x52, 0x42, 0x00);
        hdr_on = RGB565(0xD8, 0xA8, 0x00); hdr_off = RGB565(0x58, 0x44, 0x00);
        accent = RGB565(0xFF, 0xFF, 0xFF); sev_label = "ADVISORY"; period_ms = 520u;
    }

    if (is_hist) {
        hdr_flash_state = true;
    } else if ((now - hdr_flash_last_ms) >= period_ms) {
        hdr_flash_last_ms = now;
        hdr_flash_state = !hdr_flash_state;
    }
    color_t hdr_bg = hdr_flash_state ? hdr_on : hdr_off;

    gfx_clear(bg);
    gfx_fill(0, 0, w, 32, hdr_bg);
    gfx_text(&font_8x16, 8, 8, sev_label, RGB565(0xFF, 0xFF, 0xFF));
    char right_hdr[20];
    if (is_hist) {
        snprintf(right_hdr, sizeof(right_hdr), "%s LOG", m->org);
    } else {
        uint32_t el = (now >= active_alert_ms) ? (now - active_alert_ms) : 0u;
        uint32_t rem_s = (el < 180000u) ? ((180000u - el) / 1000u) : 0u;
        snprintf(right_hdr, sizeof(right_hdr), "%s %lu:%02lu", m->org,
                 (unsigned long)(rem_s / 60u), (unsigned long)(rem_s % 60u));
    }
    gfx_text(&font_6x12, w - gfx_text_width(&font_6x12, right_hdr) - 8, 10, right_hdr, RGB565(0xFF, 0xFF, 0xFF));

    gfx_round_fill(6, 35, w - 12, 42, card);
    draw_hazard_icon(m->event, 10, 39, accent, bg);
    const char *ename = same_event_name(m->event);
    int title_avail = w - 58;
    draw_scrolling_text(&font_9x18, 50, 47, title_avail, 20, ename, RGB565(0xFF, 0xFF, 0xFF), now);

    gfx_round_fill(6, 81, w - 12, 107, card);
    gfx_text(&font_6x12, 14, 87, "EVENT CODE", accent);
    gfx_text(&font_8x16, 14, 100, m->event, RGB565(0xFF, 0xFF, 0xFF));

    gfx_text(&font_6x12, 14, 121, "ORIGINATOR", accent);
    gfx_text(&font_8x16, 14, 134, m->callsign, RGB565(0xFF, 0xFF, 0xFF));

    gfx_text(&font_6x12, 14, 153, "AFFECTED", accent);
    char zcnt[20];
    if (strcmp(m->event, "1050") == 0) snprintf(zcnt, sizeof(zcnt), "TONE ONLY");
    else snprintf(zcnt, sizeof(zcnt), "%u %s", (unsigned)m->fips_count, (m->fips_count == 1) ? "ZONE" : "ZONES");
    gfx_text(&font_6x12, 14, 166, zcnt, RGB565(0xFF, 0xFF, 0xFF));

    int bx = w - 116, by = 83, bw = 104, bh = 103;
    if (strcmp(m->event, "1050") == 0) {
        gfx_round_fill(bx, by, bw, bh, bg);
        gfx_rect(bx, by, bw, bh, accent);
        int w1 = gfx_text_width(&font_8x16, "1050 Hz");
        int w2 = gfx_text_width(&font_6x12, "NWS TONE");
        gfx_text(&font_8x16, bx + (bw - w1) / 2, by + 34, "1050 Hz", accent);
        gfx_text(&font_6x12, bx + (bw - w2) / 2, by + 58, "NWS TONE", RGB565(0xFF, 0xFF, 0xFF));
    } else {
        draw_multi_county_shape(m, bx, by, bw, bh, accent, bg);
    }

    gfx_round_fill(6, 192, w - 12, 40, card);
    gfx_text(&font_6x12, 14, 197, "AFFECTED AREAS", accent);
    if (strcmp(m->event, "1050") == 0) {
        gfx_text(&font_6x12, 14, 212, "UNCODED 1050HZ ATTENTION SIGNAL", RGB565(0xFF, 0xFF, 0xFF));
    } else if (m->fips_count > 0) {
        static char ticker[256];
        size_t pos = 0;
        ticker[0] = 0;
        for (uint8_t i = 0; i < m->fips_count && i < 16; i++) {
            const same_geo_entry_t *g = same_geo_lookup_fips(m->fips[i]);
            static char nbuf[36];
            const char *nm = (strcmp(m->fips[i], "000000") == 0) ? "CONTINENTAL UNITED STATES (CONUS)" : (g ? same_geo_unpack_name(g, nbuf, sizeof(nbuf)) : "UNKNOWN");
            int n = snprintf(ticker + pos, sizeof(ticker) - pos, "%s%s", (i > 0) ? "  |  " : "", nm);
            if (n < 0 || (size_t)n >= sizeof(ticker) - pos) break;
            pos += (size_t)n;
        }
        draw_scrolling_text(&font_6x12, 14, 212, w - 28, 15, ticker, RGB565(0xFF, 0xFF, 0xFF), now);
    } else {
        gfx_text(&font_6x12, 14, 212, "UNKNOWN", RGB565(0xFF, 0xFF, 0xFF));
    }

    int half = (w - 16) / 2;
    gfx_round_fill(6, 236, half, 40, card);
    gfx_text(&font_6x12, 12, 241, "DURATION", accent);
    char dur_h[28];
    format_duration_human(m->duration, dur_h, sizeof(dur_h));
    gfx_text(&font_6x12, 12, 256, dur_h, RGB565(0xFF, 0xFF, 0xFF));

    gfx_round_fill(10 + half, 236, w - 16 - half, 40, card);
    gfx_text(&font_6x12, 16 + half, 241, "AFFECTED FIPS", accent);
    if (strcmp(m->event, "1050") == 0 || m->fips_count == 0) {
        gfx_text(&font_6x12, 16 + half, 256, "UNAVAILABLE", RGB565(0xFF, 0xFF, 0xFF));
    } else {
        static char fips_ticker[160];
        size_t fpos = 0;
        fips_ticker[0] = 0;
        for (uint8_t i = 0; i < m->fips_count && i < 16; i++) {
            int n = snprintf(fips_ticker + fpos, sizeof(fips_ticker) - fpos, "%s%s", (i > 0) ? "  |  " : "", m->fips[i]);
            if (n < 0 || (size_t)n >= sizeof(fips_ticker) - fpos) break;
            fpos += (size_t)n;
        }
        draw_scrolling_text(&font_6x12, 16 + half, 256, w - 28 - half, 15, fips_ticker, RGB565(0xFF, 0xFF, 0xFF), now);
    }

    gfx_fill(0, h - 28, w, 28, 0);
    const char *foot = is_hist ? "PRESS # TO RETURN TO LOG" : "*: SILENCE AUDIO   #: STANDBY";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, foot)) / 2, h - 20, foot, RGB565(0xFF, 0xFF, 0xFF));
}

static void draw_history_view(int w, int h, uint32_t now) {
    uint8_t cnt = same_history_count();
    if (hist_detail && hist_idx < cnt) {
        draw_alert_card(same_history_get(hist_idx), w, h, now, true);
        return;
    }
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "ALERT HISTORY (%u/%u)", (unsigned)cnt, SAME_HISTORY_MAX);
    gfx_text(&font_8x16, 10, 8, hdr, ui_c_fg());

    if (cnt == 0) {
        gfx_round_fill(10, 44, w - 20, 64, ui_c_card());
        gfx_text(&font_8x16, 22, 56, "NO ALERTS LOGGED", ui_c_fg());
        gfx_text(&font_6x12, 22, 80, "Decoded alerts appear here.", ui_c_sub());
    } else {
        uint8_t top = (hist_idx >= 8) ? (uint8_t)(hist_idx - 7u) : 0u;
        for (uint8_t row_i = 0; row_i < 8 && (top + row_i) < cnt; row_i++) {
            uint8_t i = (uint8_t)(top + row_i);
            const same_message_t *hm = same_history_get(i);
            const same_geo_entry_t *hg = (hm->fips_count > 0) ? same_geo_lookup_fips(hm->fips[0]) : NULL;
            char row[48], fit[44], nbuf[36];
            const char *lbl = (strcmp(hm->event, "1050") == 0) ? "1050HZ TONE" :
                              (hg ? same_geo_unpack_name(hg, nbuf, sizeof(nbuf)) : hm->fips[0]);
            snprintf(row, sizeof(row), "%u. %s%s - %s", (unsigned)(i + 1), hm->event, same_voice_has_recording(i) ? " [REC]" : "", lbl);
            gfx_text_fit(&font_6x12, row, w - 24, fit, sizeof(fit));
            int y = 38 + row_i * 30;
            bool sel = (i == hist_idx);
            gfx_round_fill(6, y, w - 12, 26, sel ? ui_c_pill() : ui_c_card());
            color_t tag = (hm->severity == SAME_SEV_WARNING) ? RGB565(0xFF, 0x50, 0x50) :
                          (hm->severity == SAME_SEV_WATCH) ? RGB565(0xFF, 0x98, 0x20) :
                          (hm->severity == SAME_SEV_ADVISORY) ? RGB565(0xFF, 0xE0, 0x40) : RGB565(0x40, 0xE8, 0x80);
            gfx_fill(8, y + 3, 4, 20, tag);
            gfx_text(&font_6x12, 16, y + 7, fit, sel ? ui_c_fg() : ui_c_sub());
        }
    }
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 10, h - 20, "OK: Inspect Map    #: Back", ui_c_fg());
}

static void draw_fips_editor(int w, int h, uint8_t slot) {
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "EDIT WATCHLIST #%u", (unsigned)(slot + 1));
    gfx_text(&font_8x16, 10, 8, hdr, ui_c_fg());

    gfx_round_fill(10, 42, w - 20, 152, ui_c_card());
    gfx_text(&font_8x16, 20, 52, "ENTER 6-DIGIT FIPS:", ui_c_fg());
    char disp[16];
    snprintf(disp, sizeof(disp), "[ %s ]", fips_edit_buf);
    gfx_text(&font_12x24, 30, 80, disp, ui_c_fg());
    gfx_fill(54 + fips_edit_pos * 12, 108, 10, 3, RGB565(0xFF, 0xC0, 0x00));
    const same_geo_entry_t *g = same_geo_lookup_fips(fips_edit_buf);
    static char nbuf[36];
    gfx_text(&font_6x12, 20, 124, g ? same_geo_unpack_name(g, nbuf, sizeof(nbuf)) : "UNKNOWN FIPS / ZONE",
             g ? ui_c_fg() : RGB565(0xFF, 0x80, 0x80));
    gfx_text(&font_6x12, 20, 148, "0-9: Digit   *: Backspace", ui_c_sub());
    gfx_text(&font_6x12, 20, 166, "OK: Save     #: Cancel", ui_c_sub());
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 10, h - 20, "OK: Save FIPS     #: Cancel", ui_c_fg());
}

static void draw_watchlist_view(int w, int h) {
    if (editing_fips) { draw_fips_editor(w, h, watchlist_idx); return; }
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "FIPS WATCHLIST (%u/6)", (unsigned)same_watchlist_active_count());
    gfx_text(&font_8x16, 10, 8, hdr, ui_c_fg());

    for (uint8_t i = 0; i < SAME_WATCHLIST_MAX; i++) {
        int y = 40 + i * 38;
        bool sel = (i == watchlist_idx);
        gfx_round_fill(6, y, w - 12, 33, sel ? ui_c_pill() : ui_c_card());
        if (sel) gfx_fill(8, y + 4, 4, 25, ui_c_fg());
        const char *f6 = same_watchlist_get(i);
        char line1[44], line2[44], nbuf[36];
        if (strlen(f6) == 6) {
            const same_geo_entry_t *g = same_geo_lookup_fips(f6);
            snprintf(line1, sizeof(line1), "Slot %u%s: %s", (unsigned)(i + 1), (i == 0) ? " (Primary)" : "", f6);
            gfx_text_fit(&font_6x12, g ? same_geo_unpack_name(g, nbuf, sizeof(nbuf)) : "Custom FIPS Zone", w - 28, line2, sizeof(line2));
        } else {
            snprintf(line1, sizeof(line1), "Slot %u: [EMPTY]", (unsigned)(i + 1));
            snprintf(line2, sizeof(line2), "OK: Add county / marine FIPS");
        }
        gfx_text(&font_6x12, 16, y + 4, line1, ui_c_fg());
        gfx_text(&font_6x12, 16, y + 18, line2, ui_c_sub());
    }
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 8, h - 20, "OK: Edit  *: Clear  #: Back", ui_c_fg());
}

static void draw_scanlist_view(int w, int h) {
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    gfx_text(&font_8x16, 10, 8, "WX SCAN LIST (CH 1-7)", ui_c_fg());
    uint8_t mask = same_wx_scan_mask();
    for (uint8_t i = 0; i < 7; i++) {
        int y = 38 + i * 33;
        bool sel = (i == scanlist_idx);
        bool en = (mask & (1u << i)) != 0;
        gfx_round_fill(6, y, w - 12, 29, sel ? ui_c_pill() : ui_c_card());
        if (sel) gfx_fill(8, y + 3, 4, 23, ui_c_fg());
        char row[44];
        snprintf(row, sizeof(row), "WX%u  %lu.%03lu MHz", (unsigned)(i + 1),
                 (unsigned long)(NOAA_FREQS[i] / 1000000u),
                 (unsigned long)((NOAA_FREQS[i] % 1000000u) / 1000u));
        gfx_text(&font_6x12, 16, y + 8, row, ui_c_fg());
        gfx_pill(&font_6x12, w - 48, y + 6, 17, en ? "ON" : "OFF",
                 en ? 0 : RGB565(0xB0, 0xB0, 0xB0), en ? ui_c_fg() : RGB565(0x24, 0x24, 0x24));
    }
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 10, h - 20, "OK: Toggle Ch      #: Back", ui_c_fg());
}

static int16_t wx_calibrated_dbm(const radio_view_t *view) {
    if (!view || view->rssi_dbm >= 0 || view->rssi_dbm <= -135) return -135;
    int16_t dbm = view->rssi_dbm;
    if (dbm < -132) dbm = -132;
    if (dbm > -45) dbm = -45;
    return dbm;
}

bool same_ptt_held = false;

static bool wx_carrier_present(const radio_view_t *view) {
    int16_t dbm = wx_calibrated_dbm(view);
    return (dbm >= -95);
}

static uint8_t wx_signal_bars(const radio_view_t *view) {
    int16_t dbm = wx_calibrated_dbm(view);
    if (!view || dbm < -100) return 0;
    if (dbm <= -96) return 1;
    if (dbm <= -91) return 2;
    if (dbm <= -86) return 3;
    if (dbm <= -81) return 4;
    return 5;
}

static void draw_signal_view(const radio_view_t *view, int w, int h, uint32_t now) {
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    gfx_text(&font_8x16, 10, 8, "SIGNAL & BEST WX", ui_c_fg());

    int16_t cdbm = wx_calibrated_dbm(view);
    bool sig_ok = wx_carrier_present(view);
    uint8_t afsk_q = same_afsk_quality_pct();
    const char *qual_lbl = !sig_ok ? "NO NOAA CARRIER" :
                           (cdbm >= -80 ? "STRONG / FULL QUIETING" :
                           (cdbm >= -90 ? "GOOD / CLEAN CARRIER" : "WEAK / MARGINAL SIGNAL"));

    gfx_round_fill(6, 36, w - 12, 68, ui_c_card());
    char rline[36];
    if (cdbm > -132) snprintf(rline, sizeof(rline), "SIG: %d dBm (WX%u)", (int)cdbm, (unsigned)(same_wx_idx() + 1u));
    else snprintf(rline, sizeof(rline), "SIG: NO CARRIER (WX%u)", (unsigned)(same_wx_idx() + 1u));
    gfx_text(&font_8x16, 14, 42, rline, ui_c_fg());
    gfx_text(&font_6x12, 14, 64, qual_lbl, sig_ok ? ui_c_fg() : ui_c_sub());

    char aline[36];
    snprintf(aline, sizeof(aline), "ACTIVE: %u   AFSK SNR: %u%%",
             same_is_alert_active() ? 1u : 0u, (unsigned)afsk_q);
    gfx_text(&font_6x12, 14, 82, aline, ui_c_sub());

    gfx_round_fill(6, 108, w - 12, 168, ui_c_card());
    gfx_text(&font_6x12, 14, 114, best_wx_sweeping ? "SWEEPING ALL 7 NOAA CH..." : "NOAA TRANSMITTER RANKING:", ui_c_fg());
    for (uint8_t i = 0; i < 7; i++) {
        int y = 132 + i * 20;
        bool is_win = (i == best_wx_winner && wx_rssi_table[i] > -130);
        if (is_win) gfx_fill(10, y - 1, w - 20, 17, ui_c_pill());
        char row[44];
        if (wx_rssi_table[i] > -130 && wx_rssi_table[i] < 0) {
            snprintf(row, sizeof(row), "WX%u %lu.%03lu: %d dBm%s", (unsigned)(i + 1),
                     (unsigned long)(NOAA_FREQS[i] / 1000000u),
                     (unsigned long)((NOAA_FREQS[i] % 1000000u) / 1000u),
                     (int)wx_rssi_table[i], is_win ? " [BEST]" : "");
        } else {
            snprintf(row, sizeof(row), "WX%u %lu.%03lu: ---", (unsigned)(i + 1),
                     (unsigned long)(NOAA_FREQS[i] / 1000000u),
                     (unsigned long)((NOAA_FREQS[i] % 1000000u) / 1000u));
        }
        gfx_text(&font_6x12, 16, y + 2, row, is_win ? ui_c_fg() : ui_c_sub());
    }

    (void)now;
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 8, h - 20, "OK: Find Best WX   #: Back", ui_c_fg());
}

static void draw_single_county_box(const same_geo_entry_t *g, int bx, int by, int bw, int bh, color_t fg, color_t bg) {
    gfx_round_fill(bx, by, bw, bh, bg);
    gfx_rect(bx, by, bw, bh, fg);
    if (!g || g->pt_count < 2) {
        gfx_text(&font_6x12, bx + (bw - 24) / 2, by + (bh - 12) / 2, "ZONE", fg);
        return;
    }
    const same_geo_pt_t *pts = same_geo_points(g);
    if (!pts) return;
    int32_t mid_lat_deg = ((int32_t)g->min_lat + (int32_t)g->max_lat) / 200;
    int32_t cos_q8 = 256 - (mid_lat_deg * mid_lat_deg) / 28;
    if (cos_q8 < 64) cos_q8 = 64;
    int32_t gw = (int32_t)g->max_lon - (int32_t)g->min_lon;
    int32_t gh = (int32_t)g->max_lat - (int32_t)g->min_lat;
    int32_t w_sc = (gw * cos_q8) >> 8;
    int32_t span = (w_sc > gh) ? w_sc : gh;
    if (span < 1) span = 1;
    int32_t off_x = (span - w_sc) / 2;
    int32_t off_y = (span - gh) / 2;
    int side = ((bw < bh) ? bw : bh) - 8;
    int ox = bx + (bw - side) / 2;
    int oy = by + (bh - side) / 2;
    int fx = 0, fy = 0, px0 = 0, py0 = 0;
    for (uint16_t i = 0; i < g->pt_count; i++) {
        int32_t sx = off_x + ((((int32_t)pts[i].x * gw) / 255 * cos_q8) >> 8);
        int32_t sy = off_y + (((int32_t)pts[i].y * gh) / 255);
        int px = ox + (int)((sx * side) / span);
        int py = oy + side - (int)((sy * side) / span);
        if (i == 0) { fx = px; fy = py; }
        else draw_line(px0, py0, px, py, fg);
        px0 = px; py0 = py;
    }
    if (g->pt_count >= 3) draw_line(px0, py0, fx, fy, fg);
}

static void draw_county_tally_view(int w, int h) {
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    uint8_t cnt = same_county_tally_count();
    uint32_t total_alerts = 0;
    for (uint8_t k = 0; k < cnt; k++) {
        const same_county_tally_t *item = same_county_tally_get(k);
        if (item) total_alerts += item->count;
    }

    char hdr[32];
    snprintf(hdr, sizeof(hdr), "COUNTY TALLY (%lu)", (unsigned long)total_alerts);
    gfx_text(&font_8x16, 10, 8, hdr, ui_c_fg());

    gfx_round_fill(6, 36, w - 12, 26, ui_c_bar());
    char sum_line[40];
    snprintf(sum_line, sizeof(sum_line), "TOTAL: %lu   COUNTIES: %u", (unsigned long)total_alerts, (unsigned)cnt);
    gfx_text(&font_6x12, 14, 43, sum_line, ui_c_fg());

    if (cnt == 0) {
        gfx_round_fill(6, 68, w - 12, 64, ui_c_card());
        gfx_text(&font_8x16, 18, 80, "NO COUNTY TALLIES", ui_c_fg());
        gfx_text(&font_6x12, 18, 104, "Counts per county show here.", ui_c_sub());
    } else {
        uint8_t top = (tally_idx >= 3) ? (uint8_t)(tally_idx - 2u) : 0u;
        for (uint8_t r = 0; r < 3 && (top + r) < cnt; r++) {
            uint8_t i = (uint8_t)(top + r);
            const same_county_tally_t *ct = same_county_tally_get(i);
            const same_geo_entry_t *g = same_geo_lookup_fips(ct->fips);
            static char nbuf[36];
            char fit[28], num_str[20];
            const char *cname = g ? same_geo_unpack_name(g, nbuf, sizeof(nbuf)) : ct->fips;
            gfx_text_fit(&font_6x12, cname, w - 76, fit, sizeof(fit));
            snprintf(num_str, sizeof(num_str), "%u %s", (unsigned)ct->count, (ct->count == 1u) ? "ALERT" : "ALERTS");

            int y = 68 + r * 70;
            bool sel = (i == tally_idx);
            color_t card_bg = sel ? ui_c_pill() : ui_c_card();
            gfx_round_fill(6, y, w - 12, 64, card_bg);
            if (sel) gfx_rect(6, y, w - 12, 64, ui_c_fg());

            char cnt_only[12], fips_lbl[24];
            snprintf(cnt_only, sizeof(cnt_only), "%u", (unsigned)ct->count);
            snprintf(fips_lbl, sizeof(fips_lbl), "FIPS %s", ct->fips);
            draw_single_county_box(g, 12, y + 4, 56, 56, ui_c_sub(), 0);
            int nw = gfx_text_width(&font_12x24, cnt_only);
            int nx = 12 + (56 - nw) / 2;
            int ny = y + 4 + (56 - 24) / 2;
            gfx_fill(nx - 2, ny + 1, nw + 4, 22, 0);
            gfx_text(&font_12x24, nx, ny, cnt_only, ui_c_fg());
            gfx_text(&font_6x12, 74, y + 14, fit, ui_c_fg());
            gfx_text(&font_6x12, 74, y + 34, fips_lbl, ui_c_sub());
        }
    }
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 8, h - 20, "*: Reset Tally     #: Back", ui_c_fg());
}

static void draw_clock_editor(int w, int h) {
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    gfx_text(&font_8x16, 10, 8, "SET LOCAL CLOCK (24H)", ui_c_fg());
    gfx_round_fill(10, 42, w - 20, 140, ui_c_card());
    gfx_text(&font_8x16, 20, 54, "ENTER HH:MM (24-HR):", ui_c_fg());
    char disp[16];
    snprintf(disp, sizeof(disp), "[ %c%c:%c%c ]", clock_edit_buf[0], clock_edit_buf[1], clock_edit_buf[2], clock_edit_buf[3]);
    gfx_text(&font_12x24, 38, 84, disp, ui_c_fg());
    gfx_text(&font_6x12, 20, 128, "0-9: Digit   *: Backspace", ui_c_sub());
    gfx_text(&font_6x12, 20, 148, "OK: Set Time #: Cancel", ui_c_sub());
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 10, h - 20, "OK: Save Clock    #: Cancel", ui_c_fg());
}

static void draw_dual_editor(int w, int h) {
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    gfx_text(&font_8x16, 10, 8, "DUAL-WATCH FREQ (kHz)", ui_c_fg());
    gfx_round_fill(10, 42, w - 20, 140, ui_c_card());
    gfx_text(&font_8x16, 20, 54, "ENTER MHz (6 DIGITS):", ui_c_fg());
    char disp[20];
    snprintf(disp, sizeof(disp), "[ %c%c%c.%c%c%c ]", dual_edit_buf[0], dual_edit_buf[1], dual_edit_buf[2],
             dual_edit_buf[3], dual_edit_buf[4], dual_edit_buf[5]);
    gfx_text(&font_12x24, 24, 84, disp, ui_c_fg());
    gfx_text(&font_6x12, 20, 128, "e.g. 146520 = 146.520 MHz", ui_c_sub());
    gfx_text(&font_6x12, 20, 148, "OK: Save      #: Cancel", ui_c_sub());
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 10, h - 20, "OK: Save Freq     #: Cancel", ui_c_fg());
}

static void draw_eas_menu(int w, int h) {
    if (watchlist_open) { draw_watchlist_view(w, h); return; }
    if (scanlist_open) { draw_scanlist_view(w, h); return; }
    if (tally_open) { draw_county_tally_view(w, h); return; }
    if (editing_clock) { draw_clock_editor(w, h); return; }
    if (editing_dual) { draw_dual_editor(w, h); return; }

    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    gfx_text(&font_8x16, 10, 8, "WX-32 v1.3 SETTINGS", ui_c_fg());

    uint8_t idx = same_wx_idx();
    uint8_t av = same_alert_volume();
    char vol_str[16];
    if (av == 0) snprintf(vol_str, sizeof(vol_str), "KNOB");
    else snprintf(vol_str, sizeof(vol_str), "%u%%", (unsigned)av);

    const char *spd_str = (same_scroll_speed() == 0u) ? "SLOW" : ((same_scroll_speed() == 2u) ? "FAST" : "NORMAL");
    uint8_t ch_h = 0, ch_m = 0, ch_s = 0;
    same_clock_get(hal_millis(), &ch_h, &ch_m, &ch_s);

    char items[15][44];
    snprintf(items[0],  sizeof(items[0]),  "Alert History (%u/%u)", (unsigned)same_history_count(), SAME_HISTORY_MAX);
    snprintf(items[1],  sizeof(items[1]),  "County Alert Tally (%u)", (unsigned)same_county_tally_count());
    snprintf(items[2],  sizeof(items[2]),  "Signal & Best WX Finder");
    snprintf(items[3],  sizeof(items[3]),  "Area Filter: %s", same_all_counties() ? "ALL U.S." : "WATCHLIST");
    snprintf(items[4],  sizeof(items[4]),  "FIPS Watchlist (%u/6)", (unsigned)same_watchlist_active_count());
    snprintf(items[5],  sizeof(items[5]),  "WX Ch %u: %lu.%03lu MHz", (unsigned)(idx + 1),
             (unsigned long)(NOAA_FREQS[idx] / 1000000u),
             (unsigned long)((NOAA_FREQS[idx] % 1000000u) / 1000u));
    snprintf(items[6],  sizeof(items[6]),  "WX Auto-Scan: %s", same_autoscan_enabled() ? "ON" : "OFF");
    snprintf(items[7],  sizeof(items[7]),  "WX Scan List (Ch 1-7)");
    snprintf(items[8],  sizeof(items[8]),  "Dual-Watch: %s", same_dual_watch_enabled() ? "ON" : "OFF");
    uint8_t dw_i = (uint8_t)(same_dual_watch_hz() % 7u);
    snprintf(items[9],  sizeof(items[9]),  "Dual WX Ch: WX%u %lu.%03lu",
             (unsigned)(dw_i + 1u),
             (unsigned long)(NOAA_FREQS[dw_i] / 1000000u),
             (unsigned long)((NOAA_FREQS[dw_i] % 1000000u) / 1000u));
    snprintf(items[10], sizeof(items[10]), "Min Level: %s", sev_filter_str());
    snprintf(items[11], sizeof(items[11]), "Alert Audio: %s", audio_mode_str());
    snprintf(items[12], sizeof(items[12]), "EOM Auto-Clear: %s", same_eom_enabled() ? "ON" : "OFF");
    snprintf(items[13], sizeof(items[13]), "Brightness:%u%% Night:%s", (unsigned)same_brightness(), same_night_mode() ? "ON" : "OFF");
    snprintf(items[14], sizeof(items[14]), "Scroll:%s  Clk %02u:%02u", spd_str, (unsigned)ch_h, (unsigned)ch_m);

    uint8_t top = (menu_idx >= 9) ? (uint8_t)(menu_idx - 8u) : 0u;
    for (uint8_t row_i = 0; row_i < 9 && (top + row_i) < 15; row_i++) {
        uint8_t i = (uint8_t)(top + row_i);
        int y = 37 + row_i * 26;
        bool sel = (i == menu_idx);
        gfx_round_fill(6, y, w - 12, 23, sel ? ui_c_pill() : ui_c_card());
        if (sel) gfx_fill(8, y + 3, 4, 17, ui_c_fg());
        char mfit[44]; gfx_text_fit(&font_6x12, items[i], w - 28, mfit, sizeof(mfit)); gfx_text(&font_6x12, 16, y + 6, mfit, sel ? ui_c_fg() : ui_c_sub());
    }
    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 8, h - 20, "OK: Select  *: Toggle  #: Exit", ui_c_fg());
}

static void draw_bcast_fm_view(const radio_view_t *view, int w, int h, uint32_t now) {
    gfx_clear(0);
    gfx_fill(0, 0, w, 32, ui_c_bar());
    uint8_t ch_h = 0, ch_m = 0, ch_s = 0;
    same_clock_get(now, &ch_h, &ch_m, &ch_s);
    char hdr[28];
    snprintf(hdr, sizeof(hdr), "FM RADIO  %02u:%02u", (unsigned)(ch_h % 24u), (unsigned)(ch_m % 60u));
    gfx_text(&font_8x16, 8, 8, hdr, ui_c_fg());

    gfx_round_fill(6, 40, w - 12, 92, ui_c_card());
    gfx_pill(&font_6x12, 14, 48, 16, "WFM 87.5-108", ui_c_fg(), ui_c_pill());
    char rssi_s[16];
    if (view->rssi_dbm < 0 && view->rssi_dbm > -135) snprintf(rssi_s, sizeof(rssi_s), "%d dBm", (int)view->rssi_dbm);
    else snprintf(rssi_s, sizeof(rssi_s), "TUNED");
    gfx_text(&font_6x12, w - gfx_text_width(&font_6x12, rssi_s) - 14, 50, rssi_s, ui_c_sub());

    char fstr[24];
    if (bcast_entry_len > 0) {
        if (bcast_entry[0] == '1') {
            char d0 = bcast_entry[0];
            char d1 = (bcast_entry_len > 1) ? bcast_entry[1] : '_';
            char d2 = (bcast_entry_len > 2) ? bcast_entry[2] : '_';
            char d3 = (bcast_entry_len > 3) ? bcast_entry[3] : '_';
            snprintf(fstr, sizeof(fstr), "%c%c%c.%c MHz", d0, d1, d2, d3);
        } else {
            char d0 = bcast_entry[0];
            char d1 = (bcast_entry_len > 1) ? bcast_entry[1] : '_';
            char d2 = (bcast_entry_len > 2) ? bcast_entry[2] : '_';
            snprintf(fstr, sizeof(fstr), "%c%c.%c MHz", d0, d1, d2);
        }
    } else {
        snprintf(fstr, sizeof(fstr), "%lu.%lu MHz",
                 (unsigned long)(bcast_fm_hz / 1000000u),
                 (unsigned long)((bcast_fm_hz % 1000000u) / 100000u));
    }
    gfx_text(&font_12x24, 16, 74, fstr, ui_c_fg());
    gfx_pill(&font_6x12, 14, 106, 18, !bcast_fm_muted ? "SPEAKER ON (0: MUTE)" : "MUTED (0: UNMUTE)", 0, ui_c_fg());

    gfx_round_fill(6, 140, w - 12, 118, ui_c_card());
    gfx_text(&font_6x12, 14, 148, "BROADCAST FM CONTROLS", ui_c_fg());
    gfx_text(&font_6x12, 14, 168, "0-9 Keys  : Type Freq (e.g. 985)", ui_c_sub());
    gfx_text(&font_6x12, 14, 186, "UP/DN / * : +/-0.2 / +1.0 MHz", ui_c_sub());
    gfx_text(&font_6x12, 14, 204, "0 Key     : Toggle Audio", ui_c_sub());
    gfx_text(&font_6x12, 14, 222, "# Key     : Return to NOAA WX", ui_c_sub());

    gfx_fill(0, h - 28, w, 28, ui_c_bar());
    gfx_text(&font_6x12, 10, h - 20, "UP/DN: Tune  *: +1MHz  #: WX", ui_c_fg());
}

void ui_same_draw(const radio_view_t *view) {
    int w = gfx_width(), h = gfx_height();
    uint32_t now = hal_millis();



    static bool settings_synced = false;
    if (!settings_synced) {
        settings_synced = true;
        same_reload_settings();
        bcast_fm_hz = same_bcast_fm_hz();
        radio_req_vfo(true);
        radio_req_vfo_set(NOAA_FREQS[same_wx_idx()]);
    }
    if (!booted_tuned) {
        booted_tuned = true; same_rx_init(); bcast_fm_hz = same_bcast_fm_hz(); boot_splash_start_ms = now;
        radio_req_vfo(true); radio_req_vfo_set(NOAA_FREQS[same_wx_idx()]);
    }
    boot_splash_done = true;

    if (same_is_alert_active()) ui_brightness_override(100u);
    else if (same_night_mode()) ui_brightness_override(15u);
    else ui_brightness_override(same_brightness());

    if (same_is_alert_active()) {
        menu_open = editing_fips = hist_open = hist_detail = watchlist_open = scanlist_open = signal_open = tally_open = editing_clock = editing_dual = best_wx_sweeping = false;
        if (!was_alert_active) {
            was_alert_active = true; active_alert_ms = now;
            if (bcast_fm_mode) {
                pre_alert_bcast_fm = true;
                pre_alert_monitor = pre_fm_monitor;
                bcast_fm_mode = false;
                fm_wx_checking = false;
                uint8_t alert_ch = (same_dual_watch_enabled() && (fm_wx_check_toggle & 1u))
                    ? (uint8_t)(same_dual_watch_hz() % 7u) : same_wx_idx();
                same_set_wx_idx(alert_ch);
                radio_req_vfo(true);
                radio_req_vfo_set(NOAA_FREQS[alert_ch]);
            } else {
                pre_alert_bcast_fm = false;
                pre_alert_monitor = user_monitor_pref;
                if (dual_on_secondary) {
                    uint8_t alert_ch = (uint8_t)(same_dual_watch_hz() % 7u);
                    dual_on_secondary = false;
                    same_set_wx_idx(alert_ch);
                    radio_req_vfo(true);
                    radio_req_vfo_set(NOAA_FREQS[alert_ch]);
                }
            }
            radio_req_monitor(false);
        } else {
            const same_message_t *cm = same_current_alert();
            uint32_t tone_ms = (strcmp(cm->event, "1050") == 0) ? 5000u : 10000u;
            if (!alert_silenced && (now - active_alert_ms) >= tone_ms && same_audio_mode() == 0 && !view->monitor) radio_req_monitor(true);
        }
        draw_alert_card(same_current_alert(), w, h, now, false);
        return;
    } else if (was_alert_active) {
        was_alert_active = false;
        if (pre_alert_bcast_fm) {
            pre_alert_bcast_fm = false;
            bcast_fm_mode = true;
            fm_wx_checking = false;
            fm_wx_poll_ms = now;
            radio_req_monitor(false);
            radio_req_vfo(true);
            radio_req_vfo_set(bcast_fm_muted ? NOAA_FREQS[same_wx_idx()] : bcast_fm_hz);
        } else {
            radio_req_monitor(pre_alert_monitor);
        }
    }

    if (best_wx_sweeping && (now - best_wx_step_ms) >= 550u) {
        {
            int16_t s_dbm = wx_calibrated_dbm(view);
            if (view->noise > 140u && s_dbm > -132) s_dbm -= (int16_t)((view->noise - 140u) / 3u);
            wx_rssi_table[best_wx_step++] = s_dbm;
        }
        if (best_wx_step >= 7u) {
            best_wx_sweeping = false;
            int16_t best_dbm = -140; uint8_t win = same_wx_idx();
            for (uint8_t k = 0; k < 7u; k++) if (wx_rssi_table[k] > -132 && wx_rssi_table[k] > best_dbm) { best_dbm = wx_rssi_table[k]; win = k; }
            best_wx_winner = win; same_set_wx_idx(win); radio_req_vfo(true); radio_req_vfo_set(NOAA_FREQS[win]);
        } else { best_wx_step_ms = now; radio_req_vfo(true); radio_req_vfo_set(NOAA_FREQS[best_wx_step]); }
    }

    int16_t st_dbm = wx_calibrated_dbm(view);
    bool sig_ok = wx_carrier_present(view);
    if (sig_ok && !prev_sig_ok) sig_acquired_ms = now;
    prev_sig_ok = sig_ok;

    if (bcast_fm_mode && !same_is_alert_active()) {
        draw_bcast_fm_view(view, w, h, now);
        return;
    }
    bool dw_paused = view->monitor || same_is_receiving_burst(now);
    if (same_dual_watch_enabled() && !dw_paused && !menu_open && !hist_open && !signal_open && !best_wx_sweeping) {
        if ((now - dual_last_flip_ms) >= 850u) {
            dual_last_flip_ms = now; dual_on_secondary = !dual_on_secondary;
            uint8_t dw_ch = (uint8_t)(same_dual_watch_hz() % 7u);
            radio_req_vfo(true);
            radio_req_vfo_set(NOAA_FREQS[dual_on_secondary ? dw_ch : same_wx_idx()]);
        }
    } else if (dual_on_secondary && !dw_paused) {
        dual_on_secondary = false; radio_req_vfo(true); radio_req_vfo_set(NOAA_FREQS[same_wx_idx()]);
    }

    if (same_autoscan_enabled() && !same_dual_watch_enabled() && !menu_open && !hist_open && !signal_open && !best_wx_sweeping) {
        if (sig_ok) { weak_since_ms = 0; scanning_wx = false; }
        else {
            if (weak_since_ms == 0) weak_since_ms = now;
            if ((now - weak_since_ms) > 12000u) {
                scanning_wx = true;
                if ((now - last_scan_step_ms) >= 1500u) {
                    last_scan_step_ms = now;
                    uint8_t next = same_next_enabled_wx(same_wx_idx());
                    same_set_wx_idx(next); radio_req_vfo(true); radio_req_vfo_set(NOAA_FREQS[next]);
                }
            }
        }
    } else { weak_since_ms = 0; scanning_wx = false; }

    if (signal_open) { draw_signal_view(view, w, h, now); return; }
    if (hist_open) { draw_history_view(w, h, now); return; }
    if (menu_open) { draw_eas_menu(w, h); return; }

    bool nm = same_night_mode();
    color_t c_bar  = nm ? RGB565(0x22, 0x00, 0x00) : RGB565(0x18, 0x18, 0x18);
    color_t c_card = nm ? RGB565(0x16, 0x00, 0x00) : RGB565(0x12, 0x12, 0x12);
    color_t c_pill = nm ? RGB565(0x38, 0x00, 0x00) : RGB565(0x34, 0x34, 0x34);
    color_t c_fg   = nm ? RGB565(0xE0, 0x28, 0x28) : RGB565(0xFF, 0xFF, 0xFF);
    color_t c_sub  = nm ? RGB565(0x98, 0x1C, 0x1C) : RGB565(0xB8, 0xB8, 0xB8);

    gfx_clear(0);
    gfx_fill(0, 0, w, 32, c_bar);
    uint8_t clk_h = 0, clk_m = 0, clk_s = 0;
    same_clock_get(now, &clk_h, &clk_m, &clk_s);
    char hdr_clk[24];
    snprintf(hdr_clk, sizeof(hdr_clk), "WX-32 %02u:%02u", (unsigned)clk_h, (unsigned)clk_m);
    gfx_text(&font_8x16, 8, 8, hdr_clk, c_fg);

    uint8_t bars = wx_signal_bars(view);
    gfx_icon_bars(w - 64, 9, 20, 14, 5, bars, c_fg, RGB565(0x30, 0x30, 0x30));
    gfx_icon_battery(w - 38, 9, 28, 14, view->battery_pct, c_fg, c_fg);

    gfx_round_fill(6, 38, w - 12, 80, c_card);
    char wx_tag[16], rssi_txt[20], freq_str[32];
    snprintf(wx_tag, sizeof(wx_tag), "WX%u", (unsigned)((dual_on_secondary ? (same_dual_watch_hz() % 7u) : same_wx_idx()) + 1u));
    gfx_pill(&font_6x12, 14, 45, 16, wx_tag, c_fg, c_pill);
    gfx_pill(&font_6x12, 54, 45, 16, same_is_alert_active() ? "ACTIVE: 1" : "ACTIVE: 0", c_fg, c_pill);

    if (st_dbm > -132) snprintf(rssi_txt, sizeof(rssi_txt), "%d dBm", (int)st_dbm);
    else snprintf(rssi_txt, sizeof(rssi_txt), "NO SIG");
    gfx_text(&font_6x12, w - gfx_text_width(&font_6x12, rssi_txt) - 14, 47, rssi_txt, sig_ok ? c_fg : c_sub);

    snprintf(freq_str, sizeof(freq_str), "%lu.%03lu MHz", (unsigned long)(view->ch.rx_hz / 1000000u), (unsigned long)((view->ch.rx_hz % 1000000u) / 1000u));
    gfx_text(&font_12x24, 14, 66, freq_str, c_fg);

    bool show_lock = (sig_acquired_ms != 0 && (now - sig_acquired_ms) < 2200u);
    const char *pill_txt = show_lock ? "SIGNAL LOCKED!" : (same_dual_watch_enabled() ? "DUAL-WX SILENT WATCH" : (scanning_wx ? "AUTO-SCANNING WX CH..." : (view->monitor ? "LIVE AUDIO ON (0: MUTE)" : "ARMED - SILENT STANDBY")));
    gfx_pill(&font_6x12, 14, 94, 18, pill_txt, 0, c_fg);

    gfx_round_fill(6, 124, w - 12, 78, c_card);
    gfx_text(&font_6x12, 14, 130, "MONITORED AREA", c_fg);
    char fips_line[48], fips_fit[44], nbuf[36], stat1[44], stat2[44];
    if (same_all_counties()) snprintf(fips_line, sizeof(fips_line), "ALL U.S. ZONES (000000)");
    else {
        const same_geo_entry_t *tg = same_geo_lookup_fips(same_target_fips());
        uint8_t wc = same_watchlist_active_count();
        if (tg && wc > 1) snprintf(fips_line, sizeof(fips_line), "%s (+%u more)", same_geo_unpack_name(tg, nbuf, sizeof(nbuf)), (unsigned)(wc - 1));
        else if (tg) snprintf(fips_line, sizeof(fips_line), "%s (%s)", same_geo_unpack_name(tg, nbuf, sizeof(nbuf)), same_target_fips());
        else snprintf(fips_line, sizeof(fips_line), "FIPS %s", same_target_fips());
    }
    gfx_text_fit(&font_6x12, fips_line, w - 28, fips_fit, sizeof(fips_fit));
    gfx_text(&font_6x12, 14, 145, fips_fit, c_fg);
    gfx_hline(14, 162, w - 28, c_pill);
    snprintf(stat1, sizeof(stat1), "LVL: %s", sev_filter_str());
    snprintf(stat2, sizeof(stat2), "AFSK:%u%% | 1050:%s | DW:%s", (unsigned)same_afsk_quality_pct(), same_1050hz_enabled() ? "ON" : "OFF", same_dual_watch_enabled() ? "ON" : "OFF");
    gfx_text(&font_6x12, 14, 168, stat1, c_sub);
    char s2fit[44]; gfx_text_fit(&font_6x12, stat2, w - 28, s2fit, sizeof(s2fit)); gfx_text(&font_6x12, 14, 184, s2fit, c_sub);

    gfx_round_fill(6, 208, w - 12, 44, c_card);
    uint8_t hcnt = same_history_count();
    char rec_hdr[32];
    snprintf(rec_hdr, sizeof(rec_hdr), "LATEST ALERT (%u LOGGED)", (unsigned)hcnt);
    gfx_text(&font_6x12, 14, 214, rec_hdr, c_fg);
    if (hcnt == 0) gfx_text(&font_6x12, 14, 230, "Standing by for SAME / 1050Hz...", c_sub);
    else {
        const same_message_t *lm = same_history_get(0);
        char lrow[56], lfit[44];
        snprintf(lrow, sizeof(lrow), "%s - %s", lm->event, same_event_name(lm->event));
        gfx_text_fit(&font_6x12, lrow, w - 28, lfit, sizeof(lfit));
        gfx_text(&font_6x12, 14, 230, lfit, c_fg);
    }

    int half = (w - 16) / 2;
    gfx_round_fill(6, 258, half, 22, c_card); gfx_text(&font_6x12, 12, 263, "OK: Menu / Log", c_fg);
    gfx_round_fill(10 + half, 258, w - 16 - half, 22, c_card); gfx_text(&font_6x12, 16 + half, 263, "*: Signal / Best", c_fg);
    gfx_round_fill(6, 284, half, 22, c_card); gfx_text(&font_6x12, 12, 289, "0: Monitor Audio", c_fg);
    gfx_round_fill(10 + half, 284, w - 16 - half, 22, c_card); gfx_text(&font_6x12, 16 + half, 289, "1-4: Test Alert", c_fg);
}

static bool ui_same_key_inner(const input_event_t *ev, const radio_view_t *view) {
    if (ev->gesture != GESTURE_PRESS) return false;
    if (!boot_splash_done) { boot_splash_done = true; return true; }
    uint32_t now = hal_millis();

    if (!same_is_alert_active()) alert_silenced = false;
    if (same_is_alert_active()) {
        if (ev->action == ACT_QUICK) { alert_silenced = true; same_silence_alert(); radio_req_monitor(false); }
        else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) { alert_silenced = false; same_silence_alert(); same_ack_alert(); radio_req_monitor(false); }
        return true;
    }
    if (signal_open) {
        if (ev->action == ACT_SELECT && !best_wx_sweeping) {
            best_wx_sweeping = true; best_wx_step = 0; best_wx_step_ms = now;
            for (int i = 0; i < 7; i++) wx_rssi_table[i] = -135;
            radio_req_vfo(true); radio_req_vfo_set(NOAA_FREQS[0]);
        } else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) {
            best_wx_sweeping = false; signal_open = false;
        }
        return true;
    }
    if (tally_open) {
        uint8_t cnt = same_county_tally_count();
        if (ev->action == ACT_NAV_UP && cnt > 0) tally_idx = (tally_idx + cnt - 1u) % cnt;
        else if (ev->action == ACT_NAV_DOWN && cnt > 0) tally_idx = (tally_idx + 1u) % cnt;
        else if (ev->action == ACT_QUICK) { same_county_tally_reset(); tally_idx = 0; }
        else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) tally_open = false;
        return true;
    }
    if (editing_clock) {
        if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
            clock_edit_buf[clock_edit_pos] = (char)('0' + (ev->action - ACT_DIGIT_0));
            if (clock_edit_pos < 3) clock_edit_pos++;
        } else if (ev->action == ACT_QUICK && clock_edit_pos > 0) clock_edit_pos--;
        else if (ev->action == ACT_SELECT) {
            uint8_t hh = (uint8_t)((clock_edit_buf[0] - '0') * 10 + (clock_edit_buf[1] - '0'));
            uint8_t mm = (uint8_t)((clock_edit_buf[2] - '0') * 10 + (clock_edit_buf[3] - '0'));
            same_clock_set(hh, mm, now);
            editing_clock = false;
        } else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) editing_clock = false;
        return true;
    }
    if (editing_dual) {
        if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
            dual_edit_buf[dual_edit_pos] = (char)('0' + (ev->action - ACT_DIGIT_0));
            if (dual_edit_pos < 5) dual_edit_pos++;
        } else if (ev->action == ACT_QUICK && dual_edit_pos > 0) dual_edit_pos--;
        else if (ev->action == ACT_SELECT) {
            uint32_t khz = (uint32_t)strtoul(dual_edit_buf, NULL, 10);
            same_set_dual_watch_hz(khz * 1000u);
            editing_dual = false;
        } else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) editing_dual = false;
        return true;
    }
    if (hist_open) {
        uint8_t cnt = same_history_count();
        if (hist_detail) {
            if (ev->action == ACT_DIGIT_0 || ev->action == ACT_QUICK) {
                if (same_voice_is_playing()) same_voice_stop();
                else if (same_voice_has_recording(hist_idx)) same_voice_play();
                return true;
            }
            if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK || ev->action == ACT_SELECT) { same_voice_stop(); hist_detail = false; }
            return true;
        }
        if (ev->action == ACT_NAV_UP && cnt > 0) hist_idx = (hist_idx + cnt - 1u) % cnt;
        else if (ev->action == ACT_NAV_DOWN && cnt > 0) hist_idx = (hist_idx + 1u) % cnt;
        else if (ev->action == ACT_SELECT && cnt > 0) hist_detail = true;
        else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) hist_open = false;
        return true;
    }
    if (editing_fips) {
        if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
            fips_edit_buf[fips_edit_pos] = (char)('0' + (ev->action - ACT_DIGIT_0));
            if (fips_edit_pos < 5) fips_edit_pos++;
        } else if (ev->action == ACT_QUICK && fips_edit_pos > 0) fips_edit_pos--;
        else if (ev->action == ACT_SELECT) { same_watchlist_set(watchlist_idx, fips_edit_buf); editing_fips = false; }
        else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) editing_fips = false;
        return true;
    }
    if (watchlist_open) {
        if (ev->action == ACT_NAV_UP) watchlist_idx = (watchlist_idx + SAME_WATCHLIST_MAX - 1u) % SAME_WATCHLIST_MAX;
        else if (ev->action == ACT_NAV_DOWN) watchlist_idx = (watchlist_idx + 1u) % SAME_WATCHLIST_MAX;
        else if (ev->action == ACT_QUICK && watchlist_idx > 0) same_watchlist_clear(watchlist_idx);
        else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) watchlist_open = false;
        else if (ev->action == ACT_SELECT) {
            const char *cur = same_watchlist_get(watchlist_idx);
            memcpy(fips_edit_buf, (strlen(cur) == 6) ? cur : same_target_fips(), 7);
            fips_edit_pos = 0; editing_fips = true;
        }
        return true;
    }
    if (scanlist_open) {
        if (ev->action == ACT_NAV_UP) scanlist_idx = (scanlist_idx + 6u) % 7u;
        else if (ev->action == ACT_NAV_DOWN) scanlist_idx = (scanlist_idx + 1u) % 7u;
        else if (ev->action == ACT_SELECT) same_toggle_wx_scan_ch(scanlist_idx);
        else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) scanlist_open = false;
        return true;
    }
    if (menu_open) {
        if (ev->action == ACT_NAV_UP) menu_idx = (menu_idx + 14u) % 15u;
        else if (ev->action == ACT_NAV_DOWN) menu_idx = (menu_idx + 1u) % 15u;
        else if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) menu_open = false;
        else if (ev->action == ACT_QUICK) {
            if (menu_idx == 13) same_toggle_night_mode();
            else if (menu_idx == 14) {
                uint8_t hh = 0, mm = 0, ss = 0;
                same_clock_get(now, &hh, &mm, &ss);
                snprintf(clock_edit_buf, sizeof(clock_edit_buf), "%02u%02u", (unsigned)(hh % 24u), (unsigned)(mm % 60u));
                clock_edit_pos = 0; editing_clock = true;
            }
        } else if (ev->action == ACT_SELECT) {
            if (menu_idx == 0) { hist_idx = 0; hist_detail = false; hist_open = true; }
            else if (menu_idx == 1) { tally_idx = 0; tally_open = true; }
            else if (menu_idx == 2) { menu_open = false; signal_open = true; }
            else if (menu_idx == 3) same_toggle_all_counties();
            else if (menu_idx == 4) { watchlist_idx = 0; watchlist_open = true; }
            else if (menu_idx == 5) { uint8_t n = (same_wx_idx() + 1u) % 7u; same_set_wx_idx(n); radio_req_vfo(true); radio_req_vfo_set(NOAA_FREQS[n]); }
            else if (menu_idx == 6) same_toggle_autoscan();
            else if (menu_idx == 7) { scanlist_idx = 0; scanlist_open = true; }
            else if (menu_idx == 8) same_toggle_dual_watch();
            else if (menu_idx == 9) { same_set_dual_watch_hz((same_dual_watch_hz() + 1u) % 7u); }
            else if (menu_idx == 10) same_cycle_min_severity();
            else if (menu_idx == 11) same_cycle_audio_mode();
            else if (menu_idx == 12) same_toggle_eom();
            else if (menu_idx == 13) same_cycle_brightness();
            else if (menu_idx == 14) same_cycle_scroll_speed();
        }
        return true;
    }

    if (bcast_fm_mode) {
        if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
            char dig = (char)('0' + (ev->action - ACT_DIGIT_0));
            if (bcast_entry_len == 0 && dig == '0') {
                bcast_fm_muted = !bcast_fm_muted;
                radio_req_vfo(true);
                radio_req_vfo_set(bcast_fm_muted ? NOAA_FREQS[same_wx_idx()] : bcast_fm_hz);
                return true;
            }
            if (bcast_entry_len == 0 && dig != '1' && dig != '8' && dig != '9') {
                return true;
            }
            if (bcast_entry_len < 4) {
                bcast_entry[bcast_entry_len++] = dig;
                bcast_entry[bcast_entry_len] = '\0';
                uint8_t target_len = (bcast_entry[0] == '1') ? 4u : 3u;
                if (bcast_entry_len == target_len) {
                    uint32_t tenths = (uint32_t)strtoul(bcast_entry, NULL, 10);
                    uint32_t hz = tenths * 100000u;
                    bcast_entry_len = 0;
                    bcast_entry[0] = '\0';
                    if (hz >= 87500000u && hz <= 108000000u) {
                        bcast_fm_hz = hz;
                        same_set_bcast_fm_hz(bcast_fm_hz);
                        radio_req_vfo(true);
                        radio_req_vfo_set(bcast_fm_hz);
                    }
                }
            }
            return true;
        }
        if (ev->action == ACT_CONTEXT || ev->action == ACT_BACK) {
            if (bcast_entry_len > 0) {
                bcast_entry_len = 0; bcast_entry[0] = '\0';
            } else {
                bcast_fm_mode = false;
                fm_wx_checking = false;
                radio_req_monitor(pre_fm_monitor);
                radio_req_vfo(true);
                radio_req_vfo_set(NOAA_FREQS[same_wx_idx()]);
            }
        } else if (ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN) {
            bcast_entry_len = 0; bcast_entry[0] = '\0';
            int dir = (ev->action == ACT_NAV_UP) ? 200000 : -200000;
            int32_t nf = (int32_t)bcast_fm_hz + dir;
            if (nf > 107900000) nf = 87500000;
            if (nf < 87500000) nf = 107900000;
            bcast_fm_hz = (uint32_t)nf;
            same_set_bcast_fm_hz(bcast_fm_hz);
            bcast_fm_muted = false;
            radio_req_vfo(true); radio_req_vfo_set(bcast_fm_hz);
        } else if (ev->action == ACT_QUICK) {
            if (bcast_entry_len > 0) {
                bcast_entry[--bcast_entry_len] = '\0';
            } else {
                bcast_fm_hz += 1000000u;
                if (bcast_fm_hz > 107900000u) bcast_fm_hz = 87500000u;
                same_set_bcast_fm_hz(bcast_fm_hz);
                radio_req_vfo(true); radio_req_vfo_set(bcast_fm_hz);
            }
        }
        return true;
    }

    switch (ev->action) {
        case ACT_CONTEXT:
            pre_fm_monitor = user_monitor_pref;
            bcast_fm_mode = true;
            bcast_fm_muted = false;
            fm_wx_checking = false;
            fm_wx_poll_ms = now;
            radio_req_vfo(true);
            radio_req_vfo_set(bcast_fm_hz);
            break;
        case ACT_SELECT: menu_open = true; break;
        case ACT_QUICK: signal_open = true; break;
        case ACT_NAV_UP:
        case ACT_NAV_DOWN: {
            uint8_t n = (same_wx_idx() + (ev->action == ACT_NAV_UP ? 1u : 6u)) % 7u;
            same_set_wx_idx(n); weak_since_ms = 0; scanning_wx = false;
            radio_req_vfo(true); radio_req_vfo_set(NOAA_FREQS[n]);
            break;
        }
        case ACT_DIGIT_0: user_monitor_pref = !view->monitor; radio_req_monitor(user_monitor_pref); break;
        case ACT_DIGIT_1: same_trigger_test(SAME_SEV_WARNING, now); break;
        case ACT_DIGIT_2: same_trigger_test(SAME_SEV_WATCH, now); break;
        case ACT_DIGIT_3: same_trigger_test(SAME_SEV_ADVISORY, now); break;
        case ACT_DIGIT_4: same_trigger_test(SAME_SEV_TEST, now); break;
        default: break;
    }
    return true;
}

static void same_key_fb(bool v){if(v)ui_svc_beep(UI_BEEP_KEY);else if(!same_is_alert_active()){static const beep_seg_t e[]={{750u,48u}};beep_play_custom(e,1,28,false);}}
bool ui_same_key(const input_event_t *ev, const radio_view_t *view){
    if(ev->gesture!=GESTURE_PRESS)return false;
    bool prev_alert=same_is_alert_active(), prev_bcast=bcast_fm_mode, prev_sig=signal_open, prev_menu=menu_open, prev_hist=hist_open, prev_tally=tally_open, prev_scan=scanlist_open, prev_wl=watchlist_open, prev_clk=editing_clock, prev_dual=editing_dual, prev_fips=editing_fips, prev_det=hist_detail, prev_sweep=best_wx_sweeping, prev_mute=bcast_fm_muted;
    uint8_t prev_wx=same_wx_idx(), prev_mi=menu_idx, prev_hi=hist_idx, prev_ti=tally_idx, prev_si=scanlist_idx, prev_wi=watchlist_idx, prev_cp=clock_edit_pos, prev_dp=dual_edit_pos, prev_fp=fips_edit_pos, prev_bl=bcast_entry_len;
    uint32_t prev_fh=bcast_fm_hz, prev_dh=same_dual_watch_hz();
    bool r=ui_same_key_inner(ev,view);
    bool valid=(prev_alert||same_is_alert_active()||prev_bcast!=bcast_fm_mode||prev_sig!=signal_open||prev_menu!=menu_open||prev_hist!=hist_open||prev_tally!=tally_open||prev_scan!=scanlist_open||prev_wl!=watchlist_open||prev_clk!=editing_clock||prev_dual!=editing_dual||prev_fips!=editing_fips||prev_det!=hist_detail||prev_sweep!=best_wx_sweeping||prev_mute!=bcast_fm_muted||prev_wx!=same_wx_idx()||prev_mi!=menu_idx||prev_hi!=hist_idx||prev_ti!=tally_idx||prev_si!=scanlist_idx||prev_wi!=watchlist_idx||prev_cp!=clock_edit_pos||prev_dp!=dual_edit_pos||prev_fp!=fips_edit_pos||prev_bl!=bcast_entry_len||prev_fh!=bcast_fm_hz||prev_dh!=same_dual_watch_hz()||ev->action==ACT_SELECT||ev->action==ACT_DIGIT_0||(ev->action>=ACT_DIGIT_1&&ev->action<=ACT_DIGIT_4&&!prev_bcast&&!prev_menu&&!prev_sig&&!prev_hist&&!prev_tally&&!prev_scan&&!prev_wl));
    same_key_fb(valid); return r;
}

bool ui_same_fast_refresh(void) { return same_is_alert_active() || hist_detail || best_wx_sweeping || (same_history_count() > 0 && !menu_open && !hist_open && !signal_open && !bcast_fm_mode); }
static void draw_wx32_boot_splash(int w, int h, uint32_t elapsed_ms) {
    if (!booted_tuned) {
        booted_tuned = true;
        same_rx_init();
        bcast_fm_hz = same_bcast_fm_hz();
        boot_splash_start_ms = hal_millis();
        radio_req_vfo(true);
        radio_req_vfo_set(NOAA_FREQS[same_wx_idx()]);
    }
    gfx_clear(0);
    color_t white  = RGB565(0xFF, 0xFF, 0xFF);
    color_t silver = RGB565(0xC4, 0xC4, 0xC4);
    color_t mid    = RGB565(0x78, 0x78, 0x78);
    color_t dim    = RGB565(0x42, 0x42, 0x42);
    color_t card   = RGB565(0x12, 0x12, 0x12);

    /* Double-framed precision emblem card */
    gfx_round_fill(12, 14, w - 24, 134, card);
    gfx_rect(12, 14, w - 24, 134, silver);
    gfx_rect(15, 17, w - 30, 128, dim);

    int cx = w / 2, top = 24;

    /* Left: High-detail tapered supercell tornado vortex + inflow bands */
    int tx = cx - 54;
    gfx_round_fill(tx - 16, top + 6, 32, 5, silver);
    gfx_fill(tx - 14, top + 12, 28, 2, white);
    gfx_fill(tx - 11, top + 16, 23, 2, silver);
    gfx_fill(tx - 9,  top + 20, 19, 2, white);
    gfx_fill(tx - 6,  top + 24, 15, 2, silver);
    gfx_fill(tx - 5,  top + 28, 12, 2, white);
    gfx_fill(tx - 3,  top + 32, 10, 2, silver);
    gfx_fill(tx - 3,  top + 36, 8,  2, white);
    gfx_fill(tx - 2,  top + 40, 6,  2, silver);
    gfx_fill(tx - 2,  top + 44, 5,  2, white);
    gfx_fill(tx - 1,  top + 48, 3,  3, silver);
    gfx_fill(tx - 1,  top + 52, 2,  3, white);
    /* Swirling debris & wind streaks */
    gfx_hline(tx - 17, top + 22, 6, mid);
    gfx_hline(tx + 11, top + 27, 6, mid);
    gfx_pixel(tx - 12, top + 36, silver);
    gfx_pixel(tx + 9,  top + 41, silver);
    gfx_pixel(tx - 8,  top + 49, white);

    /* Center: Detailed DM-32UV handheld weather transceiver + RF waves */
    int rx = cx - 18, ry = top + 16;
    /* Whip antenna + dual rotary knobs */
    gfx_fill(rx + 6, ry - 18, 3, 18, white);
    gfx_fill(rx + 5, ry - 20, 5, 2, silver);
    gfx_fill(rx + 18, ry - 5, 5, 5, silver);
    gfx_fill(rx + 26, ry - 4, 5, 4, mid);
    /* Concentric RF wave arcs */
    draw_line(rx + 1, ry - 14, rx - 3, ry - 10, white);
    draw_line(rx - 3, ry - 10, rx + 1, ry - 6, white);
    draw_line(rx - 3, ry - 17, rx - 8, ry - 10, mid);
    draw_line(rx - 8, ry - 10, rx - 3, ry - 3, mid);
    draw_line(rx + 13, ry - 14, rx + 17, ry - 10, white);
    draw_line(rx + 17, ry - 10, rx + 13, ry - 6, white);
    draw_line(rx + 17, ry - 17, rx + 22, ry - 10, mid);
    draw_line(rx + 22, ry - 10, rx + 17, ry - 3, mid);
    /* Beveled radio body */
    gfx_round_fill(rx, ry, 36, 58, white);
    gfx_rect(rx + 1, ry + 1, 34, 56, silver);
    /* Recessed LCD screen with SAME waveform */
    gfx_fill(rx + 4, ry + 4, 28, 19, 0);
    gfx_fill(rx + 6, ry + 7, 16, 2, white);
    gfx_fill(rx + 6, ry + 11, 22, 2, silver);
    gfx_fill(rx + 6, ry + 15, 11, 2, white);
    gfx_fill(rx + 23, ry + 14, 2, 5, white);
    gfx_fill(rx + 26, ry + 12, 2, 7, white);
    /* Slotted speaker grille */
    for (int gy = 0; gy < 3; gy++) {
        gfx_hline(rx + 5, ry + 27 + gy * 4, 26, 0);
        gfx_hline(rx + 5, ry + 28 + gy * 4, 26, dim);
    }
    /* 3x3 tactile keypad */
    for (int kr = 0; kr < 3; kr++) {
        for (int kc = 0; kc < 3; kc++) {
            gfx_fill(rx + 6 + kc * 9, ry + 41 + kr * 5, 6, 3, 0);
        }
    }

    /* Right: Storm cloud cap + sharp filled lightning bolt */
    int lx = cx + 52;
    gfx_round_fill(lx - 13, top + 8, 26, 6, silver);
    gfx_round_fill(lx - 16, top + 11, 32, 6, white);
    for (int dy = 0; dy < 16; dy++) {
        int x_l = lx + 3 - (dy * 11) / 16;
        gfx_hline(x_l, top + 17 + dy, 8, white);
    }
    gfx_fill(lx - 8, top + 31, 17, 3, white);
    for (int dy = 0; dy < 20; dy++) {
        int x_l = lx + 6 - (dy * 12) / 20;
        int w_b = 7 - (dy * 5) / 20;
        if (w_b < 2) w_b = 2;
        gfx_hline(x_l, top + 34 + dy, w_b, white);
    }

    const char *title = "WX-32 v1.3";
    gfx_text(&font_12x24, (w - gfx_text_width(&font_12x24, title)) / 2, 110, title, white);

    const char *sub = "NOAA SAME / EAS RECEIVER";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, sub)) / 2, 156, sub, silver);

    const char *auth = "CREATED BY ROPLAYWX";
    int aw = (int)strlen(auth) * 6 + 12;
    gfx_pill(&font_6x12, (w - aw) / 2, 178, 20, auth, 0, white);

    const char *cred1 = "BUILT ON RADIOFOUNDRY";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, cred1)) / 2, 212, cred1, silver);
    const char *cred2 = "DM-32UV WEATHER EDITION";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, cred2)) / 2, 228, cred2, mid);

    int bw = w - 48, bx = 24, by = h - 38;
    gfx_rect(bx, by, bw, 10, mid);
    uint32_t pct = 100u;
    if (elapsed_ms < 2600u) {
        static const uint8_t knots[11] = {0, 14, 19, 37, 41, 58, 63, 79, 84, 96, 100};
        uint32_t seg = (elapsed_ms * 10u) / 2600u;
        uint32_t rem = (elapsed_ms * 10u) % 2600u;
        uint32_t p0 = knots[seg], p1 = knots[seg + 1u];
        pct = p0 + ((p1 - p0) * rem) / 2600u;
    }
    int fill_w = (int)(((bw - 4) * pct) / 100u);
    if (fill_w > 0) gfx_fill(bx + 2, by + 2, fill_w, 6, white);
    const char *st = "INITIALIZING DECODER...";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, st)) / 2, h - 22, st, silver);
}

void ui_same_draw_updating(void) {
    int w = gfx_width(), h = gfx_height();
    gfx_clear(0);
    color_t white  = RGB565(0xFF, 0xFF, 0xFF);
    color_t silver = RGB565(0xC4, 0xC4, 0xC4);
    color_t mid    = RGB565(0x78, 0x78, 0x78);
    color_t dim    = RGB565(0x42, 0x42, 0x42);
    color_t card   = RGB565(0x12, 0x12, 0x12);
    color_t red    = RGB565(0xD8, 0x18, 0x18);
    color_t dark_r = RGB565(0x38, 0x08, 0x08);

    int card_h = h - 68;
    gfx_round_fill(12, 18, w - 24, card_h, card);
    gfx_rect(12, 18, w - 24, card_h, silver);
    gfx_rect(15, 21, w - 30, card_h - 6, dim);

    /* Crisp Firmware Download Arrow + Chip Icon */
    int cx = w / 2, iy = 32;
    gfx_rect(cx - 18, iy + 22, 36, 10, silver);
    gfx_fill(cx - 14, iy + 26, 4, 2, white);
    gfx_fill(cx - 8,  iy + 26, 4, 2, white);
    gfx_fill(cx - 3,  iy, 6, 12, white);
    for (int dy = 0; dy < 9; dy++) {
        int hw = 9 - dy;
        gfx_hline(cx - hw, iy + 12 + dy, hw * 2, white);
    }

    const char *t1 = "WX-32 v1.3";
    gfx_text(&font_12x24, (w - gfx_text_width(&font_12x24, t1)) / 2, 72, t1, white);

    const char *t2 = "PC LOADER CONNECTED";
    gfx_text(&font_8x16, (w - gfx_text_width(&font_8x16, t2)) / 2, 102, t2, white);

    /* High-Visibility Critical Warning Box */
    int bx = 22, bw = w - 44, by = 128, bh = 114;
    gfx_round_fill(bx, by, bw, bh, dark_r);
    gfx_rect(bx, by, bw, bh, red);
    gfx_rect(bx + 1, by + 1, bw - 2, bh - 2, red);

    /* Red Header Bar with Warning Triangle + CRITICAL WARNING */
    gfx_fill(bx + 2, by + 2, bw - 4, 22, red);
    int tx = bx + 18, ty = by + 5;
    for (int dy = 0; dy < 15; dy++) {
        int hw = (dy * 8) / 14;
        gfx_hline(tx - hw, ty + dy, hw * 2 + 1, white);
    }
    gfx_fill(tx - 1, ty + 4, 3, 6, red);
    gfx_fill(tx - 1, ty + 12, 3, 2, red);

    const char *hdr = "CRITICAL WARNING";
    gfx_text(&font_8x16, bx + 32, by + 5, hdr, white);

    /* Larger Pill Text (font_8x16) + Smaller Sub-lines (font_6x12) Centered */
    const char *t3 = "DO NOT POWER OFF";
    int tw3 = gfx_text_width(&font_8x16, t3);
    int pw3 = bw - 14;
    gfx_round_fill((w - pw3) / 2, by + 36, pw3, 24, white);
    gfx_text(&font_8x16, (w - tw3) / 2, by + 40, t3, 0);

    const char *t4 = "KEEP USB CABLE CONNECTED";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, t4)) / 2, by + 69, t4, white);

    const char *t5 = "POWER LOSS MAY BRICK DEVICE";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, t5)) / 2, by + 91, t5, white);

    const char *auth = "CREATED BY ROPLAYWX";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, auth)) / 2, h - 36, auth, silver);

    const char *rf = "BUILT ON RADIOFOUNDRY";
    gfx_text(&font_6x12, (w - gfx_text_width(&font_6x12, rf)) / 2, h - 20, rf, mid);
}

void ui_same_draw_boot_progress(uint32_t pct) { draw_wx32_boot_splash(gfx_width(), gfx_height(), (pct * 2600u) / 100u); }
void ui_same_draw_boot_splash(void) { ui_same_draw_boot_progress(0u); }
