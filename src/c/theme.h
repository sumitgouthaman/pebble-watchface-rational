#pragma once
#include <pebble.h>

typedef struct {
  bool is_dark;
  GColor bg;
  GColor fg;
  GColor muted;
  GColor divider;
  GColor sun_accent;
  GColor precip_rain;
  GColor precip_snow;
  GColor temp_hi;
  GColor temp_lo;
} RationalPalette;

RationalPalette theme_get_palette(bool is_dark);
GColor theme_battery_color(const RationalPalette *pal, int pct, bool charging, bool disconnected);
GColor theme_uv_color(bool is_dark, int uv);
const char *theme_uv_label(int uv);
