#include <pebble.h>
#include <string.h>
#include "model.h"
#include "theme.h"
#include "icons.h"
#include "clock_font.h"
#include "pages.h"

static Window *s_window;
static Layer *s_canvas_layer;
static RationalState s_state;
static AppTimer *s_ready_timer;
static AppTimer *s_page_timer;
static uint8_t s_page_idx;
static bool s_in_sleep_mode;
static bool s_accel_subscribed;
static uint32_t s_last_switch_ms;
static uint32_t s_pending_tap_ms;

static const char *const WDAYS[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
static const char *const MONTHS[12] = {
  "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
  "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
};

#if defined(PBL_PLATFORM_EMERY)
  #define SCREEN_W      200
  #define SCREEN_H      228
  #define BAND1_H       26
  #define BAND2_Y       27
  #define BAND2_H_FULL  104
  #define BAND3_H       36
  #define BAND4_H       59
  #define COL_X1        72
  #define COL_X2        136
  #define SLEEP_COL_X1  70
  #define SLEEP_COL_X2  129
  #define IS_LARGE      true
#else
  #define SCREEN_W      144
  #define SCREEN_H      168
  #define BAND1_H       22
  #define BAND2_Y       23
  #define BAND2_H_FULL  60
  #define BAND3_H       33
  #define BAND4_H       50
  #define COL_X1        52
  #define COL_X2        98
  #define SLEEP_COL_X1  50
  #define SLEEP_COL_X2  93
  #define IS_LARGE      false
#endif

// ---------------------------------------------------------------- formatting helpers

static void format_short_time(const struct tm *tm_val, bool is_24h, char *buf, size_t len) {
  if (!tm_val) {
    snprintf(buf, len, "--:--");
    return;
  }
  if (is_24h) {
    snprintf(buf, len, "%02d:%02d", tm_val->tm_hour, tm_val->tm_min);
  } else {
    int h = tm_val->tm_hour % 12;
    if (h == 0) h = 12;
    char ap = (tm_val->tm_hour >= 12) ? 'p' : 'a';
    snprintf(buf, len, "%d:%02d%c", h, tm_val->tm_min, ap);
  }
}

static int format_tz_time(time_t utc_now, int16_t offset_min, bool is_24h, char *buf, size_t len) {
  time_t shifted = utc_now + (time_t)offset_min * 60;
  struct tm *t = gmtime(&shifted);
  format_short_time(t, is_24h, buf, len);
  return t ? t->tm_hour : -1;
}

static void format_batt_text(int pct, bool disconnected, bool omit_percent, char *buf, size_t len) {
  if (disconnected || pct < 0) {
    snprintf(buf, len, "--");
  } else if (omit_percent) {
    snprintf(buf, len, "%d", pct);
  } else {
    snprintf(buf, len, "%d%%", pct);
  }
}

// ---------------------------------------------------------------- drawing bands

static int measure_battery_widget(GFont font, int pct, bool disconnected, bool omit_percent) {
  char buf[8];
  format_batt_text(pct, disconnected, omit_percent, buf, sizeof(buf));
  GSize t_sz = graphics_text_layout_get_content_size(
      buf, font, GRect(0, 0, 56, 22), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int icon_w = IS_LARGE ? 9 : 7;
  int gap = IS_LARGE ? 2 : 1;
  return icon_w + gap + t_sz.w;
}

static int draw_battery_widget_right(GContext *ctx, int right_x, GFont f_batt, int text_y,
                                     bool is_phone, int pct, bool charging, bool disconnected,
                                     bool omit_percent, const RationalPalette *pal) {
  GColor col = theme_battery_color(pal, pct, charging, disconnected);

  char buf[8];
  format_batt_text(pct, disconnected, omit_percent, buf, sizeof(buf));
  GSize t_sz = graphics_text_layout_get_content_size(
      buf, f_batt, GRect(0, 0, 56, 22), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);

  int icon_w = IS_LARGE ? 9 : 7;
  int gap = IS_LARGE ? 2 : 1;
  int total_w = icon_w + gap + t_sz.w;
  int start_x = right_x - total_w;
  int icon_y = IS_LARGE ? 5 : 5;

  if (is_phone) {
    icons_draw_phone(ctx, start_x, icon_y, IS_LARGE, col, charging, pal->bg);
  } else {
    icons_draw_watch(ctx, start_x, icon_y, IS_LARGE, col, charging, pal->bg);
  }

  graphics_context_set_text_color(ctx, col);
  graphics_draw_text(ctx, buf, f_batt, GRect(start_x + icon_w + gap, text_y, t_sz.w + 2, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  return start_x;
}

static __attribute__((noinline)) void draw_band1_header(GContext *ctx, const struct tm *local, const RationalPalette *pal) {
  char date_buf[20];
  if (local && local->tm_wday >= 0 && local->tm_wday < 7 && local->tm_mon >= 0 && local->tm_mon < 12) {
    snprintf(date_buf, sizeof(date_buf), "%s, %d %s", WDAYS[local->tm_wday], local->tm_mday, MONTHS[local->tm_mon]);
  } else {
    snprintf(date_buf, sizeof(date_buf), "---, -- ---");
  }

  bool phone_disc = !s_state.bt_connected;

#if defined(PBL_PLATFORM_EMERY)
  GFont f_date = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f_batt = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  int date_x = 3;
  int date_y = -4;
  int date_h = 28;
  int batt_y = 1;
  int right_margin = 3;
  int widget_gap = 6;
  bool omit_pct = false;

  GSize date_sz = graphics_text_layout_get_content_size(
      date_buf, f_date, GRect(0, 0, SCREEN_W, 28), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int w_watch = measure_battery_widget(f_batt, s_state.watch_batt.charge_percent, false, omit_pct);
  int w_phone = measure_battery_widget(f_batt, s_state.weather.phone_batt, phone_disc, omit_pct);

  // If a very wide date + two 100% badges would collide, drop '%' cleanly rather than ellipsizing the date
  if (date_x + date_sz.w + 4 + w_phone + widget_gap + w_watch + right_margin > SCREEN_W) {
    omit_pct = true;
    w_watch = measure_battery_widget(f_batt, s_state.watch_batt.charge_percent, false, omit_pct);
    w_phone = measure_battery_widget(f_batt, s_state.weather.phone_batt, phone_disc, omit_pct);
    if (date_x + date_sz.w + 4 + w_phone + widget_gap + w_watch + right_margin > SCREEN_W) {
      f_date = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
      date_y = 1;
    }
  }
#else
  GFont f_date = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f_batt = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  int date_x = 2;
  int date_y = -1;
  int date_h = 22;
  int batt_y = -1;
  int right_margin = 2;
  int widget_gap = 4;
  bool omit_pct = true;

  GSize date_sz = graphics_text_layout_get_content_size(
      date_buf, f_date, GRect(0, 0, SCREEN_W, 22), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int w_watch = measure_battery_widget(f_batt, s_state.watch_batt.charge_percent, false, omit_pct);
  int w_phone = measure_battery_widget(f_batt, s_state.weather.phone_batt, phone_disc, omit_pct);

  // Step battery font down to GOTHIC_14_BOLD only on widest date + dual 100s so nothing truncates
  if (date_x + date_sz.w + 3 + w_phone + widget_gap + w_watch + right_margin > SCREEN_W) {
    f_batt = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    batt_y = 2;
    w_watch = measure_battery_widget(f_batt, s_state.watch_batt.charge_percent, false, omit_pct);
    w_phone = measure_battery_widget(f_batt, s_state.weather.phone_batt, phone_disc, omit_pct);
    if (date_x + date_sz.w + 3 + w_phone + widget_gap + w_watch + right_margin > SCREEN_W) {
      f_date = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
      date_y = 2;
    }
  }
#endif

  int watch_left = draw_battery_widget_right(ctx, SCREEN_W - right_margin, f_batt, batt_y, false,
                                             s_state.watch_batt.charge_percent,
                                             s_state.watch_batt.is_charging, false, omit_pct, pal);

  int phone_left = draw_battery_widget_right(ctx, watch_left - widget_gap, f_batt, batt_y, true,
                                             s_state.weather.phone_batt,
                                             s_state.weather.phone_charging != 0, phone_disc, omit_pct, pal);

  int date_w = phone_left - date_x - 2;
  if (date_w < 20) date_w = 20;

  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, date_buf, f_date, GRect(date_x, date_y, date_w, date_h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
}

static __attribute__((noinline)) bool draw_band2_clock(GContext *ctx, int band2_h, const struct tm *local,
                                                       const RationalPalette *pal, bool sleep_mode) {
  char time_buf[8];
  const char *ampm = "AM";
  bool tinted = false;
  GColor fg = pal->fg;
  GColor muted = pal->muted;

  if (local) {
    int h = local->tm_hour % 12;
    if (h == 0) h = 12;
    snprintf(time_buf, sizeof(time_buf), "%d:%02d", h, local->tm_min);
    ampm = (local->tm_hour >= 12) ? "PM" : "AM";

    if (s_state.settings.shade_main) {
      bool is_darker = model_is_hour_shaded(local->tm_hour, s_state.settings.shade_window);
      GColor bg = pal->bg;
      if (theme_time_slot_colors(pal->is_dark, is_darker, &bg, &fg, &muted)) {
        graphics_context_set_fill_color(ctx, bg);
        graphics_fill_rect(ctx, GRect(0, BAND2_Y, SCREEN_W, band2_h), 0, GCornerNone);
        tinted = true;
      }
    }
  } else {
    snprintf(time_buf, sizeof(time_buf), "--:--");
  }

  bool is_four_digit = (strlen(time_buf) >= 5);

#if defined(PBL_PLATFORM_EMERY)
  BoxyFontMetrics m;
  if (sleep_mode) {
    int v_pad = (band2_h >= 120) ? 6 : 5;
    int digit_h = band2_h - v_pad * 2;
    if (digit_h < 48) digit_h = 48;
    m = (BoxyFontMetrics) {
      .digit_h = digit_h,
      .digit_w = is_four_digit ? 44 : 50,
      .stroke  = (digit_h >= 120) ? 12 : ((digit_h >= 84) ? 10 : 8),
      .gap     = is_four_digit ? 8 : 10,
      .colon_w = (digit_h >= 120) ? 10 : 8,
      .one_pad = is_four_digit ? 3 : 5
    };
  } else {
    int v_pad = 5;
    int digit_h = band2_h - v_pad * 2;
    if (digit_h < 48) digit_h = 48;
    m = (BoxyFontMetrics) {
      .digit_h = digit_h,
      .digit_w = is_four_digit ? 36 : 40,
      .stroke  = (digit_h >= 84) ? 10 : 9,
      .gap     = is_four_digit ? 7 : 9,
      .colon_w = 8,
      .one_pad = is_four_digit ? 2 : 4
    };
  }
  int ampm_x = 171;
  int ampm_w = 26;
  int ampm_y = BAND2_Y + band2_h - 23;
  GFont f_ampm = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
#else
  BoxyFontMetrics m;
  if (sleep_mode) {
    int v_pad = (band2_h >= 80) ? 5 : 4;
    int digit_h = band2_h - v_pad * 2;
    if (digit_h < 32) digit_h = 32;
    m = (BoxyFontMetrics) {
      .digit_h = digit_h,
      .digit_w = is_four_digit ? 31 : 35,
      .stroke  = (digit_h >= 80) ? 8 : 6,
      .gap     = is_four_digit ? 6 : 8,
      .colon_w = (digit_h >= 80) ? 7 : 5,
      .one_pad = is_four_digit ? 2 : 4
    };
  } else {
    int v_pad = 4;
    int digit_h = band2_h - v_pad * 2;
    if (digit_h < 32) digit_h = 32;
    m = (BoxyFontMetrics) {
      .digit_h = digit_h,
      .digit_w = is_four_digit ? 23 : 26,
      .stroke  = 6,
      .gap     = is_four_digit ? 5 : 6,
      .colon_w = 5,
      .one_pad = is_four_digit ? 2 : 3
    };
  }
  int ampm_x = 122;
  int ampm_w = 20;
  int ampm_y = BAND2_Y + band2_h - 17;
  GFont f_ampm = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
#endif

  int total_w = clock_font_measure_width(time_buf, &m);
  int centered_x = (SCREEN_W - total_w) / 2;
  int time_x;
  if (sleep_mode) {
    time_x = centered_x;
  } else {
    int max_right = ampm_x - 3;
    time_x = (centered_x + total_w <= max_right) ? centered_x : ((max_right - total_w) / 2);
  }
  if (time_x < 3) time_x = 3;
  int time_y = BAND2_Y + (band2_h - m.digit_h) / 2;

  clock_font_draw_time(ctx, time_buf, time_x, time_y, &m, fg);

  if (!sleep_mode) {
    graphics_context_set_text_color(ctx, muted);
    graphics_draw_text(ctx, ampm, f_ampm, GRect(ampm_x, ampm_y, ampm_w, 20),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  }
  return tinted;
}

static __attribute__((noinline)) void draw_band3_zones_sun(GContext *ctx, int band3_y, time_t now, const RationalPalette *pal,
                                 bool *out_tz1_tinted, bool *out_tz2_tinted) {
  char tz1_buf[10];
  char tz2_buf[10];
  char sun_buf[10];

  int tz1_hr = format_tz_time(now, s_state.settings.tz1_offset_min, s_state.settings.tz1_is_24h != 0, tz1_buf, sizeof(tz1_buf));
  int tz2_hr = format_tz_time(now, s_state.settings.tz2_offset_min, s_state.settings.tz2_is_24h != 0, tz2_buf, sizeof(tz2_buf));

  bool is_sunset = true;
  time_t sun_time = 0;
  bool has_sun = model_next_sun_event(&s_state, now, &is_sunset, &sun_time);
  if (has_sun) {
    struct tm *sun_tm = localtime(&sun_time);
    format_short_time(sun_tm, false, sun_buf, sizeof(sun_buf));
  } else {
    snprintf(sun_buf, sizeof(sun_buf), "--:--");
  }

  int col1_x = 0,          col1_w = COL_X1;
  int col2_x = COL_X1 + 1, col2_w = COL_X2 - COL_X1 - 1;
  int col3_x = COL_X2 + 1, col3_w = SCREEN_W - COL_X2 - 1;

#if defined(PBL_PLATFORM_EMERY)
  GFont f_lbl = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  GFont f_val = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  int lbl_y = band3_y - 1;
  int val_y = band3_y + 13;
#else
  GFont f_lbl = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  GFont f_val = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  int lbl_y = band3_y - 1;
  int val_y = band3_y + 14;
#endif

  // Col 1: TZ1 (default UTC)
  GColor tz1_fg = pal->fg, tz1_muted = pal->muted, tz1_bg = pal->bg;
  bool tz1_tinted = false;
  if (s_state.settings.shade_sub && tz1_hr >= 0) {
    bool is_darker = model_is_hour_shaded(tz1_hr, s_state.settings.shade_window);
    if (theme_time_slot_colors(pal->is_dark, is_darker, &tz1_bg, &tz1_fg, &tz1_muted)) {
      graphics_context_set_fill_color(ctx, tz1_bg);
      graphics_fill_rect(ctx, GRect(col1_x, band3_y, col1_w, BAND3_H), 0, GCornerNone);
      tz1_tinted = true;
    }
  }
  graphics_context_set_text_color(ctx, tz1_muted);
  graphics_draw_text(ctx, s_state.settings.tz1_label, f_lbl, GRect(col1_x, lbl_y, col1_w, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, tz1_fg);
  graphics_draw_text(ctx, tz1_buf, f_val, GRect(col1_x, val_y, col1_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // Col 2: TZ2 (default IST)
  GColor tz2_fg = pal->fg, tz2_muted = pal->muted, tz2_bg = pal->bg;
  bool tz2_tinted = false;
  if (s_state.settings.shade_sub && tz2_hr >= 0) {
    bool is_darker = model_is_hour_shaded(tz2_hr, s_state.settings.shade_window);
    if (theme_time_slot_colors(pal->is_dark, is_darker, &tz2_bg, &tz2_fg, &tz2_muted)) {
      graphics_context_set_fill_color(ctx, tz2_bg);
      graphics_fill_rect(ctx, GRect(col2_x, band3_y, col2_w, BAND3_H), 0, GCornerNone);
      tz2_tinted = true;
    }
  }
  graphics_context_set_text_color(ctx, tz2_muted);
  graphics_draw_text(ctx, s_state.settings.tz2_label, f_lbl, GRect(col2_x, lbl_y, col2_w, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, tz2_fg);
  graphics_draw_text(ctx, tz2_buf, f_val, GRect(col2_x, val_y, col2_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  if (out_tz1_tinted) *out_tz1_tinted = tz1_tinted;
  if (out_tz2_tinted) *out_tz2_tinted = tz2_tinted;

  // Col 3: Sunset / Sunrise
  const char *sun_lbl = has_sun ? (is_sunset ? "SET" : "RISE") : "SUN";
  GSize sun_lbl_sz = graphics_text_layout_get_content_size(
      sun_lbl, f_lbl, GRect(0, 0, col3_w, 16),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int icon_w = 11;
  int gap = 2;
  int total_w = icon_w + gap + sun_lbl_sz.w;
  int gx = col3_x + (col3_w - total_w) / 2;

  icons_draw_sun_event(ctx, gx, lbl_y + 4, is_sunset, pal->sun_accent, pal->bg);
  graphics_context_set_text_color(ctx, pal->sun_accent);
  graphics_draw_text(ctx, sun_lbl, f_lbl, GRect(gx + icon_w + gap, lbl_y, sun_lbl_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, sun_buf, f_val, GRect(col3_x, val_y, col3_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static __attribute__((noinline)) void draw_band4_weather(GContext *ctx, int band4_y, time_t now, const RationalPalette *pal) {
  const RationalWeather *w = &s_state.weather;
  bool is_night = !model_is_daytime(&s_state, now);

  int col1_x = 0,          col1_w = COL_X1;
  int col2_x = COL_X1 + 1, col2_w = COL_X2 - COL_X1 - 1;
  int col3_x = COL_X2 + 1, col3_w = SCREEN_W - COL_X2 - 1;

#if defined(PBL_PLATFORM_EMERY)
  GFont f_hdr  = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  GFont f_big  = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont f_sub  = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  int w_icon_sz = 16;
  int temp_y    = band4_y - 4;
  int fl_y      = band4_y + 22;
  int hl_y      = band4_y + 39;
  int hdr_y     = band4_y + 0;
  int big_y     = band4_y + 13;
  int sub_y     = band4_y + 39;
#else
  GFont f_hdr  = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  GFont f_big  = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f_sub  = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  GFont f_sub_b = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  int w_icon_sz = 12;
  int temp_y    = band4_y - 2;
  int fl_y      = band4_y + 17;
  int hl_y      = band4_y + 32;
  int hdr_y     = band4_y - 1;
  int big_y     = band4_y + 14;
  int sub_y     = band4_y + 32;
#endif

  // ---- Col 1: [Weather Icon] Temp / Feels like / Hi-Low ----
  char temp_buf[10];
  if (w->temp != TEMP_UNKNOWN) {
    snprintf(temp_buf, sizeof(temp_buf), "%d°", w->temp);
  } else {
    snprintf(temp_buf, sizeof(temp_buf), "--°");
  }

  GSize t_sz = graphics_text_layout_get_content_size(
      temp_buf, f_big, GRect(0, 0, col1_w, 28),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int t_gap = IS_LARGE ? 3 : 2;
  int t_total = w_icon_sz + t_gap + t_sz.w;
  int tx = col1_x + (col1_w - t_total) / 2;
  if (tx < col1_x + 1) tx = col1_x + 1;

  int icon_cy = temp_y + (IS_LARGE ? 17 : 12);
  icons_draw_weather(ctx, tx + w_icon_sz / 2, icon_cy, w_icon_sz,
                     (WeatherCondition)w->cond_code, is_night, pal->is_dark);

  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, temp_buf, f_big, GRect(tx + w_icon_sz + t_gap, temp_y, t_sz.w + 4, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Feels like
  char fl_buf[14];
  if (w->feels_like != TEMP_UNKNOWN) {
    snprintf(fl_buf, sizeof(fl_buf), "FL %d°", w->feels_like);
  } else {
    snprintf(fl_buf, sizeof(fl_buf), "FL --");
  }
  graphics_context_set_text_color(ctx, pal->muted);
  graphics_draw_text(ctx, fl_buf, f_sub, GRect(col1_x, fl_y, col1_w, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // Hi / Low with crisp vector triangles
  char hi_buf[8], lo_buf[8];
  if (w->high != TEMP_UNKNOWN) snprintf(hi_buf, sizeof(hi_buf), "%d", w->high);
  else snprintf(hi_buf, sizeof(hi_buf), "--");
  if (w->low != TEMP_UNKNOWN) snprintf(lo_buf, sizeof(lo_buf), "%d", w->low);
  else snprintf(lo_buf, sizeof(lo_buf), "--");

#if defined(PBL_PLATFORM_EMERY)
  GFont f_hl = f_sub;
#else
  GFont f_hl = f_sub_b;
#endif
  GSize hi_sz = graphics_text_layout_get_content_size(hi_buf, f_hl, GRect(0, 0, col1_w, 16),
                                                      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  GSize lo_sz = graphics_text_layout_get_content_size(lo_buf, f_hl, GRect(0, 0, col1_w, 16),
                                                      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int tri_w = 5;
  int tri_gap = 2;
  int pair_gap = IS_LARGE ? 6 : 3;
  int hl_total = tri_w + tri_gap + hi_sz.w + pair_gap + tri_w + tri_gap + lo_sz.w;
  int hl_x = col1_x + (col1_w - hl_total) / 2;
  if (hl_x < col1_x + 1) hl_x = col1_x + 1;

  icons_draw_tri_up(ctx, hl_x, hl_y + 7, pal->temp_hi);
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, hi_buf, f_hl, GRect(hl_x + tri_w + tri_gap, hl_y, hi_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  int lo_x = hl_x + tri_w + tri_gap + hi_sz.w + pair_gap;
  icons_draw_tri_down(ctx, lo_x, hl_y + 7, pal->temp_lo);
  graphics_draw_text(ctx, lo_buf, f_hl, GRect(lo_x + tri_w + tri_gap, hl_y, lo_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // ---- Col 2: Precipitation (Rain / Snow) ----
  bool is_snow = w->precip_snow != 0;
  const char *p_lbl = is_snow ? "SNOW" : "RAIN";
  GColor p_col = is_snow ? pal->precip_snow : pal->precip_rain;

  GSize pl_sz = graphics_text_layout_get_content_size(
      p_lbl, f_hdr, GRect(0, 0, col2_w, 16),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int p_icon_w = 7;
  int p_gap = 2;
  int p_total = p_icon_w + p_gap + pl_sz.w;
  int px = col2_x + (col2_w - p_total) / 2;

  icons_draw_precip(ctx, px, hdr_y + 5, is_snow, p_col);
  graphics_context_set_text_color(ctx, p_col);
  graphics_draw_text(ctx, p_lbl, f_hdr, GRect(px + p_icon_w + p_gap, hdr_y, pl_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char p_val[8];
  if (w->precip_pct >= 0) snprintf(p_val, sizeof(p_val), "%d%%", w->precip_pct);
  else snprintf(p_val, sizeof(p_val), "--");

  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, p_val, f_big, GRect(col2_x, big_y, col2_w, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  const char *p_sub = (w->precip_sub[0] != '\0') ? w->precip_sub : ((w->precip_pct == 0) ? "Dry" : "--");
  graphics_context_set_text_color(ctx, pal->muted);
  graphics_draw_text(ctx, p_sub, f_sub, GRect(col2_x, sub_y, col2_w, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // ---- Col 3: UV Index ----
  GColor uv_col = theme_uv_color(pal->is_dark, w->uv_index);
  GColor uv_hdr_col = pal->muted;
  GColor uv_icon_col = uv_col;
  GColor uv_bg = pal->bg;
  GColor uv_fg = uv_col;
  if (s_state.settings.uv_tint && theme_uv_tint_colors(pal->is_dark, w->uv_index, &uv_bg, &uv_fg)) {
    graphics_context_set_fill_color(ctx, uv_bg);
    graphics_fill_rect(ctx, GRect(col3_x, band4_y, col3_w, SCREEN_H - band4_y), 0, GCornerNone);
    uv_col = uv_fg;
    uv_hdr_col = uv_fg;
    uv_icon_col = uv_fg;
  }

  const char *uv_lbl = "UV";
  GSize uv_l_sz = graphics_text_layout_get_content_size(
      uv_lbl, f_hdr, GRect(0, 0, col3_w, 16),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int u_icon_w = 7;
  int u_gap = 3;
  int u_total = u_icon_w + u_gap + uv_l_sz.w;
  int ux = col3_x + (col3_w - u_total) / 2;

  icons_draw_uv(ctx, ux, hdr_y + 5, uv_icon_col);
  graphics_context_set_text_color(ctx, uv_hdr_col);
  graphics_draw_text(ctx, uv_lbl, f_hdr, GRect(ux + u_icon_w + u_gap, hdr_y, uv_l_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char uv_val[8];
  if (w->uv_index >= 0) snprintf(uv_val, sizeof(uv_val), "%d", w->uv_index);
  else snprintf(uv_val, sizeof(uv_val), "--");

  graphics_context_set_text_color(ctx, uv_col);
  graphics_draw_text(ctx, uv_val, f_big, GRect(col3_x, big_y, col3_w, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  const char *uv_tier = theme_uv_label(w->uv_index);
#if defined(PBL_PLATFORM_EMERY)
  GFont f_tier = f_sub;
#else
  GFont f_tier = f_sub_b;
#endif
  graphics_context_set_text_color(ctx, uv_col);
  graphics_draw_text(ctx, uv_tier, f_tier, GRect(col3_x, sub_y, col3_w, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static __attribute__((noinline)) void draw_band_sleep_footer(GContext *ctx, int band3_y, time_t now,
                                                             const RationalPalette *pal) {
  int col1_x = 0,                col1_w = SLEEP_COL_X1;
  int col2_x = SLEEP_COL_X1 + 1, col2_w = SLEEP_COL_X2 - SLEEP_COL_X1 - 1;
  int col3_x = SLEEP_COL_X2 + 1, col3_w = SCREEN_W - SLEEP_COL_X2 - 1;

#if defined(PBL_PLATFORM_EMERY)
  GFont f_lbl   = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  GFont f_val   = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont f_sleep = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  int lbl_y   = band3_y - 1;
  int val_y   = band3_y + 13;
  int sleep_y = band3_y + 17;
  int moon_cy = band3_y + 9;
  int moon_r  = 5;
  int bell_gap = 2;
#else
  GFont f_lbl   = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  GFont f_val   = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  GFont f_sleep = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  int lbl_y   = band3_y - 1;
  int val_y   = band3_y + 14;
  int sleep_y = band3_y + 14;
  int moon_cy = band3_y + 8;
  int moon_r  = 4;
  int bell_gap = 1;
#endif

  // ---- Col 1: Next Watch Alarm ----
  time_t next_alarm = 0;
  bool has_alarm = false;
#if defined(_PBL_API_EXISTS_alarm_service_peek_next)
  has_alarm = alarm_service_peek_next(&next_alarm);
#endif

  const char *alarm_lbl = "ALARM";
  char alarm_buf[10];
  if (has_alarm) {
    struct tm alarm_copy;
    struct tm *alarm_ptr = localtime(&next_alarm);
    const struct tm *alarm_tm = NULL;
    if (alarm_ptr) {
      alarm_copy = *alarm_ptr;
      alarm_tm = &alarm_copy;
    }
    format_short_time(alarm_tm, false, alarm_buf, sizeof(alarm_buf));
    if (alarm_tm && next_alarm > now && (next_alarm - now) >= SECONDS_PER_DAY &&
        alarm_tm->tm_wday >= 0 && alarm_tm->tm_wday < 7) {
      alarm_lbl = WDAYS[alarm_tm->tm_wday];
    }
  } else {
    snprintf(alarm_buf, sizeof(alarm_buf), "OFF");
  }

  GColor alarm_accent = has_alarm ? pal->precip_rain : pal->muted;
  GColor alarm_val_col = has_alarm ? pal->fg : pal->muted;

  GSize al_sz = graphics_text_layout_get_content_size(
      alarm_lbl, f_lbl, GRect(0, 0, col1_w, 16),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int bell_w = 9;
  int al_total = bell_w + bell_gap + al_sz.w;
  int ax = col1_x + (col1_w - al_total) / 2;
  if (ax < col1_x + 1) ax = col1_x + 1;

  icons_draw_alarm(ctx, ax, lbl_y + 4, alarm_accent);
  graphics_context_set_text_color(ctx, alarm_accent);
  graphics_draw_text(ctx, alarm_lbl, f_lbl, GRect(ax + bell_w + bell_gap, lbl_y, al_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_context_set_text_color(ctx, alarm_val_col);
  graphics_draw_text(ctx, alarm_buf, f_val, GRect(col1_x, val_y, col1_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // ---- Col 2: Crescent Moon + SLEEP ----
  GColor moon_col = PBL_IF_COLOR_ELSE(pal->is_dark ? GColorPastelYellow : GColorOxfordBlue, pal->fg);
  icons_draw_moon(ctx, col2_x + col2_w / 2, moon_cy, moon_r, moon_col, pal->bg);

  graphics_context_set_text_color(ctx, pal->muted);
  graphics_draw_text(ctx, "SLEEP", f_sleep, GRect(col2_x, sleep_y, col2_w, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // ---- Col 3: Next Upcoming Sunrise ----
  char rise_buf[10];
  time_t rise_time = 0;
  if (model_next_sunrise(&s_state, now, &rise_time)) {
    struct tm *rise_tm = localtime(&rise_time);
    format_short_time(rise_tm, false, rise_buf, sizeof(rise_buf));
  } else {
    snprintf(rise_buf, sizeof(rise_buf), "--:--");
  }

  const char *rise_lbl = "RISE";
  GSize rl_sz = graphics_text_layout_get_content_size(
      rise_lbl, f_lbl, GRect(0, 0, col3_w, 16),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int sun_icon_w = 11;
  int sun_gap = 2;
  int rl_total = sun_icon_w + sun_gap + rl_sz.w;
  int rx = col3_x + (col3_w - rl_total) / 2;

  icons_draw_sun_event(ctx, rx, lbl_y + 4, false, pal->sun_accent, pal->bg);
  graphics_context_set_text_color(ctx, pal->sun_accent);
  graphics_draw_text(ctx, rise_lbl, f_lbl, GRect(rx + sun_icon_w + sun_gap, lbl_y, rl_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, rise_buf, f_val, GRect(col3_x, val_y, col3_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static int get_active_pages(RationalPage out[4], bool is_sleep) {
  int n = 0;
  if (is_sleep) {
    out[n++] = PAGE_SLEEP_MAIN;
    out[n++] = PAGE_MAIN;
  } else {
    out[n++] = PAGE_MAIN;
  }
  if (s_state.settings.page_calendar) out[n++] = PAGE_CALENDAR;
  if (s_state.settings.page_weather)  out[n++] = PAGE_WEATHER;
  return n;
}

static __attribute__((noinline)) void draw_sleep_page(GContext *ctx, GRect unobstructed, bool show_full_height,
                                                      time_t now, const struct tm *local, const RationalPalette *pal) {
  int avail_h = show_full_height ? SCREEN_H : unobstructed.size.h;
  int band2_h = avail_h - BAND1_H - BAND3_H - 2;
  int min_band2 = IS_LARGE ? 48 : 36;
  if (band2_h < min_band2) band2_h = min_band2;

  int div2_y  = BAND2_Y + band2_h;
  int band3_y = div2_y + 1;

  draw_band1_header(ctx, local, pal);
  draw_band2_clock(ctx, band2_h, local, pal, true);
  draw_band_sleep_footer(ctx, band3_y, now, pal);

  // Draw crisp 1px grid dividers
  graphics_context_set_stroke_color(ctx, pal->divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(0, BAND1_H), GPoint(SCREEN_W - 1, BAND1_H));
  graphics_draw_line(ctx, GPoint(0, div2_y), GPoint(SCREEN_W - 1, div2_y));

  int v_end_y = band3_y + BAND3_H - 1;
  if (v_end_y >= SCREEN_H) v_end_y = SCREEN_H - 1;
  graphics_draw_line(ctx, GPoint(SLEEP_COL_X1, band3_y), GPoint(SLEEP_COL_X1, v_end_y));
  graphics_draw_line(ctx, GPoint(SLEEP_COL_X2, band3_y), GPoint(SLEEP_COL_X2, v_end_y));
}

static __attribute__((noinline)) void draw_main_page(GContext *ctx, GRect unobstructed, bool show_band4,
                                                     time_t now, const struct tm *local, const RationalPalette *pal) {
  int band2_h = BAND2_H_FULL;
  if (!show_band4) {
    // Smoothly adapt Band 2 height to fit Band 1 + Band 2 + Band 3 above Quick View with zero clipping
    int avail = unobstructed.size.h - BAND1_H - BAND3_H - 3;
    if (avail < band2_h) band2_h = avail;
    if (band2_h < 42) band2_h = 42;
  }

  int div2_y  = BAND2_Y + band2_h;
  int band3_y = div2_y + 1;
  int div3_y  = band3_y + BAND3_H;
  int band4_y = div3_y + 1;

  // Draw bands (cell backgrounds paint cleanly inside cell interiors)
  draw_band1_header(ctx, local, pal);
  bool main_tinted = draw_band2_clock(ctx, band2_h, local, pal, false);
  bool tz1_tinted = false, tz2_tinted = false;
  draw_band3_zones_sun(ctx, band3_y, now, pal, &tz1_tinted, &tz2_tinted);
  if (show_band4) {
    draw_band4_weather(ctx, band4_y, now, pal);
  }

  // Draw crisp 1px grid dividers on top
  graphics_context_set_stroke_color(ctx, pal->divider);
  graphics_context_set_stroke_width(ctx, 1);

  // Horizontal rules
  graphics_draw_line(ctx, GPoint(0, BAND1_H), GPoint(SCREEN_W - 1, BAND1_H));
  graphics_draw_line(ctx, GPoint(0, div2_y), GPoint(SCREEN_W - 1, div2_y));
  if (show_band4) {
    graphics_draw_line(ctx, GPoint(0, div3_y), GPoint(SCREEN_W - 1, div3_y));
  }

  // Vertical column dividers spanning Band 3 (and Band 4 when visible)
  int v_end_y = show_band4 ? (SCREEN_H - 1) : (div3_y - 1);
  graphics_draw_line(ctx, GPoint(COL_X1, band3_y), GPoint(COL_X1, v_end_y));
  graphics_draw_line(ctx, GPoint(COL_X2, band3_y), GPoint(COL_X2, v_end_y));

#if defined(PBL_COLOR)
  // Ensure dividers remain razor-sharp whenever adjacent shaded cells share the same tone as pal->divider
  GColor seam = pal->is_dark ? GColorBlack : GColorDarkGray;
  graphics_context_set_stroke_color(ctx, seam);
  if (tz1_tinted && tz2_tinted) {
    graphics_draw_line(ctx, GPoint(COL_X1, band3_y), GPoint(COL_X1, div3_y - 1));
  }
  if (main_tinted) {
    if (tz1_tinted) graphics_draw_line(ctx, GPoint(0, div2_y), GPoint(COL_X1, div2_y));
    if (tz2_tinted) graphics_draw_line(ctx, GPoint(COL_X1, div2_y), GPoint(COL_X2, div2_y));
  }
#else
  (void)main_tinted;
  (void)tz1_tinted;
  (void)tz2_tinted;
#endif
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  GRect unobstructed = layer_get_unobstructed_bounds(layer);
  bool show_band4 = (unobstructed.size.h >= SCREEN_H - 6);

  time_t now = time(NULL);
  struct tm local_copy;
  struct tm *local_ptr = localtime(&now);
  const struct tm *local = NULL;
  if (local_ptr) {
    local_copy = *local_ptr;
    local = &local_copy;
  }
  bool is_sleep = model_is_sleep_mode(&s_state, local);
  bool is_dark = model_is_dark_theme(&s_state, now);
  RationalPalette pal = theme_get_palette(is_dark);

  // Fill background
  graphics_context_set_fill_color(ctx, pal.bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Check active flick page (always snap to primary page when Timeline Quick View is active)
  RationalPage pages[4];
  int page_count = get_active_pages(pages, is_sleep);
  RationalPage active_page = (show_band4 && s_page_idx < page_count) ? pages[s_page_idx] : pages[0];

  if (active_page == PAGE_CALENDAR) {
    pages_draw_calendar(ctx, &s_state, now, local, &pal, s_page_idx, page_count);
    return;
  }
  if (active_page == PAGE_WEATHER) {
    pages_draw_weather_detail(ctx, &s_state, now, local, &pal, s_page_idx, page_count);
    return;
  }
  if (active_page == PAGE_SLEEP_MAIN) {
    draw_sleep_page(ctx, unobstructed, show_band4, now, local, &pal);
    return;
  }

  draw_main_page(ctx, unobstructed, show_band4, now, local, &pal);
}

// ---------------------------------------------------------------- services & messaging

static void request_redraw(void) {
  if (s_canvas_layer) {
    layer_mark_dirty(s_canvas_layer);
  }
}

static void sync_accel_subscription(void);
static void reset_to_main_page(void);

static bool compute_is_sleep_now(void) {
  time_t now = time(NULL);
  struct tm *local = localtime(&now);
  return model_is_sleep_mode(&s_state, local);
}

static void sync_sleep_state(void) {
  bool now_sleep = compute_is_sleep_now();
  if (now_sleep != s_in_sleep_mode) {
    s_in_sleep_mode = now_sleep;
    reset_to_main_page();
    sync_accel_subscription();
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  (void)units_changed;
  bool now_sleep = model_is_sleep_mode(&s_state, tick_time);
  if (now_sleep != s_in_sleep_mode) {
    s_in_sleep_mode = now_sleep;
    reset_to_main_page();
    sync_accel_subscription();
  }
  request_redraw();
}

static void battery_handler(BatteryChargeState state) {
  if (state.charge_percent == s_state.watch_batt.charge_percent &&
      state.is_charging == s_state.watch_batt.is_charging) {
    return;
  }
  s_state.watch_batt = state;
  request_redraw();
}

static void bt_handler(bool connected) {
  bool was_connected = s_state.bt_connected;
  if (was_connected == connected) {
    return;
  }
  s_state.bt_connected = connected;
  if (was_connected && !connected && s_state.settings.bt_vibe) {
    vibes_double_pulse();
  }
  request_redraw();
}

static void cancel_page_timer(void) {
  if (s_page_timer) {
    app_timer_cancel(s_page_timer);
    s_page_timer = NULL;
  }
}

static void reset_to_main_page(void) {
  cancel_page_timer();
  s_pending_tap_ms = 0;
  if (s_page_idx != 0) {
    s_page_idx = 0;
    request_redraw();
  }
}

static void page_timeout_cb(void *context) {
  (void)context;
  s_page_timer = NULL;
  s_pending_tap_ms = 0;
  if (s_page_idx != 0) {
    s_page_idx = 0;
    request_redraw();
  }
}

static void accel_tap_handler(AccelAxisType axis, int32_t direction) {
  (void)axis;
  (void)direction;

  if (s_canvas_layer) {
    GRect unobstructed = layer_get_unobstructed_bounds(s_canvas_layer);
    if (unobstructed.size.h < SCREEN_H - 6) {
      return; // Ignore wrist flicks while Timeline Quick View is open
    }
  }

  s_in_sleep_mode = compute_is_sleep_now();
  RationalPage pages[4];
  int count = get_active_pages(pages, s_in_sleep_mode);
  if (count <= 1) {
    return;
  }

  time_t sec = 0;
  uint16_t ms = 0;
  time_ms(&sec, &ms);
  uint32_t now_ms = (uint32_t)sec * 1000u + (uint32_t)ms;
  if (now_ms == 0) now_ms = 1u;

  // Ignore residual shake right after a page switch
  if (s_last_switch_ms != 0 && (now_ms - s_last_switch_ms) < 350u) {
    return;
  }

  // On Main page in Double Flick mode (default), require 2 flicks within 200..1400 ms to open Page 1
  if (s_page_idx == 0 && s_state.settings.page_flick == FLICK_DOUBLE) {
    if (s_pending_tap_ms == 0 || (now_ms - s_pending_tap_ms) > 1400u) {
      s_pending_tap_ms = now_ms;
      return;
    }
    if ((now_ms - s_pending_tap_ms) < 200u) {
      return; // Same-flick bounce
    }
    s_pending_tap_ms = 0;
  } else {
    s_pending_tap_ms = 0;
  }

  s_last_switch_ms = now_ms;
  s_page_idx = (uint8_t)((s_page_idx + 1) % count);
  cancel_page_timer();
  if (s_page_idx != 0) {
    uint8_t timeout_s = s_state.settings.page_timeout_sec;
    if (timeout_s < 4 || timeout_s > 30) timeout_s = 8;
    s_page_timer = app_timer_register((uint32_t)timeout_s * 1000u, page_timeout_cb, NULL);
  }
  request_redraw();
}

static void sync_accel_subscription(void) {
  s_in_sleep_mode = compute_is_sleep_now();
  RationalPage pages[4];
  int count = get_active_pages(pages, s_in_sleep_mode);
  if (count > 1) {
    if (!s_accel_subscribed) {
      accel_tap_service_subscribe(accel_tap_handler);
      s_accel_subscribed = true;
    }
    if (s_page_idx >= count) {
      reset_to_main_page();
    }
  } else {
    if (s_accel_subscribed) {
      accel_tap_service_unsubscribe();
      s_accel_subscribed = false;
    }
    reset_to_main_page();
  }
}

static void unobstructed_change(AnimationProgress progress, void *context) {
  (void)progress;
  (void)context;
  if (s_canvas_layer && s_page_idx != 0) {
    GRect unobstructed = layer_get_unobstructed_bounds(s_canvas_layer);
    if (unobstructed.size.h < SCREEN_H - 6) {
      cancel_page_timer();
      s_page_idx = 0;
    }
  }
  request_redraw();
}

static void unobstructed_did_change(void *context) {
  (void)context;
  if (s_canvas_layer && s_page_idx != 0) {
    GRect unobstructed = layer_get_unobstructed_bounds(s_canvas_layer);
    if (unobstructed.size.h < SCREEN_H - 6) {
      cancel_page_timer();
      s_page_idx = 0;
    }
  }
  request_redraw();
}

static int32_t tuple_to_int32(const Tuple *t) {
  if (!t) return 0;
  if (t->type == TUPLE_UINT) {
    if (t->length == 1) return (int32_t)t->value->uint8;
    if (t->length == 2) return (int32_t)t->value->uint16;
    return (int32_t)t->value->uint32;
  }
  if (t->length == 1) return (int32_t)t->value->int8;
  if (t->length == 2) return (int32_t)t->value->int16;
  return t->value->int32;
}

static void inbox_received_callback(DictionaryIterator *iter, void *context) {
  (void)context;
  // Keep previous snapshots in static storage rather than the 2KB app stack on flint
  static RationalWeather prev_weather;
  static RationalSettings prev_settings;
  static RationalWeatherDetail prev_detail;
  static RationalCalendar prev_cal;
  prev_weather = s_state.weather;
  prev_settings = s_state.settings;
  prev_detail = s_state.weather_detail;
  prev_cal = s_state.calendar;

  Tuple *t;

  // Weather + Phone state (preserve cached values when incoming sentinel is unknown)
  if ((t = dict_find(iter, MESSAGE_KEY_Temp))) {
    int32_t v = tuple_to_int32(t);
    if (v != TEMP_UNKNOWN) {
      s_state.weather.temp = (int16_t)v;
      s_state.weather.valid = 1;
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_FeelsLike))) {
    int32_t v = tuple_to_int32(t);
    if (v != TEMP_UNKNOWN) s_state.weather.feels_like = (int16_t)v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_TempHigh))) {
    int32_t v = tuple_to_int32(t);
    if (v != TEMP_UNKNOWN) s_state.weather.high = (int16_t)v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_TempLow))) {
    int32_t v = tuple_to_int32(t);
    if (v != TEMP_UNKNOWN) s_state.weather.low = (int16_t)v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_CondCode))) {
    int32_t v = tuple_to_int32(t);
    if (v > 0) s_state.weather.cond_code = (uint8_t)v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PrecipPct))) {
    int32_t v = tuple_to_int32(t);
    if (v >= 0) s_state.weather.precip_pct = (int8_t)v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PrecipSnow)) && s_state.weather.precip_pct >= 0) {
    s_state.weather.precip_snow = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PrecipSub))) {
    const char *s = t->value->cstring;
    if (s[0] != '\0' && strcmp(s_state.weather.precip_sub, s) != 0) {
      memset(s_state.weather.precip_sub, 0, sizeof(s_state.weather.precip_sub));
      snprintf(s_state.weather.precip_sub, sizeof(s_state.weather.precip_sub), "%s", s);
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_UvIndex))) {
    int32_t v = tuple_to_int32(t);
    if (v >= 0) s_state.weather.uv_index = (int8_t)v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_SunriseToday))) {
    int32_t v = tuple_to_int32(t);
    if (v > 0) s_state.weather.sunrise_today = v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_SunsetToday))) {
    int32_t v = tuple_to_int32(t);
    if (v > 0) s_state.weather.sunset_today = v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_SunriseNext))) {
    int32_t v = tuple_to_int32(t);
    if (v > 0) s_state.weather.sunrise_next = v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PhoneBatt))) {
    int32_t v = tuple_to_int32(t);
    if (v >= 0) s_state.weather.phone_batt = (int8_t)v;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PhoneCharging))) {
    s_state.weather.phone_charging = tuple_to_int32(t) ? 1 : 0;
  }

  // Settings
  if ((t = dict_find(iter, MESSAGE_KEY_ThemeMode))) {
    int32_t m = tuple_to_int32(t);
    if (m >= 0 && m <= 3) {
      s_state.settings.theme_mode = (uint8_t)m;
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_ShadeMain))) {
    s_state.settings.shade_main = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_ShadeSub))) {
    s_state.settings.shade_sub = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_ShadeWindow))) {
    s_state.settings.shade_window = (tuple_to_int32(t) == SHADE_WINDOW_NIGHT) ? SHADE_WINDOW_NIGHT : SHADE_WINDOW_PM;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_UvTint))) {
    s_state.settings.uv_tint = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_BtVibe))) {
    s_state.settings.bt_vibe = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_Tz1Label))) {
    const char *s = t->value->cstring;
    if (s[0] != '\0' && strcmp(s_state.settings.tz1_label, s) != 0) {
      memset(s_state.settings.tz1_label, 0, sizeof(s_state.settings.tz1_label));
      snprintf(s_state.settings.tz1_label, sizeof(s_state.settings.tz1_label), "%s", s);
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_Tz1Offset))) {
    s_state.settings.tz1_offset_min = (int16_t)tuple_to_int32(t);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_Tz1Is24h))) {
    s_state.settings.tz1_is_24h = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_Tz2Label))) {
    const char *s = t->value->cstring;
    if (s[0] != '\0' && strcmp(s_state.settings.tz2_label, s) != 0) {
      memset(s_state.settings.tz2_label, 0, sizeof(s_state.settings.tz2_label));
      snprintf(s_state.settings.tz2_label, sizeof(s_state.settings.tz2_label), "%s", s);
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_Tz2Offset))) {
    s_state.settings.tz2_offset_min = (int16_t)tuple_to_int32(t);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_Tz2Is24h))) {
    s_state.settings.tz2_is_24h = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PageCal))) {
    s_state.settings.page_calendar = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PageWeather))) {
    s_state.settings.page_weather = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PageTimeout))) {
    int32_t v = tuple_to_int32(t);
    if (v >= 4 && v <= 30) {
      s_state.settings.page_timeout_sec = (uint8_t)v;
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PageFlick))) {
    s_state.settings.page_flick = (tuple_to_int32(t) == FLICK_SINGLE) ? FLICK_SINGLE : FLICK_DOUBLE;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_SleepEnabled))) {
    s_state.settings.sleep_enabled = tuple_to_int32(t) ? 1 : 0;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_SleepSched))) {
    const char *s = t->value->cstring;
    model_parse_sleep_sched(s, &s_state.settings);
  }

  // Detailed Weather (Page 2)
  if ((t = dict_find(iter, MESSAGE_KEY_WxCity))) {
    const char *s = t->value->cstring;
    if (s[0] != '\0' && strcmp(s_state.weather_detail.city, s) != 0) {
      memset(s_state.weather_detail.city, 0, sizeof(s_state.weather_detail.city));
      snprintf(s_state.weather_detail.city, sizeof(s_state.weather_detail.city), "%s", s);
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_WxCond))) {
    const char *s = t->value->cstring;
    if (s[0] != '\0' && strcmp(s_state.weather_detail.cond_text, s) != 0) {
      memset(s_state.weather_detail.cond_text, 0, sizeof(s_state.weather_detail.cond_text));
      snprintf(s_state.weather_detail.cond_text, sizeof(s_state.weather_detail.cond_text), "%s", s);
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_WxHumid))) {
    int32_t v = tuple_to_int32(t);
    if (v >= 0 && v <= 100) {
      s_state.weather_detail.humidity = (int8_t)v;
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_WxWind))) {
    const char *s = t->value->cstring;
    if (s[0] != '\0' && strcmp(s_state.weather_detail.wind_text, s) != 0) {
      memset(s_state.weather_detail.wind_text, 0, sizeof(s_state.weather_detail.wind_text));
      snprintf(s_state.weather_detail.wind_text, sizeof(s_state.weather_detail.wind_text), "%s", s);
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_WxHours))) {
    model_parse_wx_hours(t->value->cstring, &s_state.weather_detail);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_WxDays))) {
    model_parse_wx_days(t->value->cstring, &s_state.weather_detail);
  }

  // Calendar (Page 1)
  if ((t = dict_find(iter, MESSAGE_KEY_CalStatus))) {
    int32_t v = tuple_to_int32(t);
    if (v >= 0 && v <= 2) {
      s_state.calendar.status = (uint8_t)v;
    }
  }
  if ((t = dict_find(iter, MESSAGE_KEY_CalData))) {
    model_parse_calendar(t->value->cstring, &s_state.calendar);
  }

  // Only write flash and redraw when persisted state actually changed (saves flash wear & power)
  bool weather_changed  = (memcmp(&prev_weather, &s_state.weather, sizeof(RationalWeather)) != 0);
  bool settings_changed = (memcmp(&prev_settings, &s_state.settings, sizeof(RationalSettings)) != 0);
  bool detail_changed   = (memcmp(&prev_detail, &s_state.weather_detail, sizeof(RationalWeatherDetail)) != 0);
  bool cal_changed      = (memcmp(&prev_cal, &s_state.calendar, sizeof(RationalCalendar)) != 0);

  if (weather_changed) {
    model_save_weather(&s_state.weather);
  }
  if (settings_changed) {
    model_save_settings(&s_state.settings);
    sync_sleep_state();
    sync_accel_subscription();
  }
  if (detail_changed) {
    model_save_weather_detail(&s_state.weather_detail);
  }
  if (cal_changed) {
    model_save_calendar(&s_state.calendar);
  }
  if (weather_changed || settings_changed || detail_changed || cal_changed) {
    request_redraw();
  }
}

