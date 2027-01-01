#include "icons.h"

static void draw_bolt_mini(GContext *ctx, int cx, int cy, bool large, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);
  if (large) {
    graphics_draw_line(ctx, GPoint(cx + 1, cy - 3), GPoint(cx - 1, cy));
    graphics_draw_line(ctx, GPoint(cx - 1, cy), GPoint(cx + 1, cy));
    graphics_draw_line(ctx, GPoint(cx + 1, cy), GPoint(cx - 1, cy + 3));
  } else {
    graphics_draw_line(ctx, GPoint(cx + 1, cy - 2), GPoint(cx - 1, cy));
    graphics_draw_line(ctx, GPoint(cx - 1, cy), GPoint(cx + 1, cy));
    graphics_draw_line(ctx, GPoint(cx + 1, cy), GPoint(cx - 1, cy + 2));
  }
}

void icons_draw_phone(GContext *ctx, int x, int y, bool large, GColor color, bool charging, GColor bg) {
  int w = large ? 9 : 7;
  int h = large ? 14 : 11;
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);

  graphics_draw_round_rect(ctx, GRect(x, y, w, h), 1);
  if (large) {
    // Earpiece speaker + bottom home pill
    graphics_draw_line(ctx, GPoint(x + 3, y + 2), GPoint(x + w - 4, y + 2));
    graphics_draw_line(ctx, GPoint(x + 3, y + h - 3), GPoint(x + w - 4, y + h - 3));
  } else {
    graphics_draw_line(ctx, GPoint(x + 2, y + 2), GPoint(x + w - 3, y + 2));
    graphics_draw_pixel(ctx, GPoint(x + w / 2, y + h - 2));
  }

  if (charging) {
    graphics_context_set_fill_color(ctx, bg);
    graphics_fill_rect(ctx, GRect(x + 1, y + 2, w - 2, h - 4), 0, GCornerNone);
    draw_bolt_mini(ctx, x + w / 2, y + h / 2, large, color);
  }
}

void icons_draw_watch(GContext *ctx, int x, int y, bool large, GColor color, bool charging, GColor bg) {
  int w = large ? 9 : 7;
  int case_h = large ? 8 : 7;
  int strap_h = large ? 3 : 2;
  int strap_w = large ? 5 : 3;
  int strap_x = x + (w - strap_w) / 2;

  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);

  // Top & bottom straps
  graphics_fill_rect(ctx, GRect(strap_x, y, strap_w, strap_h), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(strap_x, y + strap_h + case_h, strap_w, strap_h), 0, GCornerNone);

  // Watch case
  graphics_draw_round_rect(ctx, GRect(x, y + strap_h, w, case_h), 1);

  if (charging) {
    graphics_context_set_fill_color(ctx, bg);
    graphics_fill_rect(ctx, GRect(x + 1, y + strap_h + 1, w - 2, case_h - 2), 0, GCornerNone);
    draw_bolt_mini(ctx, x + w / 2, y + strap_h + case_h / 2, false, color);
  } else {
    // Crisp watch hands
    int cx = x + w / 2;
    int cy = y + strap_h + case_h / 2;
    graphics_draw_line(ctx, GPoint(cx, cy), GPoint(cx, cy - 2));
    graphics_draw_line(ctx, GPoint(cx, cy), GPoint(cx + 2, cy));
  }
}

