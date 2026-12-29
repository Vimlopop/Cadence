/* Cadence PebbleKit JS companion logic (pure ES5). */

var keys = require('message_keys');
var configPage = require('./config_page');

var STORAGE_KEY = 'pebble_routines_config_v1';
var PENDING_KEY = 'pebble_routines_pending_sync_v1';

var MSG_TYPE_SYNC_BEGIN = 1;
var MSG_TYPE_SYNC_ROUTINE = 2;
var MSG_TYPE_SYNC_COMMIT = 3;
var MSG_TYPE_WATCH_READY = 4;

var MAX_ROUTINES = 6;
var MAX_STEPS = 10;

var syncInFlight = false;

function getDefaultConfig() {
  return {
    nextId: 4,
    touchEnabled: true,
    routines: [
      {
        id: 1,
        name: 'Morning Routine',
        color: 0,
        autoStart: true,
        hour: 7,
        min: 0,
        days: 127,
        autoAdvance: false,
        steps: [
          { name: 'Drink Water', dur: 0 },
          { name: 'Make Bed', dur: 120 },
          { name: 'Stretch', dur: 300 },
          { name: 'Brush Teeth', dur: 120 },
          { name: 'Plan Top 3', dur: 180 }
        ]
      },
      {
        id: 2,
        name: 'Deep Work',
        color: 1,
        autoStart: false,
        hour: 9,
        min: 30,
        days: 62,
        autoAdvance: false,
        steps: [
          { name: 'Phone Away', dur: 0 },
          { name: 'Focus Sprint', dur: 1500 },
          { name: 'Walk & Water', dur: 300 }
        ]
      },
      {
        id: 3,
        name: 'Evening Wind-Down',
        color: 3,
        autoStart: true,
        hour: 21,
        min: 30,
        days: 127,
        autoAdvance: false,
        steps: [
          { name: 'Prep Tomorrow', dur: 180 },
          { name: 'Tidy Space', dur: 120 },
          { name: 'Brush & Floss', dur: 180 },
          { name: 'Read Book', dur: 900 }
        ]
      }
    ]
  };
}

function loadConfig() {
  try {
    var raw = localStorage.getItem(STORAGE_KEY);
    if (raw) {
      var parsed = JSON.parse(raw);
      if (parsed && parsed.routines && parsed.routines.length > 0) {
        return parsed;
      }
    }
  } catch (err) {
    console.log('loadConfig failed: ' + err);
  }
  return getDefaultConfig();
}

function saveConfig(cfg) {
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(cfg));
  } catch (err) {
    console.log('saveConfig failed: ' + err);
  }
}

function setPendingSync(flag) {
  try {
    localStorage.setItem(PENDING_KEY, flag ? '1' : '0');
  } catch (err) {
    console.log('setPendingSync failed: ' + err);
  }
}

function isPendingSync() {
  try {
    return localStorage.getItem(PENDING_KEY) === '1';
  } catch (err) {
    return false;
  }
}

function cleanText(str, maxLen) {
  return String(str || '').replace(/[|\r\n]/g, ' ').replace(/^\s+|\s+$/g, '').slice(0, maxLen);
}

function packSteps(steps) {
  var lines = [];
  if (!steps || !steps.length) {
    return 'Start|0';
  }
  for (var i = 0; i < steps.length && i < MAX_STEPS; i++) {
    var name = cleanText(steps[i].name, 19);
    if (!name) {
      continue;
    }
    var dur = parseInt(steps[i].dur, 10) || 0;
    if (dur < 0) {
      dur = 0;
    }
    if (dur > 65535) {
      dur = 65535;
    }
    lines.push(name + '|' + dur);
  }
  return lines.length > 0 ? lines.join('\n') : 'Start|0';
}

