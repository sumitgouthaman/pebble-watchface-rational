// Rational watchface — PebbleKit JS companion using Pebble SDK 4.44+ Plugin API
//
// Subscribes to built-in / active plugins:
//   - phone/phone_state            -> phone battery level (+ charging state when available)
//   - weather/location             -> current + optional detailed weather (hourly/daily/wind/humidity)
//   - calendar/event               -> optional upcoming events (only subscribed when Calendar page is enabled)
//   - preferences/units            -> user's °F / °C and wind speed preferences
//   - preferences/weather_location -> saved weather locations for settings dropdown

var SETTINGS_KEY = 'rational_settings_v1';
var TEMP_UNKNOWN = -999;

var DEFAULT_SLEEP_START = '22:30';
var DEFAULT_SLEEP_END = '07:00';

function makeDefaultSleepDays(startStr, endStr) {
  var arr = [];
  for (var i = 0; i < 7; i++) {
    arr.push({ enabled: 1, start: startStr, end: endStr });
  }
  return arr;
}

var DEFAULT_SETTINGS = {
  themeMode: 0, // 0 = Auto Reverse (Dark day / Light night), 1 = Auto, 2 = Always Dark, 3 = Always Light
  shadeSub: 0,
  shadeMain: 0,
  shadeWindow: 0, // 0 = Strict PM (12p-11:59p), 1 = Night (6p-5:59a)
  uvTint: 0,
  pageCal: 0,
  pageWeather: 0,
  pageFlick: 0, // 0 = Double Flick (default), 1 = Single Flick
  pageTimeout: 8,
  sleepEnabled: 0,
  sleepByDay: 0,
  sleepStart: DEFAULT_SLEEP_START,
  sleepEnd: DEFAULT_SLEEP_END,
  sleepDays: makeDefaultSleepDays(DEFAULT_SLEEP_START, DEFAULT_SLEEP_END),
  btVibe: 0,
  locationId: '',
  tz1: { label: 'UTC', zone: 'UTC', offsetMin: 0, is24h: 1 },
  tz2: { label: 'IST', zone: 'Asia/Kolkata', offsetMin: 330, is24h: 0 }
};

var ZONE_FALLBACK_OFFSETS = {
  'UTC': 0,
  'Asia/Kolkata': 330,
  'America/Los_Angeles': -480,
  'America/Denver': -420,
  'America/Chicago': -360,
  'America/New_York': -300,
  'Europe/London': 0,
  'Europe/Berlin': 60,
  'Asia/Dubai': 240,
  'Asia/Singapore': 480,
  'Asia/Tokyo': 540,
  'Australia/Sydney': 600,
  'Pacific/Auckland': 720
};

var COND = {
  UNKNOWN: 0,
  SUN: 1,
  PARTLY_CLOUDY: 2,
  CLOUDY: 3,
  LIGHT_RAIN: 4,
  HEAVY_RAIN: 5,
  LIGHT_SNOW: 6,
  HEAVY_SNOW: 7,
  RAIN_AND_SNOW: 8
};

var COMPASS = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];

var settings = loadSettings();
var userTempUnit = ''; // '°F' or '°C' from preferences/units
var userWindUnit = ''; // 'mph', 'km/h', 'm/s', 'knots'
var savedLocations = [];
var lastWeatherEnvelope = null;
var lastPhoneEnvelope = null;
var lastCalEnvelope = null;

var snapshot = {
  Temp: TEMP_UNKNOWN,
  FeelsLike: TEMP_UNKNOWN,
  TempHigh: TEMP_UNKNOWN,
  TempLow: TEMP_UNKNOWN,
  CondCode: COND.UNKNOWN,
  PrecipPct: -1,
  PrecipSnow: 0,
  PrecipSub: '',
  UvIndex: -1,
  SunriseToday: 0,
  SunsetToday: 0,
  SunriseNext: 0,
  PhoneBatt: -1,
  PhoneCharging: 0,
  // Detailed weather (Page 2)
  WxCity: '',
  WxCond: '',
  WxHumid: -1,
  WxWind: '',
  WxHours: '',
  WxDays: '',
  // Calendar (Page 1)
  CalStatus: 0, // 0=OK, 1=PERMISSION_DENIED, 2=UNAVAILABLE
  CalData: ''
};

var pushTimer = null;
var retryTimer = null;
var forceFullPush = false;
var lastAckedPayload = null;
var baseSubscriptions = [];
var weatherSub = null;
var calSub = null;
var subscribedWeatherDetail = false;

function log(msg) {
  console.log('[Rational] ' + msg);
}

// ---------------------------------------------------------------- settings

function pad2(n) {
  return (n < 10 ? '0' : '') + n;
}

function sanitizeTimeStr(val, fallback) {
  if (typeof val !== 'string') return fallback;
  var m = val.trim().match(/^(\d{1,2}):(\d{2})$/);
  if (!m) return fallback;
  var hr = parseInt(m[1], 10);
  var mn = parseInt(m[2], 10);
  if (isNaN(hr) || isNaN(mn) || hr < 0 || hr > 23 || mn < 0 || mn > 59) return fallback;
  return pad2(hr) + ':' + pad2(mn);
}

function timeStrToMin(val, fallbackMin) {
  if (typeof val !== 'string') return fallbackMin;
  var m = val.trim().match(/^(\d{1,2}):(\d{2})$/);
  if (!m) return fallbackMin;
  var hr = parseInt(m[1], 10);
  var mn = parseInt(m[2], 10);
  if (isNaN(hr) || isNaN(mn) || hr < 0 || hr > 23 || mn < 0 || mn > 59) return fallbackMin;
  return hr * 60 + mn;
}

function sanitizeSleepDays(days, fallbackStart, fallbackEnd) {
  var out = [];
  for (var i = 0; i < 7; i++) {
    var d = (days && days[i] && typeof days[i] === 'object') ? days[i] : null;
    out.push({
      enabled: d ? (d.enabled ? 1 : 0) : 1,
      start: d ? sanitizeTimeStr(d.start, fallbackStart) : fallbackStart,
      end: d ? sanitizeTimeStr(d.end, fallbackEnd) : fallbackEnd
    });
  }
  return out;
}

