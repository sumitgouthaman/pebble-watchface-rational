#pragma once
#include <pebble.h>

#define PERSIST_KEY_SETTINGS       1
#define PERSIST_KEY_WEATHER        2
#define PERSIST_KEY_WEATHER_DETAIL 3
#define PERSIST_KEY_CALENDAR       4

#define SETTINGS_VERSION       5
#define WEATHER_VERSION        1
#define WEATHER_DETAIL_VERSION 1
#define CALENDAR_VERSION       1

#define TEMP_UNKNOWN   (-999)
#define WX_MAX_HOURS   4
#define WX_MAX_DAYS    3
#define CAL_MAX_EVENTS 5
#define CAL_TITLE_LEN  26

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
  FLICK_DOUBLE = 0, // Two flicks within window to open from Main (default)
  FLICK_SINGLE = 1  // Single flick advances immediately
} FlickMode;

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

typedef enum {
  CAL_STATUS_OK                = 0,
  CAL_STATUS_PERMISSION_DENIED = 1,
  CAL_STATUS_UNAVAILABLE       = 2
} CalStatus;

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
  uint8_t sleep_enabled;
  uint8_t sleep_day_mask;      // bit 0 = Sun .. bit 6 = Sat
  uint16_t sleep_start_min[7]; // minutes since midnight (0..1439)
  uint16_t sleep_end_min[7];   // minutes since midnight (0..1439)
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
  uint8_t version;
  char city[20];
  char cond_text[20];
  int8_t humidity; // -1 unknown, 0..100
  char wind_text[14];
  uint8_t hour_count;
  uint8_t hour_hr[WX_MAX_HOURS];
  int16_t hour_temp[WX_MAX_HOURS];
  uint8_t hour_cond[WX_MAX_HOURS];
  int8_t hour_precip[WX_MAX_HOURS];
  uint8_t day_count;
  uint8_t day_wday[WX_MAX_DAYS];
  int16_t day_hi[WX_MAX_DAYS];
  int16_t day_lo[WX_MAX_DAYS];
  uint8_t day_cond[WX_MAX_DAYS];
  int8_t day_precip[WX_MAX_DAYS];
} RationalWeatherDetail;

typedef struct {
  int32_t start_ts;
  int32_t end_ts;
  uint8_t all_day;
  char title[CAL_TITLE_LEN];
} CalEvent;

typedef struct {
  uint8_t version;
  uint8_t status;
  uint8_t count;
  uint8_t synced;
  CalEvent events[CAL_MAX_EVENTS];
} RationalCalendar;

typedef struct {
  RationalSettings settings;
  RationalWeather weather;
  RationalWeatherDetail weather_detail;
  RationalCalendar calendar;
  BatteryChargeState watch_batt;
  bool bt_connected;
} RationalState;

void model_init(RationalState *state);
void model_save_settings(const RationalSettings *settings);
void model_save_weather(const RationalWeather *weather);
void model_save_weather_detail(const RationalWeatherDetail *detail);
void model_save_calendar(const RationalCalendar *cal);

void model_parse_calendar(const char *raw, RationalCalendar *out);
void model_parse_wx_hours(const char *raw, RationalWeatherDetail *out);
void model_parse_wx_days(const char *raw, RationalWeatherDetail *out);
bool model_parse_sleep_sched(const char *raw, RationalSettings *settings);

bool model_is_daytime(const RationalState *state, time_t now);
bool model_is_dark_theme(const RationalState *state, time_t now);
bool model_next_sun_event(const RationalState *state, time_t now, bool *out_is_sunset, time_t *out_time);
bool model_next_sunrise(const RationalState *state, time_t now, time_t *out_time);
bool model_get_sun_times(const RationalState *state, time_t now, time_t *out_rise, time_t *out_set);
bool model_is_hour_shaded(int hour, uint8_t shade_window);
bool model_is_sleep_mode(const RationalState *state, const struct tm *local);
