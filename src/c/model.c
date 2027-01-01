#include "model.h"
#include <string.h>

_Static_assert(sizeof(RationalSettings) <= PERSIST_DATA_MAX_LENGTH, "RationalSettings exceeds 256B persist limit");
_Static_assert(sizeof(RationalWeather) <= PERSIST_DATA_MAX_LENGTH, "RationalWeather exceeds 256B persist limit");
_Static_assert(sizeof(RationalWeatherDetail) <= PERSIST_DATA_MAX_LENGTH, "RationalWeatherDetail exceeds 256B persist limit");
_Static_assert(sizeof(RationalCalendar) <= PERSIST_DATA_MAX_LENGTH, "RationalCalendar exceeds 256B persist limit");

// Legacy layouts for seamless migration on upgrade
typedef struct {
  uint8_t version;
  uint8_t theme_mode;
  uint8_t bt_vibe;
  char tz1_label[8];
  int16_t tz1_offset_min;
  uint8_t tz1_is_24h;
  char tz2_label[8];
  int16_t tz2_offset_min;
  uint8_t tz2_is_24h;
} RationalSettingsV1;

typedef struct {
  uint8_t version;
  uint8_t theme_mode;
  uint8_t bt_vibe;
  char tz1_label[8];
  int16_t tz1_offset_min;
  uint8_t tz1_is_24h;
  char tz2_label[8];
  int16_t tz2_offset_min;
  uint8_t tz2_is_24h;
  uint8_t shade_sub;
  uint8_t shade_main;
  uint8_t shade_window;
  uint8_t uv_tint;
} RationalSettingsV2;

typedef struct {
  uint8_t version;
  uint8_t theme_mode;
  uint8_t bt_vibe;
  char tz1_label[8];
  int16_t tz1_offset_min;
  uint8_t tz1_is_24h;
  char tz2_label[8];
  int16_t tz2_offset_min;
  uint8_t tz2_is_24h;
  uint8_t shade_sub;
  uint8_t shade_main;
  uint8_t shade_window;
  uint8_t uv_tint;
  uint8_t page_calendar;
  uint8_t page_weather;
  uint8_t page_timeout_sec;
} RationalSettingsV3;

typedef struct {
  uint8_t version;
  uint8_t theme_mode;
  uint8_t bt_vibe;
  char tz1_label[8];
  int16_t tz1_offset_min;
  uint8_t tz1_is_24h;
  char tz2_label[8];
  int16_t tz2_offset_min;
  uint8_t tz2_is_24h;
  uint8_t shade_sub;
  uint8_t shade_main;
  uint8_t shade_window;
  uint8_t uv_tint;
  uint8_t page_calendar;
  uint8_t page_weather;
  uint8_t page_timeout_sec;
  uint8_t page_flick;
} RationalSettingsV4;

static void set_default_sleep_schedule(RationalSettings *s) {
  s->sleep_enabled = 0;
  s->sleep_day_mask = 0x7F; // All 7 days enabled by default when turned on
  for (int i = 0; i < 7; i++) {
    s->sleep_start_min[i] = 22 * 60 + 30; // 10:30 PM
    s->sleep_end_min[i]   = 7 * 60;       // 7:00 AM
  }
}

static void set_default_settings(RationalSettings *s) {
  memset(s, 0, sizeof(*s));
  s->version = SETTINGS_VERSION;
  s->theme_mode = THEME_AUTO_REVERSE;
  s->bt_vibe = 0;
  snprintf(s->tz1_label, sizeof(s->tz1_label), "UTC");
  s->tz1_offset_min = 0;
  s->tz1_is_24h = 1;
  snprintf(s->tz2_label, sizeof(s->tz2_label), "IST");
  s->tz2_offset_min = 330;
  s->tz2_is_24h = 0;
  s->shade_sub = 0;
  s->shade_main = 0;
  s->shade_window = SHADE_WINDOW_PM;
  s->uv_tint = 0;
  s->page_calendar = 0;
  s->page_weather = 0;
  s->page_timeout_sec = 8;
  s->page_flick = FLICK_DOUBLE;
  set_default_sleep_schedule(s);
}