function serializeSleepSched(s) {
  var defStartMin = timeStrToMin(s.sleepStart, 22 * 60 + 30);
  var defEndMin = timeStrToMin(s.sleepEnd, 7 * 60);
  var mask = 0;
  var parts = [];
  for (var i = 0; i < 7; i++) {
    if (s.sleepByDay && s.sleepDays && s.sleepDays[i]) {
      var d = s.sleepDays[i];
      if (d.enabled) mask |= (1 << i);
      parts.push(timeStrToMin(d.start, defStartMin) + ',' + timeStrToMin(d.end, defEndMin));
    } else {
      mask |= (1 << i);
      parts.push(defStartMin + ',' + defEndMin);
    }
  }
  return mask + '|' + parts.join(';');
}

function cloneDefaults() {
  return {
    themeMode: DEFAULT_SETTINGS.themeMode,
    shadeSub: DEFAULT_SETTINGS.shadeSub,
    shadeMain: DEFAULT_SETTINGS.shadeMain,
    shadeWindow: DEFAULT_SETTINGS.shadeWindow,
    uvTint: DEFAULT_SETTINGS.uvTint,
    pageCal: DEFAULT_SETTINGS.pageCal,
    pageWeather: DEFAULT_SETTINGS.pageWeather,
    pageFlick: DEFAULT_SETTINGS.pageFlick,
    pageTimeout: DEFAULT_SETTINGS.pageTimeout,
    sleepEnabled: DEFAULT_SETTINGS.sleepEnabled,
    sleepByDay: DEFAULT_SETTINGS.sleepByDay,
    sleepStart: DEFAULT_SETTINGS.sleepStart,
    sleepEnd: DEFAULT_SETTINGS.sleepEnd,
    sleepDays: makeDefaultSleepDays(DEFAULT_SLEEP_START, DEFAULT_SLEEP_END),
    btVibe: DEFAULT_SETTINGS.btVibe,
    locationId: DEFAULT_SETTINGS.locationId,
    tz1: {
      label: DEFAULT_SETTINGS.tz1.label,
      zone: DEFAULT_SETTINGS.tz1.zone,
      offsetMin: DEFAULT_SETTINGS.tz1.offsetMin,
      is24h: DEFAULT_SETTINGS.tz1.is24h
    },
    tz2: {
      label: DEFAULT_SETTINGS.tz2.label,
      zone: DEFAULT_SETTINGS.tz2.zone,
      offsetMin: DEFAULT_SETTINGS.tz2.offsetMin,
      is24h: DEFAULT_SETTINGS.tz2.is24h
    }
  };
}

function sanitizeTz(tz, fallback) {
  if (!tz || typeof tz !== 'object') {
    return {
      label: fallback.label,
      zone: fallback.zone,
      offsetMin: fallback.offsetMin,
      is24h: fallback.is24h
    };
  }
  var label = typeof tz.label === 'string' ? tz.label.trim().toUpperCase().slice(0, 5) : '';
  var zone = typeof tz.zone === 'string' && tz.zone ? tz.zone : fallback.zone;
  var off = typeof tz.offsetMin === 'number' && !isNaN(tz.offsetMin) ? Math.round(tz.offsetMin) : fallback.offsetMin;
  off = Math.max(-720, Math.min(840, off));
  return {
    label: label || fallback.label,
    zone: zone,
    offsetMin: off,
    is24h: tz.is24h ? 1 : 0
  };
}

function sanitizeTimeout(val) {
  var t = parseInt(val, 10);
  if (isNaN(t) || t < 4 || t > 30) return DEFAULT_SETTINGS.pageTimeout;
  return t;
}

function loadSettings() {
  var def = cloneDefaults();
  try {
    var raw = localStorage.getItem(SETTINGS_KEY);
    if (!raw) return def;
    var parsed = JSON.parse(raw);
    if (!parsed || typeof parsed !== 'object') return def;
    var mode = parseInt(parsed.themeMode, 10);
    if (isNaN(mode) || mode < 0 || mode > 3) mode = def.themeMode;
    var tz1 = sanitizeTz(parsed.tz1, def.tz1);
    var tz2 = sanitizeTz(parsed.tz2, def.tz2);
    // Self-heal settings affected by earlier config.html race where tz2 saved label "IST" + zone "UTC"
    if (tz2.label === 'IST' && tz2.zone === 'UTC') {
      tz2.zone = 'Asia/Kolkata';
      tz2.offsetMin = 330;
      try {
        parsed.tz2 = tz2;
        localStorage.setItem(SETTINGS_KEY, JSON.stringify(parsed));
      } catch (e2) {}
    }
    var sleepStart = sanitizeTimeStr(parsed.sleepStart, def.sleepStart);
    var sleepEnd = sanitizeTimeStr(parsed.sleepEnd, def.sleepEnd);
    return {
      themeMode: mode,
      shadeSub: parsed.shadeSub ? 1 : 0,
      shadeMain: parsed.shadeMain ? 1 : 0,
      shadeWindow: parseInt(parsed.shadeWindow, 10) === 1 ? 1 : 0,
      uvTint: parsed.uvTint ? 1 : 0,
      pageCal: parsed.pageCal ? 1 : 0,
      pageWeather: parsed.pageWeather ? 1 : 0,
      pageFlick: parseInt(parsed.pageFlick, 10) === 1 ? 1 : 0,
      pageTimeout: sanitizeTimeout(parsed.pageTimeout),
      sleepEnabled: parsed.sleepEnabled ? 1 : 0,
      sleepByDay: parsed.sleepByDay ? 1 : 0,
      sleepStart: sleepStart,
      sleepEnd: sleepEnd,
      sleepDays: sanitizeSleepDays(parsed.sleepDays, sleepStart, sleepEnd),
      btVibe: parsed.btVibe ? 1 : 0,
      locationId: typeof parsed.locationId === 'string' ? parsed.locationId : '',
      tz1: tz1,
      tz2: tz2
    };
  } catch (e) {
    return def;
  }
}

