#pragma once
#include <pebble.h>
#include "model.h"
#include "theme.h"

typedef enum {
  PAGE_MAIN       = 0,
  PAGE_SLEEP_MAIN = 1,
  PAGE_CALENDAR   = 2,
  PAGE_WEATHER    = 3
} RationalPage;

void pages_draw_calendar(GContext *ctx, const RationalState *state, time_t now,
                         const struct tm *local, const RationalPalette *pal,
                         int active_idx, int total_pages);

void pages_draw_weather_detail(GContext *ctx, const RationalState *state, time_t now,
                               const struct tm *local, const RationalPalette *pal,
                               int active_idx, int total_pages);