static void set_default_weather(RationalWeather *w) {
  memset(w, 0, sizeof(*w));
  w->version = WEATHER_VERSION;
  w->valid = 0;
  w->temp = TEMP_UNKNOWN;
  w->feels_like = TEMP_UNKNOWN;
  w->high = TEMP_UNKNOWN;
  w->low = TEMP_UNKNOWN;
  w->cond_code = COND_UNKNOWN;
  w->precip_pct = -1;
  w->precip_snow = 0;
  w->precip_sub[0] = '\0';
  w->uv_index = -1;
  w->sunrise_today = 0;
  w->sunset_today = 0;
  w->sunrise_next = 0;
  w->phone_batt = -1;
  w->phone_charging = 0;
}

static void set_default_weather_detail(RationalWeatherDetail *d) {
  memset(d, 0, sizeof(*d));
  d->version = WEATHER_DETAIL_VERSION;
  d->humidity = -1;
  for (int i = 0; i < WX_MAX_HOURS; i++) {
    d->hour_temp[i] = TEMP_UNKNOWN;
    d->hour_precip[i] = -1;
  }
  for (int i = 0; i < WX_MAX_DAYS; i++) {
    d->day_hi[i] = TEMP_UNKNOWN;
    d->day_lo[i] = TEMP_UNKNOWN;
    d->day_precip[i] = -1;
  }
}

static void set_default_calendar(RationalCalendar *c) {
  memset(c, 0, sizeof(*c));
  c->version = CALENDAR_VERSION;
  c->status = CAL_STATUS_OK;
  c->count = 0;
  c->synced = 0;
}

