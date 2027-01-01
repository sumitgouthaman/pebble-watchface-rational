#pragma once
#include <pebble.h>
#include "model.h"

void icons_draw_phone(GContext *ctx, int x, int y, bool large, GColor color, bool charging, GColor bg);
void icons_draw_watch(GContext *ctx, int x, int y, bool large, GColor color, bool charging, GColor bg);
void icons_draw_sun_event(GContext *ctx, int x, int y, bool is_sunset, GColor color, GColor bg);
void icons_draw_alarm(GContext *ctx, int x, int y, GColor color);
void icons_draw_moon(GContext *ctx, int cx, int cy, int r, GColor color, GColor bg);
void icons_draw_weather(GContext *ctx, int cx, int cy, int size, WeatherCondition cond, bool is_night, bool is_dark);
void icons_draw_precip(GContext *ctx, int x, int y, bool is_snow, GColor color);
void icons_draw_uv(GContext *ctx, int x, int y, GColor color);
void icons_draw_tri_up(GContext *ctx, int x, int y, GColor color);
void icons_draw_tri_down(GContext *ctx, int x, int y, GColor color);