void icons_draw_sun_event(GContext *ctx, int x, int y, bool is_sunset, GColor color, GColor bg) {
  // 11x10 icon: crisp detached up/down chevron above a clean half-sun on a horizon line
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);

  // Detached tiny arrow at top (y..y+2)
  if (is_sunset) {
    graphics_draw_line(ctx, GPoint(x + 3, y), GPoint(x + 7, y));
    graphics_draw_line(ctx, GPoint(x + 4, y + 1), GPoint(x + 6, y + 1));
    graphics_draw_pixel(ctx, GPoint(x + 5, y + 2));
  } else {
    graphics_draw_pixel(ctx, GPoint(x + 5, y));
    graphics_draw_line(ctx, GPoint(x + 4, y + 1), GPoint(x + 6, y + 1));
    graphics_draw_line(ctx, GPoint(x + 3, y + 2), GPoint(x + 7, y + 2));
  }

  // Half sun sitting cleanly on horizon (y+5..y+8) with 2px air gap from arrow
  graphics_fill_circle(ctx, GPoint(x + 5, y + 8), 3);
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, GRect(x + 1, y + 9, 9, 4), 0, GCornerNone);
  // Horizon line
  graphics_draw_line(ctx, GPoint(x, y + 8), GPoint(x + 10, y + 8));
}

void icons_draw_alarm(GContext *ctx, int x, int y, GColor color) {
  // Crisp 9x10 alarm bell silhouette
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);

  graphics_draw_pixel(ctx, GPoint(x + 4, y));
  graphics_draw_line(ctx, GPoint(x + 3, y + 1), GPoint(x + 5, y + 1));
  graphics_fill_rect(ctx, GRect(x + 2, y + 2, 5, 3), 0, GCornerNone);
  graphics_draw_line(ctx, GPoint(x + 1, y + 5), GPoint(x + 7, y + 5));
  graphics_draw_line(ctx, GPoint(x, y + 6), GPoint(x + 8, y + 6));
  // Clapper below 1px air gap
  graphics_draw_line(ctx, GPoint(x + 3, y + 8), GPoint(x + 5, y + 8));
  graphics_draw_pixel(ctx, GPoint(x + 4, y + 9));
}

void icons_draw_moon(GContext *ctx, int cx, int cy, int r, GColor color, GColor bg) {
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_circle(ctx, GPoint(cx, cy), r);
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_circle(ctx, GPoint(cx + r / 2 + 1, cy - r / 3), r - 1);
}

static void draw_cloud_shape(GContext *ctx, int cx, int cy, int size, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  int r1 = size / 4;
  int r2 = (size * 3) / 14;
  if (r1 < 2) r1 = 2;
  if (r2 < 2) r2 = 2;
  int base_y = cy + r1 / 2;

  graphics_fill_circle(ctx, GPoint(cx - r1, base_y - r2 / 2), r2);
  graphics_fill_circle(ctx, GPoint(cx, base_y - r1), r1);
  graphics_fill_circle(ctx, GPoint(cx + r1, base_y - r2 / 2), r2);
  graphics_fill_rect(ctx, GRect(cx - r1, base_y - r2 / 2, r1 * 2 + 1, r2 + 1), 0, GCornerNone);
}

static void draw_sun_shape(GContext *ctx, int cx, int cy, int r, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_fill_circle(ctx, GPoint(cx, cy), r);

  int inner = r + 2;
  int outer = r + 3;
  // Cardinal rays
  graphics_draw_line(ctx, GPoint(cx, cy - inner), GPoint(cx, cy - outer));
  graphics_draw_line(ctx, GPoint(cx, cy + inner), GPoint(cx, cy + outer));
  graphics_draw_line(ctx, GPoint(cx - inner, cy), GPoint(cx - outer, cy));
  graphics_draw_line(ctx, GPoint(cx + inner, cy), GPoint(cx + outer, cy));
  // Diagonal dots
  int d = (r * 7) / 10 + 2;
  graphics_draw_pixel(ctx, GPoint(cx - d, cy - d));
  graphics_draw_pixel(ctx, GPoint(cx + d, cy - d));
  graphics_draw_pixel(ctx, GPoint(cx - d, cy + d));
  graphics_draw_pixel(ctx, GPoint(cx + d, cy + d));
}