void model_init(RationalState *state) {
  // Share one static scratch buffer for persist reads so init() stays tiny on flint's 2KB stack
  static union {
    RationalSettings settings;
    RationalSettingsV4 v4;
    RationalSettingsV3 v3;
    RationalSettingsV2 v2;
    RationalSettingsV1 v1;
    RationalWeather weather;
    RationalWeatherDetail detail;
    RationalCalendar cal;
  } buf;

  set_default_settings(&state->settings);
  set_default_weather(&state->weather);
  set_default_weather_detail(&state->weather_detail);
  set_default_calendar(&state->calendar);

  if (persist_exists(PERSIST_KEY_SETTINGS)) {
    int size = persist_get_size(PERSIST_KEY_SETTINGS);
    if (size == (int)sizeof(RationalSettings)) {
      if (persist_read_data(PERSIST_KEY_SETTINGS, &buf.settings, sizeof(buf.settings)) == (int)sizeof(buf.settings) &&
          buf.settings.version == SETTINGS_VERSION) {
        buf.settings.tz1_label[sizeof(buf.settings.tz1_label) - 1] = '\0';
        buf.settings.tz2_label[sizeof(buf.settings.tz2_label) - 1] = '\0';
        if (buf.settings.page_timeout_sec < 4 || buf.settings.page_timeout_sec > 30) {
          buf.settings.page_timeout_sec = 8;
        }
        buf.settings.page_flick = (buf.settings.page_flick == FLICK_SINGLE) ? FLICK_SINGLE : FLICK_DOUBLE;
        buf.settings.sleep_enabled = buf.settings.sleep_enabled ? 1 : 0;
        buf.settings.sleep_day_mask &= 0x7F;
        for (int i = 0; i < 7; i++) {
          if (buf.settings.sleep_start_min[i] >= 1440) buf.settings.sleep_start_min[i] = 22 * 60 + 30;
          if (buf.settings.sleep_end_min[i] >= 1440)   buf.settings.sleep_end_min[i]   = 7 * 60;
        }
        state->settings = buf.settings;
      }
    } else if (size == (int)sizeof(RationalSettingsV4)) {
      if (persist_read_data(PERSIST_KEY_SETTINGS, &buf.v4, sizeof(buf.v4)) == (int)sizeof(buf.v4) && buf.v4.version == 4) {
        state->settings.theme_mode = buf.v4.theme_mode;
        state->settings.bt_vibe = buf.v4.bt_vibe;
        memcpy(state->settings.tz1_label, buf.v4.tz1_label, sizeof(state->settings.tz1_label));
        state->settings.tz1_label[sizeof(state->settings.tz1_label) - 1] = '\0';
        state->settings.tz1_offset_min = buf.v4.tz1_offset_min;
        state->settings.tz1_is_24h = buf.v4.tz1_is_24h;
        memcpy(state->settings.tz2_label, buf.v4.tz2_label, sizeof(state->settings.tz2_label));
        state->settings.tz2_label[sizeof(state->settings.tz2_label) - 1] = '\0';
        state->settings.tz2_offset_min = buf.v4.tz2_offset_min;
        state->settings.tz2_is_24h = buf.v4.tz2_is_24h;
        state->settings.shade_sub = buf.v4.shade_sub;
        state->settings.shade_main = buf.v4.shade_main;
        state->settings.shade_window = buf.v4.shade_window;
        state->settings.uv_tint = buf.v4.uv_tint;
        state->settings.page_calendar = buf.v4.page_calendar;
        state->settings.page_weather = buf.v4.page_weather;
        state->settings.page_timeout_sec = (buf.v4.page_timeout_sec >= 4 && buf.v4.page_timeout_sec <= 30)
            ? buf.v4.page_timeout_sec : 8;
        state->settings.page_flick = (buf.v4.page_flick == FLICK_SINGLE) ? FLICK_SINGLE : FLICK_DOUBLE;
        set_default_sleep_schedule(&state->settings);
        model_save_settings(&state->settings);
      }
    } else if (size == (int)sizeof(RationalSettingsV3)) {
      if (persist_read_data(PERSIST_KEY_SETTINGS, &buf.v3, sizeof(buf.v3)) == (int)sizeof(buf.v3) && buf.v3.version == 3) {
        state->settings.theme_mode = buf.v3.theme_mode;
        state->settings.bt_vibe = buf.v3.bt_vibe;
        memcpy(state->settings.tz1_label, buf.v3.tz1_label, sizeof(state->settings.tz1_label));
        state->settings.tz1_label[sizeof(state->settings.tz1_label) - 1] = '\0';
        state->settings.tz1_offset_min = buf.v3.tz1_offset_min;
        state->settings.tz1_is_24h = buf.v3.tz1_is_24h;
        memcpy(state->settings.tz2_label, buf.v3.tz2_label, sizeof(state->settings.tz2_label));
        state->settings.tz2_label[sizeof(state->settings.tz2_label) - 1] = '\0';
        state->settings.tz2_offset_min = buf.v3.tz2_offset_min;
        state->settings.tz2_is_24h = buf.v3.tz2_is_24h;
        state->settings.shade_sub = buf.v3.shade_sub;
        state->settings.shade_main = buf.v3.shade_main;
        state->settings.shade_window = buf.v3.shade_window;
        state->settings.uv_tint = buf.v3.uv_tint;
        state->settings.page_calendar = buf.v3.page_calendar;
        state->settings.page_weather = buf.v3.page_weather;
        state->settings.page_timeout_sec = (buf.v3.page_timeout_sec >= 4 && buf.v3.page_timeout_sec <= 30)
            ? buf.v3.page_timeout_sec : 8;
        state->settings.page_flick = FLICK_DOUBLE;
        model_save_settings(&state->settings);
      }
    } else if (size == (int)sizeof(RationalSettingsV2)) {
      if (persist_read_data(PERSIST_KEY_SETTINGS, &buf.v2, sizeof(buf.v2)) == (int)sizeof(buf.v2) && buf.v2.version == 2) {
        state->settings.theme_mode = buf.v2.theme_mode;
        state->settings.bt_vibe = buf.v2.bt_vibe;
        memcpy(state->settings.tz1_label, buf.v2.tz1_label, sizeof(state->settings.tz1_label));
        state->settings.tz1_label[sizeof(state->settings.tz1_label) - 1] = '\0';
        state->settings.tz1_offset_min = buf.v2.tz1_offset_min;
        state->settings.tz1_is_24h = buf.v2.tz1_is_24h;
        memcpy(state->settings.tz2_label, buf.v2.tz2_label, sizeof(state->settings.tz2_label));
        state->settings.tz2_label[sizeof(state->settings.tz2_label) - 1] = '\0';
        state->settings.tz2_offset_min = buf.v2.tz2_offset_min;
        state->settings.tz2_is_24h = buf.v2.tz2_is_24h;
        state->settings.shade_sub = buf.v2.shade_sub;
        state->settings.shade_main = buf.v2.shade_main;
        state->settings.shade_window = buf.v2.shade_window;
        state->settings.uv_tint = buf.v2.uv_tint;
        model_save_settings(&state->settings);
      }
    } else if (size == (int)sizeof(RationalSettingsV1)) {
      if (persist_read_data(PERSIST_KEY_SETTINGS, &buf.v1, sizeof(buf.v1)) == (int)sizeof(buf.v1) && buf.v1.version == 1) {
        state->settings.theme_mode = buf.v1.theme_mode;
        state->settings.bt_vibe = buf.v1.bt_vibe;
        memcpy(state->settings.tz1_label, buf.v1.tz1_label, sizeof(state->settings.tz1_label));
        state->settings.tz1_label[sizeof(state->settings.tz1_label) - 1] = '\0';
        state->settings.tz1_offset_min = buf.v1.tz1_offset_min;
        state->settings.tz1_is_24h = buf.v1.tz1_is_24h;
        memcpy(state->settings.tz2_label, buf.v1.tz2_label, sizeof(state->settings.tz2_label));
        state->settings.tz2_label[sizeof(state->settings.tz2_label) - 1] = '\0';
        state->settings.tz2_offset_min = buf.v1.tz2_offset_min;
        state->settings.tz2_is_24h = buf.v1.tz2_is_24h;
        model_save_settings(&state->settings);
      }
    }
  }

  if (persist_exists(PERSIST_KEY_WEATHER)) {
    int read = persist_read_data(PERSIST_KEY_WEATHER, &buf.weather, sizeof(buf.weather));
    if (read == (int)sizeof(buf.weather) && buf.weather.version == WEATHER_VERSION) {
      buf.weather.precip_sub[sizeof(buf.weather.precip_sub) - 1] = '\0';
      state->weather = buf.weather;
    }
  }

  if (persist_exists(PERSIST_KEY_WEATHER_DETAIL)) {
    int read = persist_read_data(PERSIST_KEY_WEATHER_DETAIL, &buf.detail, sizeof(buf.detail));
    if (read == (int)sizeof(buf.detail) && buf.detail.version == WEATHER_DETAIL_VERSION) {
      buf.detail.city[sizeof(buf.detail.city) - 1] = '\0';
      buf.detail.cond_text[sizeof(buf.detail.cond_text) - 1] = '\0';
      buf.detail.wind_text[sizeof(buf.detail.wind_text) - 1] = '\0';
      if (buf.detail.hour_count > WX_MAX_HOURS) buf.detail.hour_count = WX_MAX_HOURS;
      if (buf.detail.day_count > WX_MAX_DAYS) buf.detail.day_count = WX_MAX_DAYS;
      state->weather_detail = buf.detail;
    }
  }

  if (persist_exists(PERSIST_KEY_CALENDAR)) {
    int read = persist_read_data(PERSIST_KEY_CALENDAR, &buf.cal, sizeof(buf.cal));
    if (read == (int)sizeof(buf.cal) && buf.cal.version == CALENDAR_VERSION) {
      if (buf.cal.count > CAL_MAX_EVENTS) buf.cal.count = CAL_MAX_EVENTS;
      for (int i = 0; i < buf.cal.count; i++) {
        buf.cal.events[i].title[CAL_TITLE_LEN - 1] = '\0';
      }
      state->calendar = buf.cal;
    }
  }

  state->watch_batt = battery_state_service_peek();
  state->bt_connected = connection_service_peek_pebble_app_connection();
}

