#ifndef RFOUNDRY_UI_SAME_H
#define RFOUNDRY_UI_SAME_H

#include <stdbool.h>
#include "ui/ui_nav.h"
#include "radio/radio.h"

void ui_same_draw(const radio_view_t *view);
bool ui_same_key(const input_event_t *ev, const radio_view_t *view);

bool ui_same_fast_refresh(void);
void ui_same_draw_boot_splash(void);
void ui_same_draw_boot_progress(uint32_t pct);
void ui_same_draw_updating(void);
#endif
