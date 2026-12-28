// Rational watchface — PebbleKit JS companion using Pebble SDK 4.44+ Plugin API
//
// Subscribes to built-in / active plugins:
//   - phone/phone_state          -> phone battery level (+ charging state when available)
//   - weather/location           -> temp, feels_like, high/low, condition, precip, hourly precip, UV, sunrise/sunset
//   - preferences/units          -> user's °F / °C preference
//   - preferences/weather_location -> saved weather locations for settings dropdown

var SETTINGS_KEY = 'rational_settings_v1';
var TEMP_UNKNOWN = -999;

var DEFAULT_SETTINGS = {
  themeMode: 0, // 0 = Auto Reverse (Dark day / Light night), 1 = Auto, 2 = Always Dark, 3 = Always Light
  shadeSub: 0,
  shadeMain: 0,
  shadeWindow: 0, // 0 = Strict PM (12p-11:59p), 1 = Night (6p-5:59a)
  uvTint: 0,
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

var settings = loadSettings();
var userTempUnit = ''; // '°F' or '°C' from preferences/units
var savedLocations = [];
var lastWeatherEnvelope = null;
var lastPhoneEnvelope = null;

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
  PhoneCharging: 0
};

var pushTimer = null;
var retryTimer = null;
var forceFullPush = false;
var lastAckedPayload = null;
var subscriptions = [];

function log(msg) {
  console.log('[Rational] ' + msg);
}

// ---------------------------------------------------------------- settings

function cloneDefaults() {
  return {
    themeMode: DEFAULT_SETTINGS.themeMode,
    shadeSub: DEFAULT_SETTINGS.shadeSub,
    shadeMain: DEFAULT_SETTINGS.shadeMain,
    shadeWindow: DEFAULT_SETTINGS.shadeWindow,
    uvTint: DEFAULT_SETTINGS.uvTint,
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
    return {
      themeMode: mode,
      shadeSub: parsed.shadeSub ? 1 : 0,
      shadeMain: parsed.shadeMain ? 1 : 0,
      shadeWindow: parseInt(parsed.shadeWindow, 10) === 1 ? 1 : 0,
      uvTint: parsed.uvTint ? 1 : 0,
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
  settings = {
    themeMode: mode,
    shadeSub: next && next.shadeSub ? 1 : 0,
    shadeMain: next && next.shadeMain ? 1 : 0,
    shadeWindow: parseInt(next && next.shadeWindow, 10) === 1 ? 1 : 0,
    uvTint: next && next.uvTint ? 1 : 0,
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

function readTemp(prop) {
  if (!prop) return TEMP_UNKNOWN;
  if (prop.numericValue && typeof prop.numericValue.value === 'number' && !isNaN(prop.numericValue.value)) {
    var val = prop.numericValue.value;
    var unit = prop.numericValue.unit || '';
    if (userTempUnit === '°F' && unit.indexOf('C') !== -1) {
      val = val * 9 / 5 + 32;
    } else if (userTempUnit === '°C' && unit.indexOf('F') !== -1) {
      val = (val - 32) * 5 / 9;
    }
    return Math.round(val);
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
  if (savedLocations.length) return; // prefer preferences/weather_location when available
  var list = [];
  for (var i = 0; i < instances.length; i++) {
    var inst = instances[i];
    var name = readText(inst.properties && inst.properties.name) || ('Location ' + (i + 1));
    list.push({ id: inst.instanceId, name: name, current: i === 0 });
  }
  savedLocations = list;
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
    // Fallback when plugin doesn't provide hourly_precipitation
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

  schedulePush();
}

function processUnits(envelope) {
  if (!envelope || !envelope.instances || !envelope.instances.length) return;
  var p = envelope.instances[0].properties || {};
  var tempUnit = readText(p.temperature);
  if (tempUnit && tempUnit !== userTempUnit) {
    userTempUnit = tempUnit;
    log('User temperature unit: ' + userTempUnit);
    if (lastWeatherEnvelope) {
      processWeather(lastWeatherEnvelope);
    }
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

function subscribeAll() {
  for (var i = 0; i < subscriptions.length; i++) {
    try { subscriptions[i].unsubscribe(); } catch (e) {}
  }
  subscriptions = [];

  if (typeof Pebble.subscribeToSource !== 'function') {
    log('Pebble.subscribeToSource not available on this host');
    return;
  }

  subscriptions.push(Pebble.subscribeToSource({
    category: 'preferences',
    item: 'units',
    onData: processUnits,
    onError: function (err) { log('preferences/units error: ' + (err && err.code)); }
  }));

  subscriptions.push(Pebble.subscribeToSource({
    category: 'preferences',
    item: 'weather_location',
    onData: processSavedLocations,
    onError: function (err) { log('preferences/weather_location error: ' + (err && err.code)); }
  }));

  subscriptions.push(Pebble.subscribeToSource({
    category: 'phone',
    item: 'phone_state',
    onData: processPhone,
    onError: function (err) { log('phone/phone_state error: ' + (err && err.code)); }
  }));

  subscriptions.push(Pebble.subscribeToSource({
    category: 'weather',
    item: 'location',
    properties: [
      'name', 'temperature', 'feels_like', 'high', 'low',
      'condition', 'condition_code', 'uv_index', 'precipitation',
      'sunrise', 'sunset', 'daily_sunrise', 'daily_sunset',
      'hourly_precipitation', 'hourly_condition_code',
      'daily_condition_code', 'utc_offset'
    ],
    onData: processWeather,
    onError: function (err) { log('weather/location error: ' + (err && err.code)); }
  }));
}

// ---------------------------------------------------------------- config page messaging

Pebble.addEventListener('configmessage', function (e) {
  var msg = (e && e.data) || {};
  switch (msg.type) {
    case 'getState':
      e.respond({ settings: settings, locations: savedLocations });
      return;
    case 'saveSettings':
      saveSettings(msg.settings);
      if (lastWeatherEnvelope) {
        processWeather(lastWeatherEnvelope);
      } else {
        schedulePush();
      }
      e.respond({ ok: true, settings: settings });
      return;
    case 'resetDefaults':
      saveSettings(cloneDefaults());
      if (lastWeatherEnvelope) {
        processWeather(lastWeatherEnvelope);
      } else {
        schedulePush();
      }
      e.respond({ settings: settings, locations: savedLocations });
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