void model_save_settings(const RationalSettings *settings) {
  persist_write_data(PERSIST_KEY_SETTINGS, settings, sizeof(*settings));
}

void model_save_weather(const RationalWeather *weather) {
  persist_write_data(PERSIST_KEY_WEATHER, weather, sizeof(*weather));
}

void model_save_weather_detail(const RationalWeatherDetail *detail) {
  persist_write_data(PERSIST_KEY_WEATHER_DETAIL, detail, sizeof(*detail));
}

void model_save_calendar(const RationalCalendar *cal) {
  persist_write_data(PERSIST_KEY_CALENDAR, cal, sizeof(*cal));
}

// ---------------------------------------------------------------- reentrant parsers (no strtok!)

static bool parse_int32_field(const char **pp, int32_t *out) {
  const char *p = *pp;
  while (*p == ' ') p++;
  bool neg = false;
  if (*p == '-') {
    neg = true;
    p++;
  } else if (*p == '+') {
    p++;
  }
  if (*p < '0' || *p > '9') {
    *pp = p;
    return false;
  }
  int32_t val = 0;
  while (*p >= '0' && *p <= '9') {
    val = val * 10 + (*p - '0');
    p++;
  }
  *out = neg ? -val : val;
  *pp = p;
  return true;
}

void model_parse_calendar(const char *raw, RationalCalendar *out) {
  uint8_t prev_status = out->status;
  memset(out, 0, sizeof(*out));
  out->version = CALENDAR_VERSION;
  out->status = prev_status;
  out->synced = 1;

  if (!raw || raw[0] == '\0') {
    return;
  }

  const char *p = raw;
  while (*p && out->count < CAL_MAX_EVENTS) {
    while (*p == '\r' || *p == '\n') p++;
    if (*p == '\0') break;

    int32_t start_ts = 0, end_ts = 0, all_day = 0;
    bool ok = parse_int32_field(&p, &start_ts);
    if (ok && *p == '|') {
      p++;
      ok = parse_int32_field(&p, &end_ts);
    } else {
      ok = false;
    }
    if (ok && *p == '|') {
      p++;
      ok = parse_int32_field(&p, &all_day);
    } else {
      ok = false;
    }
    if (ok && *p == '|') {
      p++;
      CalEvent *ev = &out->events[out->count];
      ev->start_ts = start_ts;
      ev->end_ts = end_ts;
      ev->all_day = all_day ? 1 : 0;
      size_t ti = 0;
      while (*p && *p != '\n' && *p != '\r') {
        if (ti < CAL_TITLE_LEN - 1) {
          ev->title[ti++] = *p;
        }
        p++;
      }
      ev->title[ti] = '\0';
      if (start_ts > 0 && ti > 0) {
        out->count++;
      }
    }

    // Advance to next line
    while (*p && *p != '\n') p++;
    if (*p == '\n') p++;
  }
}

