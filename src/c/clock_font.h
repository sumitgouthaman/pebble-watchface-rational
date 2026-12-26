#pragma once
#include <pebble.h>

typedef struct {
  int digit_h;
  int digit_w;
  int stroke;
  int gap;
  int colon_w;
  int one_pad;
} BoxyFontMetrics;

int clock_font_measure_width(const char *text, const BoxyFontMetrics *m);
void clock_font_draw_time(GContext *ctx, const char *text, int x, int y,
                          const BoxyFontMetrics *m, GColor color);
