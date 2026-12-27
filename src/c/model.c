#include "model.h"
#include <string.h>

// Legacy v1 layout for seamless migration on upgrade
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

void model_init(RationalState *state) {
  set_default_settings(&state->settings);
  set_default_weather(&state->weather);

  if (persist_exists(PERSIST_KEY_SETTINGS)) {
    int size = persist_get_size(PERSIST_KEY_SETTINGS);
    if (size == (int)sizeof(RationalSettings)) {
      RationalSettings loaded;
      if (persist_read_data(PERSIST_KEY_SETTINGS, &loaded, sizeof(loaded)) == (int)sizeof(loaded) &&
          loaded.version == SETTINGS_VERSION) {
        loaded.tz1_label[sizeof(loaded.tz1_label) - 1] = '\0';
        loaded.tz2_label[sizeof(loaded.tz2_label) - 1] = '\0';
        state->settings = loaded;
      }
    } else if (size == (int)sizeof(RationalSettingsV1)) {
      RationalSettingsV1 v1;
      if (persist_read_data(PERSIST_KEY_SETTINGS, &v1, sizeof(v1)) == (int)sizeof(v1) && v1.version == 1) {
        state->settings.theme_mode = v1.theme_mode;
        state->settings.bt_vibe = v1.bt_vibe;
        memcpy(state->settings.tz1_label, v1.tz1_label, sizeof(state->settings.tz1_label));
        state->settings.tz1_label[sizeof(state->settings.tz1_label) - 1] = '\0';
        state->settings.tz1_offset_min = v1.tz1_offset_min;
        state->settings.tz1_is_24h = v1.tz1_is_24h;
        memcpy(state->settings.tz2_label, v1.tz2_label, sizeof(state->settings.tz2_label));
        state->settings.tz2_label[sizeof(state->settings.tz2_label) - 1] = '\0';
        state->settings.tz2_offset_min = v1.tz2_offset_min;
        state->settings.tz2_is_24h = v1.tz2_is_24h;
        model_save_settings(&state->settings);
      }
    }
  }

  if (persist_exists(PERSIST_KEY_WEATHER)) {
    RationalWeather loaded;
    int read = persist_read_data(PERSIST_KEY_WEATHER, &loaded, sizeof(loaded));
    if (read == (int)sizeof(loaded) && loaded.version == WEATHER_VERSION) {
      loaded.precip_sub[sizeof(loaded.precip_sub) - 1] = '\0';
      state->weather = loaded;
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

bool model_is_hour_shaded(int hour, uint8_t shade_window) {
  if (hour < 0 || hour > 23) return false;
  if (shade_window == SHADE_WINDOW_NIGHT) {
    return (hour >= 18 || hour < 6);
  }
  return (hour >= 12);
}