function saveSettings(next) {
  var def = cloneDefaults();
  var mode = parseInt(next && next.themeMode, 10);
  if (isNaN(mode) || mode < 0 || mode > 3) mode = def.themeMode;
  var sleepStart = sanitizeTimeStr(next && next.sleepStart, def.sleepStart);
  var sleepEnd = sanitizeTimeStr(next && next.sleepEnd, def.sleepEnd);
  settings = {
    themeMode: mode,
    shadeSub: next && next.shadeSub ? 1 : 0,
    shadeMain: next && next.shadeMain ? 1 : 0,
    shadeWindow: parseInt(next && next.shadeWindow, 10) === 1 ? 1 : 0,
    uvTint: next && next.uvTint ? 1 : 0,
    pageCal: next && next.pageCal ? 1 : 0,
    pageWeather: next && next.pageWeather ? 1 : 0,
    pageFlick: parseInt(next && next.pageFlick, 10) === 1 ? 1 : 0,
    pageTimeout: sanitizeTimeout(next && next.pageTimeout),
    sleepEnabled: next && next.sleepEnabled ? 1 : 0,
    sleepByDay: next && next.sleepByDay ? 1 : 0,
    sleepStart: sleepStart,
    sleepEnd: sleepEnd,
    sleepDays: sanitizeSleepDays(next && next.sleepDays, sleepStart, sleepEnd),
    btVibe: next && next.btVibe ? 1 : 0,
    locationId: next && typeof next.locationId === 'string' ? next.locationId : '',
    tz1: sanitizeTz(next && next.tz1, def.tz1),
    tz2: sanitizeTz(next && next.tz2, def.tz2)
  };
  try {
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(settings));
  } catch (e) {
    log('localStorage write failed: ' + e);
  }
}

// ---------------------------------------------------------------- timezone offset resolution

function resolveZoneOffsetMin(tz) {
  if (!tz) return 0;
  if (tz.zone === 'CUSTOM') return tz.offsetMin;
  if (tz.zone === 'UTC') return 0;
  if (tz.zone === 'Asia/Kolkata') return 330;

  try {
    if (typeof Intl !== 'undefined' && Intl.DateTimeFormat) {
      var now = new Date();
      var dtf = new Intl.DateTimeFormat('en-US', {
        timeZone: tz.zone,
        year: 'numeric',
        month: '2-digit',
        day: '2-digit',
        hour: '2-digit',
        minute: '2-digit',
        second: '2-digit',
        hour12: false
      });
      var parts = dtf.formatToParts(now);
      var map = {};
      for (var i = 0; i < parts.length; i++) {
        map[parts[i].type] = parts[i].value;
      }
      var hr = parseInt(map.hour, 10);
      if (hr === 24) hr = 0;
      var asUtc = Date.UTC(
        parseInt(map.year, 10),
        parseInt(map.month, 10) - 1,
        parseInt(map.day, 10),
        hr,
        parseInt(map.minute, 10),
        parseInt(map.second, 10)
      );
      var diffMin = Math.round((asUtc - now.getTime()) / 60000);
      if (!isNaN(diffMin) && diffMin >= -720 && diffMin <= 840) {
        return diffMin;
      }
    }
  } catch (e) {
    log('Intl offset fallback for ' + tz.zone + ': ' + e);
  }

  if (ZONE_FALLBACK_OFFSETS[tz.zone] !== undefined) {
    return ZONE_FALLBACK_OFFSETS[tz.zone];
  }
  return tz.offsetMin || 0;
}

// ---------------------------------------------------------------- property parsers

function readText(prop) {
  if (!prop) return '';
  if (prop.shortText && typeof prop.shortText.text === 'string') return prop.shortText.text;
  if (prop.longText && typeof prop.longText.text === 'string') return prop.longText.text;
  return '';
}

function readLongText(prop) {
  if (!prop) return '';
  if (prop.longText && typeof prop.longText.text === 'string') return prop.longText.text;
  if (prop.shortText && typeof prop.shortText.text === 'string') return prop.shortText.text;
  return '';
}

function readNumber(prop) {
  if (!prop) return null;
  if (prop.numericValue && typeof prop.numericValue.value === 'number' && !isNaN(prop.numericValue.value)) {
    return prop.numericValue.value;
  }
  var txt = readText(prop);
  if (txt) {
    var m = txt.match(/-?\d+(\.\d+)?/);
    if (m) return parseFloat(m[0]);
  }
  return null;
}

function convertTemp(val, unit) {
  if (typeof val !== 'number' || isNaN(val)) return TEMP_UNKNOWN;
  var u = unit || '';
  if (userTempUnit === '°F' && u.indexOf('C') !== -1) {
    return Math.round(val * 9 / 5 + 32);
  }
  if (userTempUnit === '°C' && u.indexOf('F') !== -1) {
    return Math.round((val - 32) * 5 / 9);
  }
  return Math.round(val);
}

function readTemp(prop) {
  if (!prop) return TEMP_UNKNOWN;
  if (prop.numericValue && typeof prop.numericValue.value === 'number' && !isNaN(prop.numericValue.value)) {
    return convertTemp(prop.numericValue.value, prop.numericValue.unit || '');
  }
  var txt = readText(prop);
  if (txt) {
    var m = txt.match(/-?\d+/);
    if (m) return parseInt(m[0], 10);
  }
  return TEMP_UNKNOWN;
}

function readTimestamp(prop) {
  if (!prop) return 0;
  if (prop.timestamp && typeof prop.timestamp.value === 'number' && !isNaN(prop.timestamp.value)) {
    return Math.round(prop.timestamp.value);
  }
  return 0;
}