static void send_watch_ready_cb(void *context) {
  (void)context;
  s_ready_timer = NULL;
  if (!s_state.bt_connected) return;
  DictionaryIterator *iter = NULL;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK && iter) {
    dict_write_int32(iter, MESSAGE_KEY_WatchReady, 1);
    app_message_outbox_send();
  }
}

// ---------------------------------------------------------------- window lifecycle

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_canvas_layer = layer_create(bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(root, s_canvas_layer);

  UnobstructedAreaHandlers unobstructed_handlers = {
    .change = unobstructed_change,
    .did_change = unobstructed_did_change
  };
  unobstructed_area_service_subscribe(unobstructed_handlers, NULL);
}

static void window_unload(Window *window) {
  (void)window;
  unobstructed_area_service_unsubscribe();
  if (s_canvas_layer) {
    layer_destroy(s_canvas_layer);
    s_canvas_layer = NULL;
  }
}

static void init(void) {
  model_init(&s_state);

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload
  });
  window_stack_push(s_window, true);

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  battery_state_service_subscribe(battery_handler);
  connection_service_subscribe((ConnectionHandlers) {
    .pebble_app_connection_handler = bt_handler
  });
  s_in_sleep_mode = compute_is_sleep_now();
  sync_accel_subscription();

  app_message_register_inbox_received(inbox_received_callback);
  uint32_t inbox_sz = 1280;
  uint32_t max_in = app_message_inbox_size_maximum();
  if (inbox_sz > max_in) inbox_sz = max_in;
  app_message_open(inbox_sz, 128);

  s_ready_timer = app_timer_register(400, send_watch_ready_cb, NULL);
}

static void deinit(void) {
  if (s_ready_timer) {
    app_timer_cancel(s_ready_timer);
    s_ready_timer = NULL;
  }
  cancel_page_timer();
  if (s_accel_subscribed) {
    accel_tap_service_unsubscribe();
    s_accel_subscribed = false;
  }
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
  app_message_deregister_callbacks();
  if (s_window) {
    window_destroy(s_window);
    s_window = NULL;
  }
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