void model_parse_wx_hours(const char *raw, RationalWeatherDetail *out) {
  out->hour_count = 0;
  for (int i = 0; i < WX_MAX_HOURS; i++) {
    out->hour_hr[i] = 0;
    out->hour_temp[i] = TEMP_UNKNOWN;
    out->hour_cond[i] = COND_UNKNOWN;
    out->hour_precip[i] = -1;
  }
  if (!raw || raw[0] == '\0') return;

  const char *p = raw;
  while (*p && out->hour_count < WX_MAX_HOURS) {
    while (*p == ';' || *p == ' ') p++;
    if (*p == '\0') break;

    int32_t hr = 0, temp = TEMP_UNKNOWN, cond = 0, prec = -1;
    bool ok = parse_int32_field(&p, &hr);
    if (ok && *p == ',') { p++; ok = parse_int32_field(&p, &temp); } else ok = false;
    if (ok && *p == ',') { p++; ok = parse_int32_field(&p, &cond); } else ok = false;
    if (ok && *p == ',') { p++; parse_int32_field(&p, &prec); }

    if (ok && hr >= 0 && hr <= 23) {
      uint8_t idx = out->hour_count++;
      out->hour_hr[idx] = (uint8_t)hr;
      out->hour_temp[idx] = (int16_t)temp;
      out->hour_cond[idx] = (cond >= 0 && cond <= COND_RAIN_AND_SNOW) ? (uint8_t)cond : COND_UNKNOWN;
      if (prec > 100) prec = 100;
      if (prec < -1) prec = -1;
      out->hour_precip[idx] = (int8_t)prec;
    }

    while (*p && *p != ';') p++;
    if (*p == ';') p++;
  }
}

