#pragma once
#include <pebble.h>

#define PERSIST_KEY_SETTINGS 1
#define PERSIST_KEY_WEATHER  2

#define SETTINGS_VERSION 2
#define WEATHER_VERSION  1

#define TEMP_UNKNOWN (-999)

typedef enum {
  THEME_AUTO_REVERSE = 0, // Dark during day, Light during night (default)
  THEME_AUTO         = 1, // Light during day, Dark during night
  THEME_DARK         = 2, // Always Dark
  THEME_LIGHT        = 3  // Always Light
} ThemeMode;

typedef enum {
  SHADE_WINDOW_PM    = 0, // Strict PM: 12:00 - 23:59
  SHADE_WINDOW_NIGHT = 1  // Night hours: 18:00 - 05:59
} ShadeWindow;

typedef enum {
  COND_UNKNOWN       = 0,
  COND_SUN           = 1,
  COND_PARTLY_CLOUDY = 2,
  COND_CLOUDY        = 3,
  COND_LIGHT_RAIN    = 4,
  COND_HEAVY_RAIN    = 5,
  COND_LIGHT_SNOW    = 6,
  COND_HEAVY_SNOW    = 7,
  COND_RAIN_AND_SNOW = 8
} WeatherCondition;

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
} RationalSettings;

typedef struct {
  uint8_t version;
  uint8_t valid;
  int16_t temp;
  int16_t feels_like;
  int16_t high;
  int16_t low;
  uint8_t cond_code;
  int8_t precip_pct;
  uint8_t precip_snow;
  char precip_sub[10];
  int8_t uv_index;
  int32_t sunrise_today;
  int32_t sunset_today;
  int32_t sunrise_next;
  int8_t phone_batt;
  uint8_t phone_charging;
} RationalWeather;

typedef struct {
  RationalSettings settings;
  RationalWeather weather;
  BatteryChargeState watch_batt;
  bool bt_connected;
} RationalState;

void model_init(RationalState *state);
void model_save_settings(const RationalSettings *settings);
void model_save_weather(const RationalWeather *weather);

bool model_is_daytime(const RationalState *state, time_t now);
bool model_is_dark_theme(const RationalState *state, time_t now);
bool model_next_sun_event(const RationalState *state, time_t now, bool *out_is_sunset, time_t *out_time);
bool model_is_hour_shaded(int hour, uint8_t shade_window);