function mapConditionCode(codeStr, fallbackText) {
  var c = (codeStr || '').toLowerCase();
  if (c === 'sun' || c === 'clear') return COND.SUN;
  if (c === 'partly_cloudy') return COND.PARTLY_CLOUDY;
  if (c === 'cloudy' || c === 'fog') return COND.CLOUDY;
  if (c === 'light_rain') return COND.LIGHT_RAIN;
  if (c === 'heavy_rain') return COND.HEAVY_RAIN;
  if (c === 'light_snow') return COND.LIGHT_SNOW;
  if (c === 'heavy_snow') return COND.HEAVY_SNOW;
  if (c === 'rain_and_snow') return COND.RAIN_AND_SNOW;

  var f = (fallbackText || '').toLowerCase();
  if (f.indexOf('sleet') !== -1 || (f.indexOf('rain') !== -1 && f.indexOf('snow') !== -1)) return COND.RAIN_AND_SNOW;
  if (f.indexOf('snow') !== -1 || f.indexOf('flurr') !== -1) return f.indexOf('heavy') !== -1 ? COND.HEAVY_SNOW : COND.LIGHT_SNOW;
  if (f.indexOf('rain') !== -1 || f.indexOf('shower') !== -1 || f.indexOf('drizzle') !== -1 || f.indexOf('storm') !== -1) {
    return f.indexOf('heavy') !== -1 || f.indexOf('storm') !== -1 ? COND.HEAVY_RAIN : COND.LIGHT_RAIN;
  }
  if (f.indexOf('partly') !== -1) return COND.PARTLY_CLOUDY;
  if (f.indexOf('cloud') !== -1 || f.indexOf('overcast') !== -1 || f.indexOf('fog') !== -1 || f.indexOf('mist') !== -1) return COND.CLOUDY;
  if (f.indexOf('sun') !== -1 || f.indexOf('clear') !== -1 || f.indexOf('fair') !== -1) return COND.SUN;
  return COND.UNKNOWN;
}

function isSnowCode(codeStr) {
  var c = (codeStr || '').toLowerCase();
  return c.indexOf('snow') !== -1 || c.indexOf('sleet') !== -1;
}

function formatHourShort(epochSec, offsetMin) {
  var effOffset = (typeof offsetMin === 'number' && !isNaN(offsetMin)) ? offsetMin : -new Date().getTimezoneOffset();
  var localMs = (epochSec + effOffset * 60) * 1000;
  var d = new Date(localMs);
  var h = d.getUTCHours();
  var suffix = h >= 12 ? 'p' : 'a';
  var h12 = h % 12;
  if (h12 === 0) h12 = 12;
  return h12 + suffix;
}

function formatWind(speedProp, dirProp) {
  var speedTxt = readText(speedProp);
  if (!speedTxt && speedProp && speedProp.numericValue && typeof speedProp.numericValue.value === 'number') {
    var val = speedProp.numericValue.value;
    var u = speedProp.numericValue.unit || 'm/s';
    var target = userWindUnit || (userTempUnit === '°F' ? 'mph' : 'km/h');
    var mps = val;
    if (u === 'km/h') mps = val / 3.6;
    else if (u === 'mph') mps = val / 2.23694;
    else if (u === 'knots') mps = val / 1.94384;
    if (target === 'mph') speedTxt = Math.round(mps * 2.23694) + 'mph';
    else if (target === 'knots') speedTxt = Math.round(mps * 1.94384) + 'kt';
    else if (target === 'm/s') speedTxt = Math.round(mps) + 'm/s';
    else speedTxt = Math.round(mps * 3.6) + 'km/h';
  }
  if (!speedTxt) return '';
  speedTxt = speedTxt.replace(/\s+/g, '');
  var dir = readNumber(dirProp);
  if (dir !== null) {
    var idx = Math.round((((dir % 360) + 360) % 360) / 45) % 8;
    speedTxt = speedTxt + ' ' + COMPASS[idx];
  }
  return speedTxt.slice(0, 13);
}

function sanitizeField(str, maxLen) {
  return String(str || '').replace(/[|\r\n;]/g, ' ').replace(/\s+/g, ' ').trim().slice(0, maxLen);
}

// ---------------------------------------------------------------- plugin handlers

function processPhone(envelope) {
  lastPhoneEnvelope = envelope;
  if (!envelope || !envelope.instances || !envelope.instances.length) return;
  var p = envelope.instances[0].properties || {};
  var prevBatt = snapshot.PhoneBatt;
  var prevCharging = snapshot.PhoneCharging;

  var lvl = readNumber(p.battery_level);
  if (lvl !== null) {
    snapshot.PhoneBatt = Math.max(0, Math.min(100, Math.round(lvl)));
  }

  var charging = 0;
  var chargeProp = p.charging || p.is_charging || p.battery_charging || p.power_state;
  if (chargeProp) {
    if (chargeProp.boolean && chargeProp.boolean.value) {
      charging = 1;
    } else {
      var ct = readText(chargeProp).toLowerCase();
      if (ct.indexOf('charg') !== -1 && ct.indexOf('discharg') === -1 && ct.indexOf('not') === -1) {
        charging = 1;
      }
    }
  }
  snapshot.PhoneCharging = charging;

  // Avoid waking BLE when unrelated phone_state properties (e.g. wifi/cell) fire without a battery change
  if (snapshot.PhoneBatt !== prevBatt || snapshot.PhoneCharging !== prevCharging) {
    schedulePush(false);
  }
}

function pickWeatherInstance(instances) {
  if (!instances || !instances.length) return null;
  if (settings.locationId) {
    for (var i = 0; i < instances.length; i++) {
      if (instances[i].instanceId === settings.locationId) {
        return instances[i];
      }
    }
  }
  return instances[0];
}

function updateLocationsFromWeather(instances) {
  if (!instances || !instances.length) return;
  if (savedLocations.length) return;
  var list = [];
  for (var i = 0; i < instances.length; i++) {
    var inst = instances[i];
    var name = readText(inst.properties && inst.properties.name) || ('Location ' + (i + 1));
    list.push({ id: inst.instanceId, name: name, current: i === 0 });
  }
  savedLocations = list;
}

