#include "clock_font.h"

static int char_width(char c, const BoxyFontMetrics *m) {
  if (c == ':') return m->colon_w;
  if (c == '1') return m->stroke + m->one_pad * 2;
  return m->digit_w;
}

int clock_font_measure_width(const char *text, const BoxyFontMetrics *m) {
  int total = 0;
  for (int i = 0; text[i] != '\0'; i++) {
    if (i > 0) total += m->gap;
    total += char_width(text[i], m);
  }
  return total;
}

static void fill_r(GContext *ctx, int x, int y, int w, int h) {
  if (w <= 0 || h <= 0) return;
  graphics_fill_rect(ctx, GRect(x, y, w, h), 0, GCornerNone);
}

static void draw_glyph(GContext *ctx, char c, int x, int y, const BoxyFontMetrics *m) {
  int w = m->digit_w;
  int h = m->digit_h;
  int t = m->stroke;
  int mid_y = (h - t) / 2;

  switch (c) {
    case '0':
      fill_r(ctx, x, y, w, t);
      fill_r(ctx, x, y + h - t, w, t);
      fill_r(ctx, x, y, t, h);
      fill_r(ctx, x + w - t, y, t, h);
      break;

    case '1':
      fill_r(ctx, x + m->one_pad, y, t, h);
      break;

    case '2':
      fill_r(ctx, x, y, w, t);
      fill_r(ctx, x + w - t, y, t, mid_y + t);
      fill_r(ctx, x, y + mid_y, w, t);
      fill_r(ctx, x, y + mid_y, t, h - mid_y);
      fill_r(ctx, x, y + h - t, w, t);
      break;

    case '3':
      fill_r(ctx, x, y, w, t);
      fill_r(ctx, x, y + mid_y, w, t);
      fill_r(ctx, x, y + h - t, w, t);
      fill_r(ctx, x + w - t, y, t, h);
      break;

    case '4':
      fill_r(ctx, x, y, t, mid_y + t);
      fill_r(ctx, x, y + mid_y, w, t);
      fill_r(ctx, x + w - t, y, t, h);
      break;

    case '5':
      fill_r(ctx, x, y, w, t);
      fill_r(ctx, x, y, t, mid_y + t);
      fill_r(ctx, x, y + mid_y, w, t);
      fill_r(ctx, x + w - t, y + mid_y, t, h - mid_y);
      fill_r(ctx, x, y + h - t, w, t);
      break;

    case '6':
      fill_r(ctx, x, y, w, t);
      fill_r(ctx, x, y, t, h);
      fill_r(ctx, x, y + mid_y, w, t);
      fill_r(ctx, x + w - t, y + mid_y, t, h - mid_y);
      fill_r(ctx, x, y + h - t, w, t);
      break;

    case '7':
      fill_r(ctx, x, y, w, t);
      fill_r(ctx, x + w - t, y, t, h);
      break;

    case '8':
      fill_r(ctx, x, y, w, t);
      fill_r(ctx, x, y + mid_y, w, t);
      fill_r(ctx, x, y + h - t, w, t);
      fill_r(ctx, x, y, t, h);
      fill_r(ctx, x + w - t, y, t, h);
      break;

    case '9':
      fill_r(ctx, x, y, w, t);
      fill_r(ctx, x, y, t, mid_y + t);
      fill_r(ctx, x, y + mid_y, w, t);
      fill_r(ctx, x + w - t, y, t, h);
      fill_r(ctx, x, y + h - t, w, t);
      break;

    case ':': {
      int dot = m->colon_w;
      int dot1_y = y + (h * 30) / 100 - dot / 2;
      int dot2_y = y + (h * 70) / 100 - dot / 2;
      fill_r(ctx, x, dot1_y, dot, dot);
      fill_r(ctx, x, dot2_y, dot, dot);
      break;
    }

    case '-':
      fill_r(ctx, x + t / 2, y + mid_y, w - t, t);
      break;

    default:
      break;
  }
}

void clock_font_draw_time(GContext *ctx, const char *text, int x, int y,
                          const BoxyFontMetrics *m, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  int cx = x;
  for (int i = 0; text[i] != '\0'; i++) {
    draw_glyph(ctx, text[i], cx, y, m);
    cx += char_width(text[i], m) + m->gap;
  }
}
