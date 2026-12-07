// Fetches local weather from Open-Meteo (no API key) and sends it to the watch.

var UNITS = 'fahrenheit'; // or 'celsius'

// Must match the Weather enum in src/c/state.h
var WX = { UNKNOWN: 0, CLEAR: 1, PARTLY: 2, CLOUDY: 3, FOG: 4, DRIZZLE: 5, RAIN: 6, SNOW: 7, STORM: 8 };

// WMO weather interpretation codes -> our small set
function mapWeatherCode(code) {
  if (code === 0) return WX.CLEAR;
  if (code === 1 || code === 2) return WX.PARTLY;
  if (code === 3) return WX.CLOUDY;
  if (code === 45 || code === 48) return WX.FOG;
  if (code >= 51 && code <= 57) return WX.DRIZZLE;
  if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return WX.RAIN;
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return WX.SNOW;
  if (code >= 95) return WX.STORM;
  return WX.UNKNOWN;
}

// "2026-12-07T07:12" (local time) -> minutes after midnight
function toMinutes(iso) {
  var hm = iso.split('T')[1].split(':');
  return parseInt(hm[0], 10) * 60 + parseInt(hm[1], 10);
}

function get(url, onLoad, onError) {
  var xhr = new XMLHttpRequest();
  xhr.onload = function () {
    if (xhr.status >= 200 && xhr.status < 300) {
      onLoad(xhr.responseText);
    } else {
      onError('HTTP ' + xhr.status);
    }
  };
  xhr.onerror = function () { onError('network error'); };
  xhr.open('GET', url);
  xhr.send();
}

function fetchWeather(lat, lon) {
  var url = 'https://api.open-meteo.com/v1/forecast' +
    '?latitude=' + lat.toFixed(3) + '&longitude=' + lon.toFixed(3) +
    '&current=temperature_2m,weather_code' +
    '&daily=sunrise,sunset&forecast_days=1&timezone=auto' +
    '&temperature_unit=' + UNITS;

  get(url, function (text) {
    var data = JSON.parse(text);
    var msg = {
      TEMP: Math.round(data.current.temperature_2m),
      WEATHER_CODE: mapWeatherCode(data.current.weather_code),
      SUNRISE: toMinutes(data.daily.sunrise[0]),
      SUNSET: toMinutes(data.daily.sunset[0]),
      LATITUDE: Math.round(lat),
      FREEZING: data.current.temperature_2m <= (UNITS === 'fahrenheit' ? 32 : 0) ? 1 : 0
    };
    console.log('Weather: ' + JSON.stringify(msg));
    Pebble.sendAppMessage(msg,
      function () { console.log('Weather sent'); },
      function (e) { console.log('Weather send failed: ' + JSON.stringify(e)); });
  }, function (err) {
    console.log('Weather fetch failed: ' + err);
  });
}

function updateWeather() {
  navigator.geolocation.getCurrentPosition(
    function (pos) { fetchWeather(pos.coords.latitude, pos.coords.longitude); },
    function (err) { console.log('Location error: ' + err.message); },
    { timeout: 15000, maximumAge: 60 * 60 * 1000 }
  );
}

Pebble.addEventListener('ready', function () {
  updateWeather();
});

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload.REQUEST_WEATHER !== undefined) {
    updateWeather();
  }
});