void model_parse_wx_days(const char *raw, RationalWeatherDetail *out) {
  out->day_count = 0;
  for (int i = 0; i < WX_MAX_DAYS; i++) {
    out->day_wday[i] = 0;
    out->day_hi[i] = TEMP_UNKNOWN;
    out->day_lo[i] = TEMP_UNKNOWN;
    out->day_cond[i] = COND_UNKNOWN;
    out->day_precip[i] = -1;
  }
  if (!raw || raw[0] == '\0') return;

  const char *p = raw;
  while (*p && out->day_count < WX_MAX_DAYS) {
    while (*p == ';' || *p == ' ') p++;
    if (*p == '\0') break;

    int32_t wday = 0, hi = TEMP_UNKNOWN, lo = TEMP_UNKNOWN, cond = 0, prec = -1;
    bool ok = parse_int32_field(&p, &wday);
    if (ok && *p == ',') { p++; ok = parse_int32_field(&p, &hi); } else ok = false;
    if (ok && *p == ',') { p++; ok = parse_int32_field(&p, &lo); } else ok = false;
    if (ok && *p == ',') { p++; ok = parse_int32_field(&p, &cond); } else ok = false;
    if (ok && *p == ',') { p++; parse_int32_field(&p, &prec); }

    if (ok && wday >= 0 && wday <= 6) {
      uint8_t idx = out->day_count++;
      out->day_wday[idx] = (uint8_t)wday;
      out->day_hi[idx] = (int16_t)hi;
      out->day_lo[idx] = (int16_t)lo;
      out->day_cond[idx] = (cond >= 0 && cond <= COND_RAIN_AND_SNOW) ? (uint8_t)cond : COND_UNKNOWN;
      if (prec > 100) prec = 100;
      if (prec < -1) prec = -1;
      out->day_precip[idx] = (int8_t)prec;
    }

    while (*p && *p != ';') p++;
    if (*p == ';') p++;
  }
}

bool model_parse_sleep_sched(const char *raw, RationalSettings *settings) {
  if (!raw || raw[0] == '\0' || !settings) return false;

  const char *p = raw;
  int32_t mask = 0;
  if (!parse_int32_field(&p, &mask) || *p != '|') return false;
  p++;

  uint16_t starts[7];
  uint16_t ends[7];
  for (int i = 0; i < 7; i++) {
    int32_t st = 0, en = 0;
    if (!parse_int32_field(&p, &st) || *p != ',') return false;
    p++;
    if (!parse_int32_field(&p, &en)) return false;
    if (st < 0 || st >= 1440 || en < 0 || en >= 1440) return false;
    starts[i] = (uint16_t)st;
    ends[i] = (uint16_t)en;
    if (i < 6) {
      if (*p != ';') return false;
      p++;
    }
  }

  settings->sleep_day_mask = (uint8_t)(mask & 0x7F);
  for (int i = 0; i < 7; i++) {
    settings->sleep_start_min[i] = starts[i];
    settings->sleep_end_min[i] = ends[i];
  }
  return true;
}

static void resolve_sun_window(const RationalWeather *w, time_t now, time_t *out_rise, time_t *out_set, time_t *out_next_rise) {
  time_t rise = (time_t)w->sunrise_today;
  time_t set = (time_t)w->sunset_today;
  time_t next_rise = (time_t)w->sunrise_next;

  if (rise <= 0 || set <= 0) {
    *out_rise = 0;
    *out_set = 0;
    *out_next_rise = 0;
    return;
  }

  if (next_rise <= set) {
    next_rise = rise + 86400;
  }

  // If cached sun timestamps are from earlier days (offline > 24h), shift forward by whole days.
  while (now >= next_rise) {
    rise += 86400;
    set += 86400;
    next_rise += 86400;
  }
  while (now < rise - 86400) {
    rise -= 86400;
    set -= 86400;
    next_rise -= 86400;
  }

  *out_rise = rise;
  *out_set = set;
  *out_next_rise = next_rise;
}