function buildHourlyString(p, nowSec, utcOff) {
  var hTemp = p.hourly_temperature && p.hourly_temperature.series;
  if (!hTemp || hTemp.start === undefined || !hTemp.stepSec) return '';
  var tVals = hTemp.numericValue && hTemp.numericValue.values;
  var tUnit = (hTemp.numericValue && hTemp.numericValue.unit) || '';
  var tTexts = hTemp.shortText && hTemp.shortText.values;
  var hCodes = p.hourly_condition_code && p.hourly_condition_code.series &&
               p.hourly_condition_code.series.longText && p.hourly_condition_code.series.longText.values;
  var hPrec = p.hourly_precipitation && p.hourly_precipitation.series &&
              p.hourly_precipitation.series.numericValue && p.hourly_precipitation.series.numericValue.values;

  var effOff = (typeof utcOff === 'number' && !isNaN(utcOff)) ? utcOff : -new Date().getTimezoneOffset();
  var startIdx = Math.floor((nowSec - hTemp.start) / hTemp.stepSec) + 1;
  if (startIdx < 0) startIdx = 0;

  var parts = [];
  var maxLen = (tVals && tVals.length) || (tTexts && tTexts.length) || 0;
  for (var i = 0; i < 4 && (startIdx + i) < maxLen; i++) {
    var idx = startIdx + i;
    var temp = TEMP_UNKNOWN;
    if (tVals && typeof tVals[idx] === 'number' && !isNaN(tVals[idx])) {
      temp = convertTemp(tVals[idx], tUnit);
    } else if (tTexts && tTexts[idx]) {
      var m = String(tTexts[idx]).match(/-?\d+/);
      if (m) temp = parseInt(m[0], 10);
    }
    if (temp === TEMP_UNKNOWN) continue;
    var epoch = hTemp.start + idx * hTemp.stepSec;
    var hr = new Date((epoch + effOff * 60) * 1000).getUTCHours();
    var cond = mapConditionCode(hCodes && hCodes[idx], '');
    var prec = (hPrec && typeof hPrec[idx] === 'number' && !isNaN(hPrec[idx])) ? Math.round(hPrec[idx]) : -1;
    parts.push(hr + ',' + temp + ',' + cond + ',' + prec);
  }
  return parts.join(';');
}

function buildDailyString(p, nowSec, utcOff) {
  var dHi = p.daily_high && p.daily_high.series;
  var dLo = p.daily_low && p.daily_low.series;
  if (!dHi || !dLo || dHi.start === undefined || !dHi.stepSec) return '';
  var hiVals = dHi.numericValue && dHi.numericValue.values;
  var hiUnit = (dHi.numericValue && dHi.numericValue.unit) || '';
  var loVals = dLo.numericValue && dLo.numericValue.values;
  var loUnit = (dLo.numericValue && dLo.numericValue.unit) || '';
  var hiTexts = dHi.shortText && dHi.shortText.values;
  var loTexts = dLo.shortText && dLo.shortText.values;
  var dCodes = p.daily_condition_code && p.daily_condition_code.series &&
               p.daily_condition_code.series.longText && p.daily_condition_code.series.longText.values;
  var dPrec = p.daily_precipitation && p.daily_precipitation.series &&
              p.daily_precipitation.series.numericValue && p.daily_precipitation.series.numericValue.values;

  var effOff = (typeof utcOff === 'number' && !isNaN(utcOff)) ? utcOff : -new Date().getTimezoneOffset();
  var todayIdx = Math.floor((nowSec - dHi.start) / dHi.stepSec);
  var startIdx = (todayIdx < 0) ? 0 : todayIdx + 1; // start from tomorrow

  var parts = [];
  var maxLen = (hiVals && hiVals.length) || (hiTexts && hiTexts.length) || 0;
  for (var i = 0; i < 3 && (startIdx + i) < maxLen; i++) {
    var idx = startIdx + i;
    var hi = TEMP_UNKNOWN;
    var lo = TEMP_UNKNOWN;
    if (hiVals && typeof hiVals[idx] === 'number' && !isNaN(hiVals[idx])) hi = convertTemp(hiVals[idx], hiUnit);
    else if (hiTexts && hiTexts[idx]) {
      var mh = String(hiTexts[idx]).match(/-?\d+/);
      if (mh) hi = parseInt(mh[0], 10);
    }
    if (loVals && typeof loVals[idx] === 'number' && !isNaN(loVals[idx])) lo = convertTemp(loVals[idx], loUnit);
    else if (loTexts && loTexts[idx]) {
      var ml = String(loTexts[idx]).match(/-?\d+/);
      if (ml) lo = parseInt(ml[0], 10);
    }
    if (hi === TEMP_UNKNOWN || lo === TEMP_UNKNOWN) continue;
    var epoch = dHi.start + idx * dHi.stepSec;
    // Add 12h so weekday calculation is always solidly midday in local time
    var wday = new Date((epoch + effOff * 60 + 43200) * 1000).getUTCDay();
    var cond = mapConditionCode(dCodes && dCodes[idx], '');
    var prec = (dPrec && typeof dPrec[idx] === 'number' && !isNaN(dPrec[idx])) ? Math.round(dPrec[idx]) : -1;
    parts.push(wday + ',' + hi + ',' + lo + ',' + cond + ',' + prec);
  }
  return parts.join(';');
}

