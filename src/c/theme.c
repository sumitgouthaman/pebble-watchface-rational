#include "theme.h"

RationalPalette theme_get_palette(bool is_dark) {
  RationalPalette p;
  p.is_dark = is_dark;

  if (is_dark) {
    p.bg          = GColorBlack;
    p.fg          = GColorWhite;
    p.muted       = PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite);
    p.divider     = PBL_IF_COLOR_ELSE(GColorDarkGray, GColorWhite);
    p.sun_accent  = PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite);
    p.precip_rain = PBL_IF_COLOR_ELSE(GColorPictonBlue, GColorWhite);
    p.precip_snow = PBL_IF_COLOR_ELSE(GColorCeleste, GColorWhite);
    p.temp_hi     = PBL_IF_COLOR_ELSE(GColorSunsetOrange, GColorWhite);
    p.temp_lo     = PBL_IF_COLOR_ELSE(GColorPictonBlue, GColorWhite);
  } else {
    p.bg          = GColorWhite;
    p.fg          = GColorBlack;
    p.muted       = PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack);
    p.divider     = PBL_IF_COLOR_ELSE(GColorLightGray, GColorBlack);
    p.sun_accent  = PBL_IF_COLOR_ELSE(GColorOrange, GColorBlack);
    p.precip_rain = PBL_IF_COLOR_ELSE(GColorCobaltBlue, GColorBlack);
    p.precip_snow = PBL_IF_COLOR_ELSE(GColorBlueMoon, GColorBlack);
    p.temp_hi     = PBL_IF_COLOR_ELSE(GColorRed, GColorBlack);
    p.temp_lo     = PBL_IF_COLOR_ELSE(GColorCobaltBlue, GColorBlack);
  }
  return p;
}

GColor theme_battery_color(const RationalPalette *pal, int pct, bool charging, bool disconnected) {
#if defined(PBL_COLOR)
  if (disconnected || pct < 0) {
    return pal->is_dark ? GColorDarkGray : GColorLightGray;
  }
  if (charging) {
    return pal->is_dark ? GColorBrightGreen : GColorIslamicGreen;
  }
  if (pct <= 20) {
    return pal->is_dark ? GColorSunsetOrange : GColorRed;
  }
  if (pct <= 40) {
    return pal->is_dark ? GColorChromeYellow : GColorWindsorTan;
  }
  return pal->fg;
#else
  (void)pct;
  (void)charging;
  (void)disconnected;
  return pal->fg;
#endif
}

GColor theme_uv_color(bool is_dark, int uv) {
#if defined(PBL_COLOR)
  if (uv < 0) {
    return is_dark ? GColorLightGray : GColorDarkGray;
  }
  if (uv <= 2) {
    return is_dark ? GColorMintGreen : GColorIslamicGreen;
  }
  if (uv <= 5) {
    return is_dark ? GColorYellow : GColorWindsorTan;
  }
  if (uv <= 7) {
    return is_dark ? GColorChromeYellow : GColorOrange;
  }
  if (uv <= 10) {
    return is_dark ? GColorSunsetOrange : GColorRed;
  }
  return is_dark ? GColorMagenta : GColorPurple;
#else
  (void)uv;
  return is_dark ? GColorWhite : GColorBlack;
#endif
}

const char *theme_uv_label(int uv) {
  if (uv < 0) return "--";
  if (uv <= 2) return "LOW";
  if (uv <= 5) return "MOD";
  if (uv <= 7) return "HIGH";
  if (uv <= 10) return "V.HI";
  return "EXT";
}

bool theme_time_slot_colors(bool is_dark, bool is_darker_period,
                            GColor *out_bg, GColor *out_fg, GColor *out_muted) {
#if defined(PBL_COLOR)
  if (is_dark) {
    // Darker always means PM/Night: AM/Day is raised charcoal (#555555), PM/Night is pure Black (#000000)
    if (!is_darker_period) {
      *out_bg    = GColorDarkGray;
      *out_fg    = GColorWhite;
      *out_muted = GColorWhite;
      return true;
    }
    *out_bg    = GColorBlack;
    *out_fg    = GColorWhite;
    *out_muted = GColorLightGray;
    return false;
  } else {
    // Light Mode: AM/Day is pure White (#FFFFFF), PM/Night is soft LightGray (#AAAAAA)
    if (is_darker_period) {
      *out_bg    = GColorLightGray;
      *out_fg    = GColorBlack;
      *out_muted = GColorBlack;
      return true;
    }
    *out_bg    = GColorWhite;
    *out_fg    = GColorBlack;
    *out_muted = GColorDarkGray;
    return false;
  }
#else
  (void)is_dark;
  (void)is_darker_period;
  (void)out_bg;
  (void)out_fg;
  (void)out_muted;
  return false;
#endif
}

bool theme_uv_tint_colors(bool is_dark, int uv, GColor *out_bg, GColor *out_fg) {
#if defined(PBL_COLOR)
  // Keep UV 0 (nighttime) and unknown untinted
  if (uv <= 0) {
    return false;
  }
  if (is_dark) {
    *out_fg = GColorWhite;
    if (uv <= 2)      *out_bg = GColorDarkGreen;         // #005500
    else if (uv <= 5) *out_bg = GColorArmyGreen;         // #555500
    else if (uv <= 7) *out_bg = GColorWindsorTan;        // #AA5500
    else if (uv <= 10)*out_bg = GColorDarkCandyAppleRed; // #AA0000
    else              *out_bg = GColorImperialPurple;    // #550055
  } else {
    *out_fg = GColorBlack;
    if (uv <= 2)      *out_bg = GColorMintGreen;              // #AAFFAA
    else if (uv <= 5) *out_bg = GColorPastelYellow;           // #FFFFAA
    else if (uv <= 7) *out_bg = GColorRajah;                  // #FFAA55
    else if (uv <= 10)*out_bg = GColorMelon;                  // #FFAAAA
    else              *out_bg = GColorRichBrilliantLavender;  // #FFAAFF
  }
  return true;
#else
  (void)is_dark;
  (void)uv;
  (void)out_bg;
  (void)out_fg;
  return false;
#endif
}