function buildSyncQueue(cfg) {
  var routines = (cfg && cfg.routines) ? cfg.routines.slice(0, MAX_ROUTINES) : [];
  var queue = [];

  var beginMsg = {};
  beginMsg[keys.MSG_TYPE] = MSG_TYPE_SYNC_BEGIN;
  beginMsg[keys.ROUTINE_COUNT] = routines.length;
  queue.push(beginMsg);

  for (var i = 0; i < routines.length; i++) {
    var r = routines[i];
    var msg = {};
    msg[keys.MSG_TYPE] = MSG_TYPE_SYNC_ROUTINE;
    msg[keys.ROUTINE_INDEX] = i;
    msg[keys.ROUTINE_ID] = parseInt(r.id, 10) || (i + 1);
    msg[keys.ROUTINE_NAME] = cleanText(r.name, 19) || ('Routine ' + (i + 1));
    msg[keys.ROUTINE_COLOR] = (parseInt(r.color, 10) || 0) % 8;
    msg[keys.ROUTINE_AUTO_START] = r.autoStart ? 1 : 0;
    msg[keys.ROUTINE_HOUR] = Math.max(0, Math.min(23, parseInt(r.hour, 10) || 0));
    msg[keys.ROUTINE_MIN] = Math.max(0, Math.min(59, parseInt(r.min, 10) || 0));
    msg[keys.ROUTINE_DAYS] = (parseInt(r.days, 10) || 0) & 127;
    msg[keys.ROUTINE_AUTO_ADVANCE] = r.autoAdvance ? 1 : 0;
    msg[keys.ROUTINE_STEPS_PACKED] = packSteps(r.steps);
    queue.push(msg);
  }

  var commitMsg = {};
  commitMsg[keys.MSG_TYPE] = MSG_TYPE_SYNC_COMMIT;
  commitMsg[keys.TOUCH_ENABLED] = cfg.touchEnabled === false ? 0 : 1;
  queue.push(commitMsg);

  return queue;
}

function sendConfigToWatch(cfg) {
  if (syncInFlight) {
    setPendingSync(true);
    return;
  }
  var queue = buildSyncQueue(cfg);
  var idx = 0;
  var retries = 0;
  syncInFlight = true;

  function sendNext() {
    if (idx >= queue.length) {
      syncInFlight = false;
      setPendingSync(false);
      console.log('Cadence sync complete (' + queue.length + ' messages)');
      return;
    }

    Pebble.sendAppMessage(
      queue[idx],
      function() {
        retries = 0;
        idx++;
        sendNext();
      },
      function(err) {
        console.log('sendAppMessage failed idx=' + idx + ' err=' + JSON.stringify(err));
        if (retries < 3) {
          retries++;
          setTimeout(sendNext, 250 * retries);
        } else {
          syncInFlight = false;
          setPendingSync(true);
          console.log('Cadence sync paused; will retry when watch connects');
        }
      }
    );
  }

  sendNext();
}

Pebble.addEventListener('ready', function() {
  console.log('Cadence PKJS ready');
  if (isPendingSync()) {
    sendConfigToWatch(loadConfig());
  }
});

Pebble.addEventListener('appmessage', function(e) {
  var payload = e && e.payload;
  if (!payload) {
    return;
  }
  var msgType = payload.MSG_TYPE;
  if (typeof msgType === 'undefined') {
    msgType = payload[keys.MSG_TYPE];
  }
  if (msgType === MSG_TYPE_WATCH_READY && isPendingSync()) {
    sendConfigToWatch(loadConfig());
  }
});

Pebble.addEventListener('showConfiguration', function() {
  var cfg = loadConfig();
  var watch = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
  var html = configPage.buildConfigHtml(cfg, !watch || watch.platform !== 'basalt');
  Pebble.openURL('data:text/html;charset=utf-8,' + encodeURIComponent(html));
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) {
    return;
  }
  try {
    var parsed = JSON.parse(decodeURIComponent(e.response));
    if (!parsed || !parsed.routines) {
      return;
    }
    saveConfig(parsed);
    setPendingSync(true);
    sendConfigToWatch(parsed);
  } catch (err) {
    console.log('Failed to parse configuration response: ' + err);
  }
});
