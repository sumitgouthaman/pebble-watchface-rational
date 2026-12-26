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