function processWeather(envelope) {
  lastWeatherEnvelope = envelope;
  if (!envelope || !envelope.instances || !envelope.instances.length) return;

  updateLocationsFromWeather(envelope.instances);
  var loc = pickWeatherInstance(envelope.instances);
  if (!loc || !loc.properties) return;

  var p = loc.properties;
  var temp = readTemp(p.temperature);
  if (temp !== TEMP_UNKNOWN) snapshot.Temp = temp;

  var fl = readTemp(p.feels_like);
  snapshot.FeelsLike = fl !== TEMP_UNKNOWN ? fl : snapshot.Temp;

  var hi = readTemp(p.high);
  var lo = readTemp(p.low);
  if (hi !== TEMP_UNKNOWN) snapshot.TempHigh = hi;
  if (lo !== TEMP_UNKNOWN) snapshot.TempLow = lo;

  var codeStr = readLongText(p.condition_code);
  var condTxt = readText(p.condition);
  snapshot.CondCode = mapConditionCode(codeStr, condTxt);

  var uv = readNumber(p.uv_index);
  snapshot.UvIndex = uv !== null ? Math.max(0, Math.min(15, Math.round(uv))) : -1;

  // Sunrise / Sunset (today + tomorrow's sunrise if available in daily_sunrise)
  var sunrise = readTimestamp(p.sunrise);
  var sunset = readTimestamp(p.sunset);
  var sunriseNext = 0;
  var nowSec = Math.floor(Date.now() / 1000);

  if (p.daily_sunrise && p.daily_sunrise.series && p.daily_sunrise.series.timestamp && p.daily_sunrise.series.timestamp.values) {
    var srVals = p.daily_sunrise.series.timestamp.values;
    if (!sunrise && srVals[0]) sunrise = Math.round(srVals[0]);
    for (var s = 0; s < srVals.length; s++) {
      if (srVals[s] && Math.round(srVals[s]) > (sunset || nowSec)) {
        sunriseNext = Math.round(srVals[s]);
        break;
      }
    }
  }
  if (!sunset && p.daily_sunset && p.daily_sunset.series && p.daily_sunset.series.timestamp && p.daily_sunset.series.timestamp.values) {
    var ssVals = p.daily_sunset.series.timestamp.values;
    if (ssVals[0]) sunset = Math.round(ssVals[0]);
  }
  if (!sunriseNext && sunrise) {
    sunriseNext = sunrise + 86400;
  }

  snapshot.SunriseToday = sunrise;
  snapshot.SunsetToday = sunset;
  snapshot.SunriseNext = sunriseNext;

  // Precipitation + Peak hour + Snow detection
  var utcOff = readNumber(p.utc_offset);
  var curPrecip = readNumber(p.precipitation);
  var snowNow = isSnowCode(codeStr) || isSnowCode(condTxt);
  var precipPct = curPrecip !== null ? Math.max(0, Math.min(100, Math.round(curPrecip))) : -1;
  var precipSnow = snowNow ? 1 : 0;
  var precipSub = '';

  var hPrecip = p.hourly_precipitation && p.hourly_precipitation.series;
  var hCodes = p.hourly_condition_code && p.hourly_condition_code.series;
  if (hPrecip && hPrecip.numericValue && hPrecip.numericValue.values && hPrecip.start !== undefined && hPrecip.stepSec) {
    var vals = hPrecip.numericValue.values;
    var startIdx = Math.floor((nowSec - hPrecip.start) / hPrecip.stepSec);
    if (startIdx < 0) startIdx = 0;
    var endIdx = Math.min(vals.length, startIdx + 12);

    var peakVal = -1;
    var peakIdx = -1;
    var peakSnow = false;
    var anySnow = snowNow;

    for (var idx = startIdx; idx < endIdx; idx++) {
      var v = vals[idx];
      var hCode = '';
      if (hCodes && hCodes.longText && hCodes.longText.values && hCodes.longText.values[idx]) {
        hCode = hCodes.longText.values[idx];
      }
      var idxSnow = isSnowCode(hCode);
      if (idxSnow && typeof v === 'number' && v > 0) anySnow = true;
      if (typeof v === 'number' && !isNaN(v)) {
        if (v > peakVal) {
          peakVal = v;
          peakIdx = idx;
          peakSnow = idxSnow;
        }
      }
    }

    if (peakVal >= 0) {
      var roundedPeak = Math.max(0, Math.min(100, Math.round(peakVal)));
      if (curPrecip !== null && Math.round(curPrecip) > roundedPeak) {
        precipPct = Math.round(curPrecip);
        precipSub = precipPct > 0 ? 'Now' : 'Dry';
        precipSnow = snowNow ? 1 : 0;
      } else {
        precipPct = roundedPeak;
        precipSnow = (peakSnow || anySnow) ? 1 : 0;
        if (precipPct === 0) {
          precipSub = 'Dry';
        } else if (peakIdx <= startIdx) {
          precipSub = 'Now';
        } else {
          var peakEpoch = hPrecip.start + peakIdx * hPrecip.stepSec;
          precipSub = 'At ' + formatHourShort(peakEpoch, utcOff);
        }
      }
    }
  } else {
    if (!precipSnow && p.daily_condition_code && p.daily_condition_code.series &&
        p.daily_condition_code.series.longText && p.daily_condition_code.series.longText.values) {
      var todayCode = p.daily_condition_code.series.longText.values[0];
      if (isSnowCode(todayCode)) precipSnow = 1;
    }
    if (precipPct === 0) {
      precipSub = 'Dry';
    } else if (precipPct > 0) {
      precipSub = (snapshot.CondCode >= COND.LIGHT_RAIN && snapshot.CondCode <= COND.RAIN_AND_SNOW) ? 'Now' : 'Today';
    }
  }

  snapshot.PrecipPct = precipPct;
  snapshot.PrecipSnow = precipSnow;
  snapshot.PrecipSub = precipSub;

  // Detailed Weather page fields (only serialized when Detailed Weather page is enabled)
  if (settings.pageWeather) {
    snapshot.WxCity = sanitizeField(readText(p.name), 19);
    snapshot.WxCond = sanitizeField(condTxt || readLongText(p.condition), 19);
    var hum = readNumber(p.humidity);
    snapshot.WxHumid = hum !== null ? Math.max(0, Math.min(100, Math.round(hum))) : -1;
    snapshot.WxWind = formatWind(p.wind_speed, p.wind_direction);
    snapshot.WxHours = buildHourlyString(p, nowSec, utcOff);
    snapshot.WxDays = buildDailyString(p, nowSec, utcOff);
  }

  schedulePush(false);
}