void icons_draw_weather(GContext *ctx, int cx, int cy, int size, WeatherCondition cond, bool is_night, bool is_dark) {
  GColor sun_col   = PBL_IF_COLOR_ELSE(is_dark ? GColorYellow : GColorOrange, is_dark ? GColorWhite : GColorBlack);
  GColor moon_col  = PBL_IF_COLOR_ELSE(is_dark ? GColorPastelYellow : GColorOxfordBlue, is_dark ? GColorWhite : GColorBlack);
  GColor cloud_col = PBL_IF_COLOR_ELSE(is_dark ? GColorLightGray : GColorDarkGray, is_dark ? GColorWhite : GColorBlack);
  GColor rain_col  = PBL_IF_COLOR_ELSE(is_dark ? GColorPictonBlue : GColorCobaltBlue, is_dark ? GColorWhite : GColorBlack);
  GColor snow_col  = PBL_IF_COLOR_ELSE(is_dark ? GColorCeleste : GColorBlueMoon, is_dark ? GColorWhite : GColorBlack);
  GColor bg_col    = is_dark ? GColorBlack : GColorWhite;

  switch (cond) {
    case COND_SUN:
      if (is_night) {
        int r = size / 3;
        graphics_context_set_fill_color(ctx, moon_col);
        graphics_fill_circle(ctx, GPoint(cx, cy), r);
        graphics_context_set_fill_color(ctx, bg_col);
        graphics_fill_circle(ctx, GPoint(cx + r / 2 + 1, cy - r / 3), r - 1);
      } else {
        draw_sun_shape(ctx, cx, cy, size / 4, sun_col);
      }
      break;

    case COND_PARTLY_CLOUDY:
      if (is_night) {
        int r = size / 5;
        graphics_context_set_fill_color(ctx, moon_col);
        graphics_fill_circle(ctx, GPoint(cx + size / 5, cy - size / 5), r);
        graphics_context_set_fill_color(ctx, bg_col);
        graphics_fill_circle(ctx, GPoint(cx + size / 5 + 2, cy - size / 5 - 1), r - 1);
      } else {
        draw_sun_shape(ctx, cx + size / 5, cy - size / 5, size / 5, sun_col);
      }
      draw_cloud_shape(ctx, cx - 1, cy + 2, size, cloud_col);
      break;

    case COND_CLOUDY:
      draw_cloud_shape(ctx, cx, cy + 1, size, cloud_col);
      break;

    case COND_LIGHT_RAIN:
    case COND_HEAVY_RAIN: {
      draw_cloud_shape(ctx, cx, cy - 2, size - 2, cloud_col);
      graphics_context_set_stroke_color(ctx, rain_col);
      graphics_context_set_stroke_width(ctx, 1);
      int y0 = cy + size / 5;
      int y1 = y0 + (size >= 14 ? 4 : 3);
      int count = (cond == COND_HEAVY_RAIN) ? 3 : 2;
      int start_x = (count == 3) ? (cx - 4) : (cx - 2);
      for (int i = 0; i < count; i++) {
        int rx = start_x + i * 4;
        graphics_draw_line(ctx, GPoint(rx, y0), GPoint(rx - 1, y1));
      }
      break;
    }

    case COND_LIGHT_SNOW:
    case COND_HEAVY_SNOW: {
      draw_cloud_shape(ctx, cx, cy - 2, size - 2, cloud_col);
      graphics_context_set_fill_color(ctx, snow_col);
      int y0 = cy + size / 5 + 2;
      int count = (cond == COND_HEAVY_SNOW) ? 3 : 2;
      int start_x = (count == 3) ? (cx - 4) : (cx - 2);
      for (int i = 0; i < count; i++) {
        graphics_fill_circle(ctx, GPoint(start_x + i * 4, y0 + (i % 2)), 1);
      }
      break;
    }

    case COND_RAIN_AND_SNOW: {
      draw_cloud_shape(ctx, cx, cy - 2, size - 2, cloud_col);
      int y0 = cy + size / 5;
      graphics_context_set_stroke_color(ctx, rain_col);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_line(ctx, GPoint(cx - 3, y0), GPoint(cx - 4, y0 + 3));
      graphics_context_set_fill_color(ctx, snow_col);
      graphics_fill_circle(ctx, GPoint(cx + 2, y0 + 2), 1);
      break;
    }

    case COND_UNKNOWN:
    default:
      graphics_context_set_stroke_color(ctx, cloud_col);
      graphics_context_set_stroke_width(ctx, 1);
      graphics_draw_circle(ctx, GPoint(cx, cy), size / 3);
      break;
  }
}