bool model_is_daytime(const RationalState *state, time_t now) {
  time_t rise = 0, set = 0, next_rise = 0;
  resolve_sun_window(&state->weather, now, &rise, &set, &next_rise);

  if (rise > 0 && set > 0) {
    return (now >= rise && now < set);
  }

  // Fallback before first solar sync: 06:00 - 18:00 local time
  struct tm *local = localtime(&now);
  if (!local) return true;
  return (local->tm_hour >= 6 && local->tm_hour < 18);
}

bool model_is_dark_theme(const RationalState *state, time_t now) {
  switch (state->settings.theme_mode) {
    case THEME_DARK:
      return true;
    case THEME_LIGHT:
      return false;
    case THEME_AUTO:
      return !model_is_daytime(state, now);
    case THEME_AUTO_REVERSE:
    default:
      return model_is_daytime(state, now);
  }
}

bool model_next_sun_event(const RationalState *state, time_t now, bool *out_is_sunset, time_t *out_time) {
  time_t rise = 0, set = 0, next_rise = 0;
  resolve_sun_window(&state->weather, now, &rise, &set, &next_rise);

  if (rise <= 0 || set <= 0) {
    return false;
  }

  if (now < rise) {
    *out_is_sunset = false;
    *out_time = rise;
  } else if (now < set) {
    *out_is_sunset = true;
    *out_time = set;
  } else {
    *out_is_sunset = false;
    *out_time = next_rise;
  }
  return true;
}

bool model_next_sunrise(const RationalState *state, time_t now, time_t *out_time) {
  time_t rise = 0, set = 0, next_rise = 0;
  resolve_sun_window(&state->weather, now, &rise, &set, &next_rise);

  if (rise <= 0 || next_rise <= 0) {
    return false;
  }

  *out_time = (now < rise) ? rise : next_rise;
  return true;
}

bool model_get_sun_times(const RationalState *state, time_t now, time_t *out_rise, time_t *out_set) {
  time_t rise = 0, set = 0, next_rise = 0;
  resolve_sun_window(&state->weather, now, &rise, &set, &next_rise);
  if (rise <= 0 || set <= 0) {
    return false;
  }
  if (out_rise) *out_rise = rise;
  if (out_set) *out_set = set;
  return true;
}

bool model_is_hour_shaded(int hour, uint8_t shade_window) {
  if (hour < 0 || hour > 23) return false;
  if (shade_window == SHADE_WINDOW_NIGHT) {
    return (hour >= 18 || hour < 6);
  }
  return (hour >= 12);
}

bool model_is_sleep_mode(const RationalState *state, const struct tm *local) {
  const RationalSettings *s = &state->settings;
  if (!s->sleep_enabled || !local) return false;

  int wday = local->tm_wday;
  if (wday < 0 || wday > 6) return false;
  int cur = local->tm_hour * 60 + local->tm_min;

  // 1. Window starting today (either same-day st < en, or overnight st > en)
  if (s->sleep_day_mask & (1u << wday)) {
    uint16_t st = s->sleep_start_min[wday];
    uint16_t en = s->sleep_end_min[wday];
    if (st < en) {
      if (cur >= (int)st && cur < (int)en) return true;
    } else if (st > en) {
      if (cur >= (int)st) return true;
    }
  }

  // 2. Overnight window that started yesterday and crosses midnight into today
  int prev_wday = (wday + 6) % 7;
  if (s->sleep_day_mask & (1u << prev_wday)) {
    uint16_t st = s->sleep_start_min[prev_wday];
    uint16_t en = s->sleep_end_min[prev_wday];
    if (st > en && cur < (int)en) return true;
  }

  return false;
}