function processCalendar(envelope) {
  lastCalEnvelope = envelope;
  snapshot.CalStatus = 0;
  var instances = (envelope && envelope.instances) || [];
  var nowSec = Math.floor(Date.now() / 1000);
  var events = [];

  for (var i = 0; i < instances.length; i++) {
    var p = instances[i] && instances[i].properties;
    if (!p) continue;
    var startTs = readTimestamp(p.starts_at);
    var endTs = readTimestamp(p.ends_at);
    var allDay = (p.all_day && p.all_day.boolean && p.all_day.boolean.value) ? 1 : 0;
    if (!startTs) continue;
    if (endTs && endTs < nowSec) continue; // skip already-ended events
    var title = sanitizeField(readLongText(p.name) || readText(p.name) || 'Event', 25);
    events.push({ startTs: startTs, endTs: endTs || 0, allDay: allDay, title: title });
  }

  events.sort(function (a, b) {
    if (a.startTs !== b.startTs) return a.startTs - b.startTs;
    return b.allDay - a.allDay;
  });

  var lines = [];
  for (var j = 0; j < events.length && lines.length < 5; j++) {
    var ev = events[j];
    lines.push(ev.startTs + '|' + ev.endTs + '|' + ev.allDay + '|' + ev.title);
  }

  snapshot.CalData = lines.join('\n');
  schedulePush(false);
}

function processUnits(envelope) {
  if (!envelope || !envelope.instances || !envelope.instances.length) return;
  var p = envelope.instances[0].properties || {};
  var tempUnit = readText(p.temperature);
  var windUnit = readText(p.wind_speed);
  var changed = false;
  if (tempUnit && tempUnit !== userTempUnit) {
    userTempUnit = tempUnit;
    changed = true;
  }
  if (windUnit && windUnit !== userWindUnit) {
    userWindUnit = windUnit;
    changed = true;
  }
  if (changed && lastWeatherEnvelope) {
    processWeather(lastWeatherEnvelope);
  }
}

function processSavedLocations(envelope) {
  if (!envelope || !envelope.instances) return;
  var list = [];
  for (var i = 0; i < envelope.instances.length; i++) {
    var inst = envelope.instances[i];
    var p = inst.properties || {};
    var name = readText(p.name) || ('Location ' + (i + 1));
    var current = !!(p.current && p.current.boolean && p.current.boolean.value);
    list.push({ id: inst.instanceId, name: name, current: current });
  }
  if (list.length) {
    savedLocations = list;
  }
}

// ---------------------------------------------------------------- watch messaging

function buildFullPayload() {
  var payload = {
    ThemeMode: settings.themeMode,
    ShadeSub: settings.shadeSub,
    ShadeMain: settings.shadeMain,
    ShadeWindow: settings.shadeWindow,
    UvTint: settings.uvTint,
    PageCal: settings.pageCal,
    PageWeather: settings.pageWeather,
    PageFlick: settings.pageFlick,
    PageTimeout: settings.pageTimeout,
    SleepEnabled: settings.sleepEnabled,
    SleepSched: serializeSleepSched(settings),
    BtVibe: settings.btVibe,
    Tz1Label: settings.tz1.label,
    Tz1Offset: resolveZoneOffsetMin(settings.tz1),
    Tz1Is24h: settings.tz1.is24h,
    Tz2Label: settings.tz2.label,
    Tz2Offset: resolveZoneOffsetMin(settings.tz2),
    Tz2Is24h: settings.tz2.is24h
  };

  if (snapshot.Temp !== TEMP_UNKNOWN) payload.Temp = snapshot.Temp;
  if (snapshot.FeelsLike !== TEMP_UNKNOWN) payload.FeelsLike = snapshot.FeelsLike;
  if (snapshot.TempHigh !== TEMP_UNKNOWN) payload.TempHigh = snapshot.TempHigh;
  if (snapshot.TempLow !== TEMP_UNKNOWN) payload.TempLow = snapshot.TempLow;
  if (snapshot.CondCode > 0) payload.CondCode = snapshot.CondCode;
  if (snapshot.PrecipPct >= 0) {
    payload.PrecipPct = snapshot.PrecipPct;
    payload.PrecipSnow = snapshot.PrecipSnow;
  }
  if (snapshot.PrecipSub) payload.PrecipSub = snapshot.PrecipSub;
  if (snapshot.UvIndex >= 0) payload.UvIndex = snapshot.UvIndex;
  if (snapshot.SunriseToday > 0) payload.SunriseToday = snapshot.SunriseToday;
  if (snapshot.SunsetToday > 0) payload.SunsetToday = snapshot.SunsetToday;
  if (snapshot.SunriseNext > 0) payload.SunriseNext = snapshot.SunriseNext;
  if (snapshot.PhoneBatt >= 0) {
    payload.PhoneBatt = snapshot.PhoneBatt;
    payload.PhoneCharging = snapshot.PhoneCharging;
  }

  if (settings.pageWeather) {
    if (snapshot.WxCity) payload.WxCity = snapshot.WxCity;
    if (snapshot.WxCond) payload.WxCond = snapshot.WxCond;
    if (snapshot.WxHumid >= 0) payload.WxHumid = snapshot.WxHumid;
    if (snapshot.WxWind) payload.WxWind = snapshot.WxWind;
    if (snapshot.WxHours) payload.WxHours = snapshot.WxHours;
    if (snapshot.WxDays) payload.WxDays = snapshot.WxDays;
  }

  if (settings.pageCal) {
    payload.CalStatus = snapshot.CalStatus;
    if (lastCalEnvelope || snapshot.CalData) {
      payload.CalData = snapshot.CalData;
    }
  }

  return payload;
}

function diffPayload(full, prev) {
  if (!prev) return full;
  var delta = {};
  var keys = Object.keys(full);
  for (var i = 0; i < keys.length; i++) {
    var k = keys[i];
    if (full[k] !== prev[k]) {
      delta[k] = full[k];
    }
  }
  return delta;
}