void icons_draw_precip(GContext *ctx, int x, int y, bool is_snow, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 1);

  if (is_snow) {
    // 7x7 crisp 6-ray snowflake centered at (x+3, y+4)
    int cx = x + 3;
    int cy = y + 4;
    graphics_draw_line(ctx, GPoint(cx, cy - 3), GPoint(cx, cy + 3));
    graphics_draw_line(ctx, GPoint(cx - 3, cy), GPoint(cx + 3, cy));
    graphics_draw_line(ctx, GPoint(cx - 2, cy - 2), GPoint(cx + 2, cy + 2));
    graphics_draw_line(ctx, GPoint(cx + 2, cy - 2), GPoint(cx - 2, cy + 2));
  } else {
    // Crisp teardrop (7x8)
    int cx = x + 3;
    graphics_draw_pixel(ctx, GPoint(cx, y));
    graphics_draw_line(ctx, GPoint(cx - 1, y + 1), GPoint(cx + 1, y + 1));
    graphics_draw_line(ctx, GPoint(cx - 1, y + 2), GPoint(cx + 1, y + 2));
    graphics_draw_line(ctx, GPoint(cx - 2, y + 3), GPoint(cx + 2, y + 3));
    graphics_draw_line(ctx, GPoint(cx - 2, y + 4), GPoint(cx + 2, y + 4));
    graphics_draw_line(ctx, GPoint(cx - 2, y + 5), GPoint(cx + 2, y + 5));
    graphics_draw_line(ctx, GPoint(cx - 1, y + 6), GPoint(cx + 1, y + 6));
  }
}

void icons_draw_uv(GContext *ctx, int x, int y, GColor color) {
  // Tiny 7x7 sun badge centered at (x+3, y+4)
  int cx = x + 3;
  int cy = y + 4;
  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_color(ctx, color);
  graphics_fill_circle(ctx, GPoint(cx, cy), 1);
  graphics_draw_pixel(ctx, GPoint(cx, cy - 3));
  graphics_draw_pixel(ctx, GPoint(cx, cy + 3));
  graphics_draw_pixel(ctx, GPoint(cx - 3, cy));
  graphics_draw_pixel(ctx, GPoint(cx + 3, cy));
  graphics_draw_pixel(ctx, GPoint(cx - 2, cy - 2));
  graphics_draw_pixel(ctx, GPoint(cx + 2, cy - 2));
  graphics_draw_pixel(ctx, GPoint(cx - 2, cy + 2));
  graphics_draw_pixel(ctx, GPoint(cx + 2, cy + 2));
}

void icons_draw_tri_up(GContext *ctx, int x, int y, GColor color) {
  // 5x4 upward triangle
  graphics_context_set_stroke_color(ctx, color);
  graphics_draw_pixel(ctx, GPoint(x + 2, y));
  graphics_draw_line(ctx, GPoint(x + 1, y + 1), GPoint(x + 3, y + 1));
  graphics_draw_line(ctx, GPoint(x, y + 2), GPoint(x + 4, y + 2));
}

void icons_draw_tri_down(GContext *ctx, int x, int y, GColor color) {
  // 5x4 downward triangle
  graphics_context_set_stroke_color(ctx, color);
  graphics_draw_line(ctx, GPoint(x, y), GPoint(x + 4, y));
  graphics_draw_line(ctx, GPoint(x + 1, y + 1), GPoint(x + 3, y + 1));
  graphics_draw_pixel(ctx, GPoint(x + 2, y + 2));
}
