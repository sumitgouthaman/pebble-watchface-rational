#include "pages.h"
#include "icons.h"
#include "clock_font.h"
#include <string.h>

static const char *const WDAYS[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };

#if defined(PBL_PLATFORM_EMERY)
  #define P_SCREEN_W  200
  #define P_SCREEN_H  228
  #define P_HEADER_H  26
  #define P_DOTS_Y    216
  #define P_DOTS_CY   222
  #define P_IS_LARGE  true
#else
  #define P_SCREEN_W  144
  #define P_SCREEN_H  168
  #define P_HEADER_H  22
  #define P_DOTS_Y    158
  #define P_DOTS_CY   162
  #define P_IS_LARGE  false
#endif

// ---------------------------------------------------------------- shared chrome

static void format_time_12h_compact(const struct tm *tm_val, char *buf, size_t len) {
  if (!tm_val) {
    snprintf(buf, len, "--:--");
    return;
  }
  int h = tm_val->tm_hour % 12;
  if (h == 0) h = 12;
  char ap = (tm_val->tm_hour >= 12) ? 'p' : 'a';
  snprintf(buf, len, "%d:%02d%c", h, tm_val->tm_min, ap);
}

static __attribute__((noinline)) void draw_page_header(GContext *ctx, const char *title,
                             const struct tm *local, const RationalPalette *pal) {
  char time_buf[8];
  const char *ampm = "AM";
  if (local) {
    int h = local->tm_hour % 12;
    if (h == 0) h = 12;
    snprintf(time_buf, sizeof(time_buf), "%d:%02d", h, local->tm_min);
    ampm = (local->tm_hour >= 12) ? "PM" : "AM";
  } else {
    snprintf(time_buf, sizeof(time_buf), "--:--");
  }

#if defined(PBL_PLATFORM_EMERY)
  BoxyFontMetrics m = {
    .digit_h = 18,
    .digit_w = 10,
    .stroke  = 3,
    .gap     = 2,
    .colon_w = 3,
    .one_pad = 1
  };
  GFont f_ampm = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  GSize ap_sz = graphics_text_layout_get_content_size(
      ampm, f_ampm, GRect(0, 0, 28, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int right_margin = 4;
  int ap_gap = 2;
  int clk_w = clock_font_measure_width(time_buf, &m);
  int ap_x = P_SCREEN_W - right_margin - ap_sz.w;
  int clk_x = ap_x - ap_gap - clk_w;
  int clk_y = 4;
  int ap_y = 7;

  clock_font_draw_time(ctx, time_buf, clk_x, clk_y, &m, pal->fg);
  graphics_context_set_text_color(ctx, pal->muted);
  graphics_draw_text(ctx, ampm, f_ampm, GRect(ap_x, ap_y, ap_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  int title_x = 5;
  int title_w = clk_x - title_x - 4;
  if (title_w < 20) title_w = 20;
  GFont f_title = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  int title_y = 1;
  GSize t_sz = graphics_text_layout_get_content_size(
      title, f_title, GRect(0, 0, P_SCREEN_W, 24), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  if (t_sz.w > title_w) {
    f_title = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    title_y = 4;
  }
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, title, f_title, GRect(title_x, title_y, title_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
#else
  BoxyFontMetrics m = {
    .digit_h = 14,
    .digit_w = 8,
    .stroke  = 2,
    .gap     = 2,
    .colon_w = 2,
    .one_pad = 1
  };
  GFont f_ampm = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  const char *ap_short = (ampm[0] == 'P') ? "p" : "a";
  GSize ap_sz = graphics_text_layout_get_content_size(
      ap_short, f_ampm, GRect(0, 0, 14, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int right_margin = 3;
  int ap_gap = 1;
  int clk_w = clock_font_measure_width(time_buf, &m);
  int ap_x = P_SCREEN_W - right_margin - ap_sz.w;
  int clk_x = ap_x - ap_gap - clk_w;
  int clk_y = 4;
  int ap_y = 4;

  clock_font_draw_time(ctx, time_buf, clk_x, clk_y, &m, pal->fg);
  graphics_context_set_text_color(ctx, pal->muted);
  graphics_draw_text(ctx, ap_short, f_ampm, GRect(ap_x, ap_y, ap_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  int title_x = 3;
  int title_w = clk_x - title_x - 3;
  if (title_w < 20) title_w = 20;
  GFont f_title = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, title, f_title, GRect(title_x, 2, title_w, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
#endif

  graphics_context_set_stroke_color(ctx, pal->divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(0, P_HEADER_H), GPoint(P_SCREEN_W - 1, P_HEADER_H));
}

static __attribute__((noinline)) void draw_page_dots(GContext *ctx, int active_idx, int total_pages, const RationalPalette *pal) {
  if (total_pages <= 1) return;
  int r = P_IS_LARGE ? 3 : 2;
  int spacing = P_IS_LARGE ? 14 : 11;
  int span = (total_pages - 1) * spacing;
  int start_x = (P_SCREEN_W - span) / 2;

  graphics_context_set_stroke_width(ctx, 1);
  for (int i = 0; i < total_pages; i++) {
    GPoint c = GPoint(start_x + i * spacing, P_DOTS_CY);
    if (i == active_idx) {
      graphics_context_set_fill_color(ctx, pal->fg);
      graphics_fill_circle(ctx, c, r);
    } else {
      graphics_context_set_stroke_color(ctx, pal->muted);
      graphics_draw_circle(ctx, c, r);
    }
  }
}

// ---------------------------------------------------------------- Page 1: Calendar

static bool same_local_day(const struct tm *a, const struct tm *b) {
  if (!a || !b) return false;
  return (a->tm_year == b->tm_year && a->tm_yday == b->tm_yday);
}

static bool is_tomorrow_local(const struct tm *ev_tm, time_t now) {
  if (!ev_tm) return false;
  time_t tom = now + 86400;
  struct tm *tom_ptr = localtime(&tom);
  if (!tom_ptr) return false;
  return (ev_tm->tm_year == tom_ptr->tm_year && ev_tm->tm_yday == tom_ptr->tm_yday);
}

static __attribute__((noinline)) void draw_section_header(GContext *ctx, int y, const char *label, int overflow_count,
                                GColor accent, const RationalPalette *pal) {
  GFont f = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  int x = P_IS_LARGE ? 6 : 4;
  int text_y = y - 2;

  GSize lbl_sz = graphics_text_layout_get_content_size(
      label, f, GRect(0, 0, 100, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);

  graphics_context_set_text_color(ctx, accent);
  graphics_draw_text(ctx, label, f, GRect(x, text_y, lbl_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  int right_limit = P_SCREEN_W - (P_IS_LARGE ? 6 : 4);
  if (overflow_count > 0) {
    char more_buf[16];
    snprintf(more_buf, sizeof(more_buf), "+%d", overflow_count);
    GSize m_sz = graphics_text_layout_get_content_size(
        more_buf, f, GRect(0, 0, 32, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
    graphics_context_set_text_color(ctx, pal->muted);
    graphics_draw_text(ctx, more_buf, f, GRect(right_limit - m_sz.w, text_y, m_sz.w + 2, 16),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
    right_limit -= (m_sz.w + 5);
  }

  int line_x = x + lbl_sz.w + 5;
  int line_y = y + 7;
  if (line_x < right_limit - 4) {
    graphics_context_set_stroke_color(ctx, pal->divider);
    graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_line(ctx, GPoint(line_x, line_y), GPoint(right_limit, line_y));
  }
}

static void format_event_meta(const CalEvent *ev, bool is_today, time_t now,
                              char *buf, size_t len, bool *out_ongoing) {
  *out_ongoing = false;
  time_t st = (time_t)ev->start_ts;
  struct tm st_copy;
  struct tm *st_ptr = localtime(&st);
  const struct tm *st_tm = NULL;
  if (st_ptr) {
    st_copy = *st_ptr;
    st_tm = &st_copy;
  }

  if (is_today) {
    if (ev->all_day) {
      snprintf(buf, len, "ALL DAY");
      return;
    }
    bool ongoing = (ev->start_ts <= (int32_t)now) &&
                   (ev->end_ts > (int32_t)now || (ev->end_ts == 0 && ev->start_ts + 3600 > (int32_t)now));
    *out_ongoing = ongoing;
    char t1[10];
    format_time_12h_compact(st_tm, t1, sizeof(t1));
    if (ongoing && ev->end_ts > (int32_t)now) {
      time_t et = (time_t)ev->end_ts;
      struct tm *et_ptr = localtime(&et);
      char t2[10];
      format_time_12h_compact(et_ptr, t2, sizeof(t2));
      snprintf(buf, len, "NOW - %s", t2);
    } else if (ongoing) {
      snprintf(buf, len, "NOW (%s)", t1);
    } else if (P_IS_LARGE && ev->end_ts > ev->start_ts) {
      time_t et = (time_t)ev->end_ts;
      struct tm *et_ptr = localtime(&et);
      char t2[10];
      format_time_12h_compact(et_ptr, t2, sizeof(t2));
      snprintf(buf, len, "%s - %s", t1, t2);
    } else {
      snprintf(buf, len, "%s", t1);
    }
  } else {
    const char *day_str = "---";
    if (is_tomorrow_local(st_tm, now)) {
      day_str = "TOM";
    } else if (st_tm && st_tm->tm_wday >= 0 && st_tm->tm_wday < 7) {
      day_str = WDAYS[st_tm->tm_wday];
    }

    if (ev->all_day) {
      snprintf(buf, len, "%s · ALL DAY", day_str);
    } else {
      char t1[10];
      format_time_12h_compact(st_tm, t1, sizeof(t1));
      snprintf(buf, len, "%s · %s", day_str, t1);
    }
  }
}

static __attribute__((noinline)) void draw_event_row(GContext *ctx, int y, const CalEvent *ev, bool is_today,
                           time_t now, const RationalPalette *pal) {
  char meta[24];
  bool ongoing = false;
  format_event_meta(ev, is_today, now, meta, sizeof(meta), &ongoing);

  GColor bar_col;
  GColor meta_col;
  if (ongoing) {
    bar_col = PBL_IF_COLOR_ELSE(pal->is_dark ? GColorBrightGreen : GColorIslamicGreen, pal->fg);
    meta_col = bar_col;
  } else if (is_today) {
    bar_col = PBL_IF_COLOR_ELSE(pal->is_dark ? GColorPictonBlue : GColorCobaltBlue, pal->fg);
    meta_col = pal->muted;
  } else {
    bar_col = pal->divider;
    meta_col = pal->muted;
  }

#if defined(PBL_PLATFORM_EMERY)
  int bar_x = 6;
  int bar_w = 2;
  int bar_h = 26;
  graphics_context_set_fill_color(ctx, bar_col);
  graphics_fill_rect(ctx, GRect(bar_x, y + 3, bar_w, bar_h), 0, GCornerNone);

  int text_x = bar_x + bar_w + 5;
  int text_w = P_SCREEN_W - text_x - 5;
  GFont f_meta = fonts_get_system_font(ongoing ? FONT_KEY_GOTHIC_14_BOLD : FONT_KEY_GOTHIC_14);
  GFont f_title = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);

  graphics_context_set_text_color(ctx, meta_col);
  graphics_draw_text(ctx, meta, f_meta, GRect(text_x, y - 2, text_w, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, ev->title, f_title, GRect(text_x, y + 10, text_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
#else
  int bar_x = 4;
  int bar_w = is_today ? 2 : 1;
  int bar_h = 21;
  graphics_context_set_fill_color(ctx, bar_col);
  graphics_fill_rect(ctx, GRect(bar_x, y + 2, bar_w, bar_h), 0, GCornerNone);

  int text_x = bar_x + 5;
  int text_w = P_SCREEN_W - text_x - 3;
  GFont f_meta = fonts_get_system_font(ongoing ? FONT_KEY_GOTHIC_14_BOLD : FONT_KEY_GOTHIC_14);
  GFont f_title = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);

  graphics_context_set_text_color(ctx, meta_col);
  graphics_draw_text(ctx, meta, f_meta, GRect(text_x, y - 3, text_w, 15),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, ev->title, f_title, GRect(text_x, y + 9, text_w, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
#endif
}

void pages_draw_calendar(GContext *ctx, const RationalState *state, time_t now,
                         const struct tm *local, const RationalPalette *pal,
                         int active_idx, int total_pages) {
  draw_page_header(ctx, "CALENDAR", local, pal);

  const RationalCalendar *cal = &state->calendar;
  int content_top = P_HEADER_H + 1;
  int content_h = P_DOTS_Y - content_top;

  // Handle permission / unavailable / initial sync states cleanly
  if (cal->status == CAL_STATUS_PERMISSION_DENIED) {
    GFont f_t = fonts_get_system_font(P_IS_LARGE ? FONT_KEY_GOTHIC_18_BOLD : FONT_KEY_GOTHIC_14_BOLD);
    GFont f_b = fonts_get_system_font(FONT_KEY_GOTHIC_14);
    int pad = P_IS_LARGE ? 14 : 8;
    int cy = content_top + content_h / 2 - 28;
    graphics_context_set_text_color(ctx, pal->fg);
    graphics_draw_text(ctx, "Calendar Access", f_t, GRect(pad, cy, P_SCREEN_W - pad * 2, 24),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
    graphics_context_set_text_color(ctx, pal->muted);
    graphics_draw_text(ctx, "Allow Calendar permission in the Pebble app to show events.",
                       f_b, GRect(pad, cy + 24, P_SCREEN_W - pad * 2, 54),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
    draw_page_dots(ctx, active_idx, total_pages, pal);
    return;
  }

  if (cal->status == CAL_STATUS_UNAVAILABLE) {
    GFont f_b = fonts_get_system_font(FONT_KEY_GOTHIC_14);
    int pad = P_IS_LARGE ? 14 : 8;
    graphics_context_set_text_color(ctx, pal->muted);
    graphics_draw_text(ctx, "Calendar data is unavailable on your phone.",
                       f_b, GRect(pad, content_top + content_h / 2 - 18, P_SCREEN_W - pad * 2, 42),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
    draw_page_dots(ctx, active_idx, total_pages, pal);
    return;
  }

  if (!cal->synced && cal->count == 0) {
    GFont f_b = fonts_get_system_font(FONT_KEY_GOTHIC_14);
    graphics_context_set_text_color(ctx, pal->muted);
    graphics_draw_text(ctx, "Syncing calendar...",
                       f_b, GRect(8, content_top + content_h / 2 - 10, P_SCREEN_W - 16, 20),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    draw_page_dots(ctx, active_idx, total_pages, pal);
    return;
  }

  // Partition cached upcoming events dynamically into TODAY and LATER
  int today_idx[CAL_MAX_EVENTS];
  int later_idx[CAL_MAX_EVENTS];
  int today_count = 0;
  int later_count = 0;

  for (int i = 0; i < cal->count && i < CAL_MAX_EVENTS; i++) {
    const CalEvent *ev = &cal->events[i];
    if (ev->start_ts <= 0 || ev->title[0] == '\0') continue;

    time_t st = (time_t)ev->start_ts;
    struct tm st_copy;
    struct tm *st_ptr = localtime(&st);
    const struct tm *st_tm = NULL;
    if (st_ptr) {
      st_copy = *st_ptr;
      st_tm = &st_copy;
    }

    if (ev->all_day) {
      if (ev->end_ts > 0 && ev->end_ts <= (int32_t)now) continue;
      if (ev->end_ts == 0 && st_tm && local) {
        if (st_tm->tm_year < local->tm_year ||
            (st_tm->tm_year == local->tm_year && st_tm->tm_yday < local->tm_yday)) {
          continue;
        }
      }
      if ((ev->start_ts <= (int32_t)now) || same_local_day(st_tm, local)) {
        today_idx[today_count++] = i;
      } else {
        later_idx[later_count++] = i;
      }
    } else {
      if (ev->end_ts > 0 && ev->end_ts <= (int32_t)now) continue;
      if (ev->end_ts == 0 && ev->start_ts + 3600 <= (int32_t)now) continue;
      if (ev->start_ts <= (int32_t)now || same_local_day(st_tm, local)) {
        today_idx[today_count++] = i;
      } else {
        later_idx[later_count++] = i;
      }
    }
  }

  int max_total = P_IS_LARGE ? 4 : 3;
  int show_today = today_count;
  int show_later = later_count;
  if (show_today + show_later > max_total) {
    if (P_IS_LARGE && today_count >= 2 && later_count >= 2) {
      show_today = 2;
      show_later = 2;
    } else {
      int reserve_later = (later_count > 0) ? 1 : 0;
      show_today = today_count;
      if (show_today > max_total - reserve_later) show_today = max_total - reserve_later;
      show_later = max_total - show_today;
      if (show_later > later_count) {
        show_later = later_count;
        show_today = max_total - show_later;
        if (show_today > today_count) show_today = today_count;
      }
    }
  }

  GColor today_accent = PBL_IF_COLOR_ELSE(pal->is_dark ? GColorPictonBlue : GColorCobaltBlue, pal->fg);
  GColor later_accent = pal->muted;

  int hdr_h    = P_IS_LARGE ? 18 : 15;
  int empty_h  = P_IS_LARGE ? 20 : 16;
  int sec_gap  = P_IS_LARGE ? 6 : 4;
  int row_h    = P_IS_LARGE ? 32 : 27;
  // Slightly tighten row stride on emery only when 4 rows + an empty placeholder share the screen
  if (P_IS_LARGE && (show_today + show_later == 4) && (show_today == 0 || show_later == 0)) {
    row_h = 30;
  }

  int y = content_top + (P_IS_LARGE ? 3 : 1);

  // ---- TODAY section ----
  draw_section_header(ctx, y, "TODAY", today_count - show_today, today_accent, pal);
  y += hdr_h;

  if (show_today == 0) {
    graphics_context_set_text_color(ctx, pal->muted);
    graphics_draw_text(ctx, "No more events today",
                       fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(P_IS_LARGE ? 10 : 6, y - 2, P_SCREEN_W - 16, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    y += empty_h;
  } else {
    for (int i = 0; i < show_today; i++) {
      draw_event_row(ctx, y, &cal->events[today_idx[i]], true, now, pal);
      y += row_h;
    }
  }

  y += sec_gap;

  // ---- LATER section ----
  draw_section_header(ctx, y, "LATER", later_count - show_later, later_accent, pal);
  y += hdr_h;

  if (show_later == 0) {
    graphics_context_set_text_color(ctx, pal->muted);
    graphics_draw_text(ctx, "No upcoming events",
                       fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(P_IS_LARGE ? 10 : 6, y - 2, P_SCREEN_W - 16, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  } else {
    for (int i = 0; i < show_later; i++) {
      draw_event_row(ctx, y, &cal->events[later_idx[i]], false, now, pal);
      y += row_h;
    }
  }

  draw_page_dots(ctx, active_idx, total_pages, pal);
}

// ---------------------------------------------------------------- Page 2: Detailed Weather

static const char *fallback_cond_phrase(WeatherCondition code, bool is_night) {
  switch (code) {
    case COND_SUN:           return is_night ? "Clear" : "Sunny";
    case COND_PARTLY_CLOUDY: return "Partly Cloudy";
    case COND_CLOUDY:        return "Cloudy";
    case COND_LIGHT_RAIN:    return "Light Rain";
    case COND_HEAVY_RAIN:    return "Heavy Rain";
    case COND_LIGHT_SNOW:    return "Light Snow";
    case COND_HEAVY_SNOW:    return "Heavy Snow";
    case COND_RAIN_AND_SNOW: return "Rain & Snow";
    default:                 return "Weather";
  }
}

static void format_hour_label(uint8_t hr, char *buf, size_t len) {
  char ap = (hr >= 12) ? 'p' : 'a';
  int h12 = hr % 12;
  if (h12 == 0) h12 = 12;
  snprintf(buf, len, "%d%c", h12, ap);
}

static bool is_hour_night(uint8_t hr, time_t rise, time_t set) {
  int rise_hr = 6;
  int set_hr = 19;
  if (rise > 0 && set > 0) {
    struct tm *r_tm = localtime(&rise);
    if (r_tm) rise_hr = r_tm->tm_hour;
    struct tm *s_tm = localtime(&set);
    if (s_tm) set_hr = s_tm->tm_hour;
  }
  return (hr < rise_hr || hr >= set_hr);
}

void pages_draw_weather_detail(GContext *ctx, const RationalState *state, time_t now,
                               const struct tm *local, const RationalPalette *pal,
                               int active_idx, int total_pages) {
  const RationalWeather *w = &state->weather;
  const RationalWeatherDetail *d = &state->weather_detail;
  bool is_night = !model_is_daytime(state, now);

  const char *hdr_title = (d->city[0] != '\0') ? d->city : "WEATHER";
  draw_page_header(ctx, hdr_title, local, pal);

  // Format sunrise & sunset times (both visible in metrics band)
  time_t rise = 0, set = 0;
  char rise_buf[10], set_buf[10];
  if (model_get_sun_times(state, now, &rise, &set)) {
    struct tm *rp = localtime(&rise);
    format_time_12h_compact(rp, rise_buf, sizeof(rise_buf));
    struct tm *sp = localtime(&set);
    format_time_12h_compact(sp, set_buf, sizeof(set_buf));
  } else {
    snprintf(rise_buf, sizeof(rise_buf), "--:--");
    snprintf(set_buf, sizeof(set_buf), "--:--");
  }

  const char *cond_str = (d->cond_text[0] != '\0')
      ? d->cond_text
      : fallback_cond_phrase((WeatherCondition)w->cond_code, is_night);

  char temp_buf[10];
  if (w->temp != TEMP_UNKNOWN) snprintf(temp_buf, sizeof(temp_buf), "%d°", w->temp);
  else snprintf(temp_buf, sizeof(temp_buf), "--°");

  char hum_buf[8];
  if (d->humidity >= 0) snprintf(hum_buf, sizeof(hum_buf), "%d%%", d->humidity);
  else snprintf(hum_buf, sizeof(hum_buf), "--");

  const char *wind_str = (d->wind_text[0] != '\0') ? d->wind_text : "--";

#if defined(PBL_PLATFORM_EMERY)
  // ---- Band A: Hero Current Conditions (y = 27..68, divider at 69) ----
  icons_draw_weather(ctx, 18, 48, 22, (WeatherCondition)w->cond_code, is_night, pal->is_dark);

  GFont f_hero = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  GSize t_sz = graphics_text_layout_get_content_size(
      temp_buf, f_hero, GRect(0, 0, 64, 34), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, temp_buf, f_hero, GRect(33, 30, t_sz.w + 4, 34),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  int right_x = 33 + t_sz.w + 7;
  if (right_x < 78) right_x = 78;
  int right_w = P_SCREEN_W - right_x - 4;

  GFont f_cond = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  int cond_y = 28;
  GSize c_sz = graphics_text_layout_get_content_size(
      cond_str, f_cond, GRect(0, 0, P_SCREEN_W, 22), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  if (c_sz.w > right_w) {
    f_cond = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    cond_y = 32;
  }
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, cond_str, f_cond, GRect(right_x, cond_y, right_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Feels like + Hi/Lo triangles on second line of hero
  GFont f_sub = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  char fl_buf[12], hi_buf[8], lo_buf[8];
  if (w->feels_like != TEMP_UNKNOWN) snprintf(fl_buf, sizeof(fl_buf), "FL %d°", w->feels_like);
  else snprintf(fl_buf, sizeof(fl_buf), "FL --");
  if (w->high != TEMP_UNKNOWN) snprintf(hi_buf, sizeof(hi_buf), "%d", w->high);
  else snprintf(hi_buf, sizeof(hi_buf), "--");
  if (w->low != TEMP_UNKNOWN) snprintf(lo_buf, sizeof(lo_buf), "%d", w->low);
  else snprintf(lo_buf, sizeof(lo_buf), "--");

  int line2_y = 48;
  GSize fl_sz = graphics_text_layout_get_content_size(
      fl_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14), GRect(0, 0, 60, 16),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  graphics_context_set_text_color(ctx, pal->muted);
  graphics_draw_text(ctx, fl_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(right_x, line2_y, fl_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  int hx = right_x + fl_sz.w + 6;
  icons_draw_tri_up(ctx, hx, line2_y + 7, pal->temp_hi);
  GSize hi_sz = graphics_text_layout_get_content_size(
      hi_buf, f_sub, GRect(0, 0, 32, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, hi_buf, f_sub, GRect(hx + 7, line2_y, hi_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  int lx = hx + 7 + hi_sz.w + 5;
  icons_draw_tri_down(ctx, lx, line2_y + 7, pal->temp_lo);
  graphics_draw_text(ctx, lo_buf, f_sub, GRect(lx + 7, line2_y, P_SCREEN_W - lx - 10, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Divider A->B
  graphics_context_set_stroke_color(ctx, pal->divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(0, 69), GPoint(P_SCREEN_W - 1, 69));

  // ---- Band B: 3-Column Metrics (y = 70..104, divider at 105) ----
  int c1_x = 0,   c1_w = 56;
  int c2_x = 57,  c2_w = 78;
  int c3_x = 136, c3_w = 64;

  // Col 1: HUMID
  graphics_context_set_text_color(ctx, pal->muted);
  graphics_draw_text(ctx, "HUMID", fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(c1_x, 69, c1_w, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, pal->precip_rain);
  graphics_draw_text(ctx, hum_buf, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(c1_x, 82, c1_w, 22), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // Col 2: WIND
  graphics_context_set_text_color(ctx, pal->muted);
  graphics_draw_text(ctx, "WIND", fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(c2_x, 69, c2_w, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  GFont f_wind = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  int wind_y = 82;
  GSize w_sz = graphics_text_layout_get_content_size(
      wind_str, f_wind, GRect(0, 0, 100, 22), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  if (w_sz.w > c2_w - 4) {
    f_wind = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    wind_y = 85;
  }
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, wind_str, f_wind, GRect(c2_x + 1, wind_y, c2_w - 2, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // Col 3: SUNRISE + SUNSET
  GFont f_sun = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  GSize r_sz = graphics_text_layout_get_content_size(
      rise_buf, f_sun, GRect(0, 0, c3_w, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int rx = c3_x + (c3_w - (7 + r_sz.w)) / 2;
  icons_draw_tri_up(ctx, rx, 77, pal->sun_accent);
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, rise_buf, f_sun, GRect(rx + 7, 70, r_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  GSize s_sz = graphics_text_layout_get_content_size(
      set_buf, f_sun, GRect(0, 0, c3_w, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int sx = c3_x + (c3_w - (7 + s_sz.w)) / 2;
  icons_draw_tri_down(ctx, sx, 93, pal->sun_accent);
  graphics_draw_text(ctx, set_buf, f_sun, GRect(sx + 7, 86, s_sz.w + 2, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Band B dividers
  graphics_context_set_stroke_color(ctx, pal->divider);
  graphics_draw_line(ctx, GPoint(56, 70), GPoint(56, 104));
  graphics_draw_line(ctx, GPoint(135, 70), GPoint(135, 104));
  graphics_draw_line(ctx, GPoint(0, 105), GPoint(P_SCREEN_W - 1, 105));

  // ---- Band C: Next 4 Hours (y = 106..158, divider at 159) ----
  if (d->hour_count > 0) {
    int count = d->hour_count;
    int col_w = P_SCREEN_W / count;
    for (int i = 0; i < count; i++) {
      int cx0 = i * col_w;
      int w_col = (i == count - 1) ? (P_SCREEN_W - cx0) : col_w;
      char h_lbl[6], h_tmp[12], h_prc[8];
      format_hour_label(d->hour_hr[i], h_lbl, sizeof(h_lbl));
      if (d->hour_temp[i] != TEMP_UNKNOWN) snprintf(h_tmp, sizeof(h_tmp), "%d°", d->hour_temp[i]);
      else snprintf(h_tmp, sizeof(h_tmp), "--");

      graphics_context_set_text_color(ctx, pal->muted);
      graphics_draw_text(ctx, h_lbl, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                         GRect(cx0, 104, w_col, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

      bool h_night = is_hour_night(d->hour_hr[i], rise, set);
      icons_draw_weather(ctx, cx0 + w_col / 2, 124, 12, (WeatherCondition)d->hour_cond[i], h_night, pal->is_dark);

      graphics_context_set_text_color(ctx, pal->fg);
      graphics_draw_text(ctx, h_tmp, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                         GRect(cx0, 131, w_col, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

      if (d->hour_precip[i] > 0) {
        snprintf(h_prc, sizeof(h_prc), "%d%%", d->hour_precip[i]);
        graphics_context_set_text_color(ctx, pal->precip_rain);
        graphics_draw_text(ctx, h_prc, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                           GRect(cx0, 144, w_col, 15), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      }
    }
  } else {
    graphics_context_set_text_color(ctx, pal->muted);
    graphics_draw_text(ctx, "Hourly forecast unavailable",
                       fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(8, 124, P_SCREEN_W - 16, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  graphics_context_set_stroke_color(ctx, pal->divider);
  graphics_draw_line(ctx, GPoint(0, 159), GPoint(P_SCREEN_W - 1, 159));

  // ---- Band D: 3-Day Outlook (y = 160..214) ----
  if (d->day_count > 0) {
    GFont f_d = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    GFont f_p = fonts_get_system_font(FONT_KEY_GOTHIC_14);
    for (int i = 0; i < d->day_count && i < WX_MAX_DAYS; i++) {
      int ry = 161 + i * 18;
      const char *wd = (d->day_wday[i] < 7) ? WDAYS[d->day_wday[i]] : "---";
      graphics_context_set_text_color(ctx, pal->muted);
      graphics_draw_text(ctx, wd, f_d, GRect(6, ry - 2, 36, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

      icons_draw_weather(ctx, 56, ry + 7, 12, (WeatherCondition)d->day_cond[i], false, pal->is_dark);

      if (d->day_precip[i] > 0) {
        char dp[8];
        snprintf(dp, sizeof(dp), "%d%%", d->day_precip[i]);
        graphics_context_set_text_color(ctx, pal->precip_rain);
        graphics_draw_text(ctx, dp, f_p, GRect(72, ry - 2, 34, 16),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
      }

      char dh[12], dl[12];
      if (d->day_hi[i] != TEMP_UNKNOWN) snprintf(dh, sizeof(dh), "%d°", d->day_hi[i]);
      else snprintf(dh, sizeof(dh), "--");
      if (d->day_lo[i] != TEMP_UNKNOWN) snprintf(dl, sizeof(dl), "%d°", d->day_lo[i]);
      else snprintf(dl, sizeof(dl), "--");

      // High right-aligned at x=150, Low right-aligned at x=194
      icons_draw_tri_up(ctx, 114, ry + 5, pal->temp_hi);
      graphics_context_set_text_color(ctx, pal->fg);
      graphics_draw_text(ctx, dh, f_d, GRect(121, ry - 2, 30, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

      icons_draw_tri_down(ctx, 157, ry + 5, pal->temp_lo);
      graphics_context_set_text_color(ctx, pal->muted);
      graphics_draw_text(ctx, dl, f_d, GRect(164, ry - 2, 32, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    }
  } else {
    graphics_context_set_text_color(ctx, pal->muted);
    graphics_draw_text(ctx, "3-day outlook unavailable",
                       fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(8, 179, P_SCREEN_W - 16, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
#else
  // ---- Flint (144x168, 1-bit B&W) ----
  // Band A: Hero Current Conditions (y = 23..53, divider at 54)
  icons_draw_weather(ctx, 11, 38, 14, (WeatherCondition)w->cond_code, is_night, pal->is_dark);

  GFont f_hero = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GSize t_sz = graphics_text_layout_get_content_size(
      temp_buf, f_hero, GRect(0, 0, 50, 28), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, temp_buf, f_hero, GRect(21, 22, t_sz.w + 3, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  int rx = 21 + t_sz.w + 5;
  if (rx < 56) rx = 56;
  int rw = P_SCREEN_W - rx - 2;

  graphics_draw_text(ctx, cond_str, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(rx, 22, rw, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char sub_buf[24];
  if (w->feels_like != TEMP_UNKNOWN && w->high != TEMP_UNKNOWN && w->low != TEMP_UNKNOWN) {
    snprintf(sub_buf, sizeof(sub_buf), "FL%d %d/%d", w->feels_like, w->high, w->low);
  } else if (w->high != TEMP_UNKNOWN && w->low != TEMP_UNKNOWN) {
    snprintf(sub_buf, sizeof(sub_buf), "H%d L%d", w->high, w->low);
  } else {
    snprintf(sub_buf, sizeof(sub_buf), "FL --");
  }
  graphics_draw_text(ctx, sub_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(rx, 36, rw, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_context_set_stroke_color(ctx, pal->divider);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(0, 54), GPoint(P_SCREEN_W - 1, 54));

  // Band B: 3-Column Metrics (y = 55..82, divider at 83)
  int c1_x = 0,  c1_w = 36;
  int c2_x = 37, c2_w = 57;
  int c3_x = 95, c3_w = 49;

  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, "HUM", fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(c1_x, 53, c1_w, 15), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, hum_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(c1_x, 65, c1_w, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  graphics_draw_text(ctx, "WIND", fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(c2_x, 53, c2_w, 15), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, wind_str, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(c2_x, 65, c2_w, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  icons_draw_tri_up(ctx, c3_x + 3, 60, pal->fg);
  graphics_draw_text(ctx, rise_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(c3_x + 10, 53, c3_w - 11, 15), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  icons_draw_tri_down(ctx, c3_x + 3, 72, pal->fg);
  graphics_draw_text(ctx, set_buf, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(c3_x + 10, 65, c3_w - 11, 15), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  graphics_draw_line(ctx, GPoint(36, 55), GPoint(36, 82));
  graphics_draw_line(ctx, GPoint(94, 55), GPoint(94, 82));
  graphics_draw_line(ctx, GPoint(0, 83), GPoint(P_SCREEN_W - 1, 83));

  // Band C: Next 3 Hours (y = 84..114, divider at 115)
  if (d->hour_count > 0) {
    int count = d->hour_count > 3 ? 3 : d->hour_count;
    int col_w = P_SCREEN_W / count;
    GFont f_hl = fonts_get_system_font(FONT_KEY_GOTHIC_14);
    GFont f_ht = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    for (int i = 0; i < count; i++) {
      int cx0 = i * col_w;
      int w_col = (i == count - 1) ? (P_SCREEN_W - cx0) : col_w;
      char h_lbl[6], h_tmp[12];
      format_hour_label(d->hour_hr[i], h_lbl, sizeof(h_lbl));
      if (d->hour_temp[i] != TEMP_UNKNOWN) snprintf(h_tmp, sizeof(h_tmp), "%d°", d->hour_temp[i]);
      else snprintf(h_tmp, sizeof(h_tmp), "--");

      graphics_draw_text(ctx, h_lbl, f_hl, GRect(cx0, 82, w_col, 15),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

      GSize ht_sz = graphics_text_layout_get_content_size(
          h_tmp, f_ht, GRect(0, 0, w_col, 16), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
      int pair_w = 12 + 2 + ht_sz.w;
      int px = cx0 + (w_col - pair_w) / 2;
      bool h_night = is_hour_night(d->hour_hr[i], rise, set);
      icons_draw_weather(ctx, px + 5, 105, 10, (WeatherCondition)d->hour_cond[i], h_night, pal->is_dark);
      graphics_draw_text(ctx, h_tmp, f_ht, GRect(px + 14, 96, ht_sz.w + 2, 16),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    }
  } else {
    graphics_draw_text(ctx, "Hourly unavailable",
                       fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(4, 92, P_SCREEN_W - 8, 16),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  graphics_draw_line(ctx, GPoint(0, 115), GPoint(P_SCREEN_W - 1, 115));

  // Band D: 3-Day Outlook (y = 116..156)
  if (d->day_count > 0) {
    GFont f_d = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    GFont f_p = fonts_get_system_font(FONT_KEY_GOTHIC_14);
    for (int i = 0; i < d->day_count && i < WX_MAX_DAYS; i++) {
      int ry = 116 + i * 13;
      const char *wd = (d->day_wday[i] < 7) ? WDAYS[d->day_wday[i]] : "---";
      graphics_draw_text(ctx, wd, f_d, GRect(3, ry - 3, 34, 15),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

      icons_draw_weather(ctx, 43, ry + 6, 10, (WeatherCondition)d->day_cond[i], false, pal->is_dark);

      if (d->day_precip[i] > 0) {
        char dp[8];
        snprintf(dp, sizeof(dp), "%d%%", d->day_precip[i]);
        graphics_draw_text(ctx, dp, f_p, GRect(54, ry - 3, 28, 15),
                           GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
      }

      char range_buf[24];
      if (d->day_hi[i] != TEMP_UNKNOWN && d->day_lo[i] != TEMP_UNKNOWN) {
        snprintf(range_buf, sizeof(range_buf), "%d°/%d°", d->day_hi[i], d->day_lo[i]);
      } else {
        snprintf(range_buf, sizeof(range_buf), "--/--");
      }
      graphics_draw_text(ctx, range_buf, f_d, GRect(84, ry - 3, 57, 15),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
    }
  } else {
    graphics_draw_text(ctx, "3-day unavailable",
                       fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(4, 129, P_SCREEN_W - 8, 16),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
#endif

  draw_page_dots(ctx, active_idx, total_pages, pal);
}