function sendNow(retriesLeft, forceFull) {
  var full = buildFullPayload();
  var toSend = forceFull ? full : diffPayload(full, lastAckedPayload);
  var keys = Object.keys(toSend);
  if (!keys.length) {
    return;
  }

  Pebble.sendAppMessage(toSend, function () {
    if (!lastAckedPayload) lastAckedPayload = {};
    for (var i = 0; i < keys.length; i++) {
      lastAckedPayload[keys[i]] = toSend[keys[i]];
    }
    log('Synced ' + keys.length + ' key(s) to watch (' + keys.join(',') + ')');
  }, function (err) {
    log('sendAppMessage failed: ' + JSON.stringify(err));
    if (retriesLeft > 0) {
      if (retryTimer) clearTimeout(retryTimer);
      retryTimer = setTimeout(function () {
        retryTimer = null;
        sendNow(retriesLeft - 1, forceFull);
      }, 2000);
    }
  });
}

function schedulePush(forceFull) {
  if (forceFull) forceFullPush = true;
  if (pushTimer) return;
  pushTimer = setTimeout(function () {
    var full = forceFullPush;
    forceFullPush = false;
    pushTimer = null;
    sendNow(1, full);
  }, 150);
}

// ---------------------------------------------------------------- subscriptions

function syncOptionalSubscriptions() {
  if (typeof Pebble.subscribeToSource !== 'function') return;

  // Weather subscription: expand properties only when Detailed Weather page is enabled
  var wantDetail = !!settings.pageWeather;
  if (!weatherSub || wantDetail !== subscribedWeatherDetail) {
    if (weatherSub) {
      try { weatherSub.unsubscribe(); } catch (e) {}
      weatherSub = null;
    }
    subscribedWeatherDetail = wantDetail;
    var props = [
      'name', 'temperature', 'feels_like', 'high', 'low',
      'condition', 'condition_code', 'uv_index', 'precipitation',
      'sunrise', 'sunset', 'daily_sunrise', 'daily_sunset',
      'hourly_precipitation', 'hourly_condition_code',
      'daily_condition_code', 'utc_offset'
    ];
    if (wantDetail) {
      props = props.concat([
        'humidity', 'wind_speed', 'wind_direction',
        'hourly_temperature', 'daily_high', 'daily_low', 'daily_precipitation'
      ]);
    }
    weatherSub = Pebble.subscribeToSource({
      category: 'weather',
      item: 'location',
      properties: props,
      onData: processWeather,
      onError: function (err) { log('weather/location error: ' + (err && err.code)); }
    });
  }

  // Calendar subscription: only active when Calendar page is enabled (avoids prompting Calendar permission otherwise)
  if (settings.pageCal && !calSub) {
    calSub = Pebble.subscribeToSource({
      category: 'calendar',
      item: 'event',
      properties: ['name', 'starts_at', 'ends_at', 'all_day'],
      limit: 10,
      onData: processCalendar,
      onError: function (err) {
        var code = err && err.code;
        log('calendar/event error: ' + code);
        snapshot.CalStatus = (code === 'PERMISSION_DENIED') ? 1 : 2;
        schedulePush(false);
      }
    });
  } else if (!settings.pageCal && calSub) {
    try { calSub.unsubscribe(); } catch (e) {}
    calSub = null;
  }
}

function subscribeAll() {
  for (var i = 0; i < baseSubscriptions.length; i++) {
    try { baseSubscriptions[i].unsubscribe(); } catch (e) {}
  }
  baseSubscriptions = [];

  if (typeof Pebble.subscribeToSource !== 'function') {
    log('Pebble.subscribeToSource not available on this host');
    return;
  }

  baseSubscriptions.push(Pebble.subscribeToSource({
    category: 'preferences',
    item: 'units',
    onData: processUnits,
    onError: function (err) { log('preferences/units error: ' + (err && err.code)); }
  }));

  baseSubscriptions.push(Pebble.subscribeToSource({
    category: 'preferences',
    item: 'weather_location',
    onData: processSavedLocations,
    onError: function (err) { log('preferences/weather_location error: ' + (err && err.code)); }
  }));

  baseSubscriptions.push(Pebble.subscribeToSource({
    category: 'phone',
    item: 'phone_state',
    onData: processPhone,
    onError: function (err) { log('phone/phone_state error: ' + (err && err.code)); }
  }));

  syncOptionalSubscriptions();
}

// ---------------------------------------------------------------- config page messaging

function getWatchInfo() {
  var platform = '';
  var model = '';
  try {
    if (typeof Pebble !== 'undefined' && typeof Pebble.getActiveWatchInfo === 'function') {
      var info = Pebble.getActiveWatchInfo();
      if (info) {
        if (typeof info.platform === 'string') platform = info.platform.toLowerCase();
        if (typeof info.model === 'string') model = info.model;
      }
    }
  } catch (err) {
    log('getActiveWatchInfo failed: ' + err);
  }
  var isColor = !(platform === 'aplite' || platform === 'diorite' || platform === 'flint');
  return {
    platform: platform,
    model: model,
    isColor: isColor
  };
}

Pebble.addEventListener('configmessage', function (e) {
  var msg = (e && e.data) || {};
  switch (msg.type) {
    case 'getState':
      e.respond({ settings: settings, locations: savedLocations, watch: getWatchInfo() });
      return;
    case 'saveSettings':
      saveSettings(msg.settings);
      syncOptionalSubscriptions();
      if (lastWeatherEnvelope) {
        processWeather(lastWeatherEnvelope);
      } else {
        schedulePush(false);
      }
      e.respond({ ok: true, settings: settings });
      return;
    case 'resetDefaults':
      saveSettings(cloneDefaults());
      syncOptionalSubscriptions();
      if (lastWeatherEnvelope) {
        processWeather(lastWeatherEnvelope);
      } else {
        schedulePush(false);
      }
      e.respond({ settings: settings, locations: savedLocations, watch: getWatchInfo() });
      return;
    default:
      e.respond({ error: 'Unknown config message type' });
  }
});

// ---------------------------------------------------------------- lifecycle

Pebble.addEventListener('appmessage', function (e) {
  var payload = (e && e.payload) || {};
  if (payload.WatchReady) {
    log('Watch requested full sync');
    lastAckedPayload = null;
    schedulePush(true);
  }
});

Pebble.addEventListener('ready', function () {
  log('PKJS ready');
  lastAckedPayload = null;
  subscribeAll();
  schedulePush(true);
});
