// The watch's own settings: kept here in the Pebble app, edited on the page page.js builds, and sent to the
// watch (keys as in src/c/main.c). The phone app sends the activities; the watch forwards them here.
var page = require('./page');

// Pre-alpha: a new build starts from the default settings, as old ones may not fit it.
var BUILD = require('./build');
if (localStorage.getItem('build') !== String(BUILD.stamp)) {
  localStorage.clear();
  localStorage.setItem('build', String(BUILD.stamp));
}

var SKI = 2;
// Each kind's buttons, as DEFAULT_BUTTONS in src/c/main.c: for the map screen, stats screen and paused, rows Back,
// Up, Select, Down of press, hold and double press, each an action as numbered in page.js's ACTION_NAMES.
var DEFAULT_BUTTONS = [
  [10, 0, 12, 7, 8, 0, 1, 3, 2, 6, 9, 0, 0, 0, 0, 7, 0, 0, 1, 3, 2, 6, 0, 0, 0, 0, 0, 0, 5, 0, 11, 0, 0, 4, 0, 0],
  [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 1, 3, 2, 6, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 4, 0, 0],
  [10, 0, 12, 7, 8, 0, 1, 3, 0, 6, 9, 0, 0, 0, 0, 7, 0, 0, 1, 3, 0, 6, 0, 0, 0, 0, 0, 0, 5, 0, 11, 0, 0, 4, 0, 0]
];
// Each screen a type (0 stats, 1 map, 2 heart rate), six stats as numbered in page.js's STAT_NAMES, then when it
// shows (0 always, 1 only with a route, 2 only without), as Screen in src/c/main.c. A route opens on its map.
// The summary is the stats shown after Stop. Kept by the base activity an activity comes from, else by kind.
var ALWAYS = 0, WITH_ROUTE = 1, WITHOUT_ROUTE = 2;
var RUN = {
  screens: [
    [1, 1, 2, 4, 6, 18, 0, WITH_ROUTE], [0, 2, 1, 4, 5, 6, 7, ALWAYS], [0, 25, 15, 31, 16, 32, 33, ALWAYS],
    [2, 2, 1, 38, 7, 0, 0, ALWAYS], [1, 1, 2, 4, 6, 18, 0, WITHOUT_ROUTE]
  ],
  summary: [1, 2, 3, 5, 11, 7, 8, 61]
};
var WORKOUT = { screens: [[2, 58, 60, 2, 7, 0, 0, ALWAYS], [0, 2, 6, 7, 8, 38, 18, ALWAYS]], summary: [2, 7, 8, 25, 58, 59, 61] };
var SKI_DEFAULTS = {
  screens: [[0, 20, 21, 28, 22, 24, 2, ALWAYS], [0, 46, 47, 48, 49, 50, 20, ALWAYS], [1, 28, 20, 21, 22, 18, 0, ALWAYS]],
  summary: [20, 21, 22, 23, 2, 7, 8]
};
var DEFAULTS = {
  RUN: RUN,
  WALK: RUN,
  HIKE: {
    screens: [
      [1, 1, 2, 44, 45, 18, 0, WITH_ROUTE], [0, 2, 1, 11, 10, 4, 6, ALWAYS], [2, 2, 1, 38, 7, 0, 0, ALWAYS],
      [1, 1, 2, 11, 10, 18, 0, WITHOUT_ROUTE]
    ],
    summary: [1, 2, 3, 11, 12, 5, 7, 8, 61]
  },
  BIKE: {
    screens: [
      [1, 28, 1, 2, 6, 18, 0, WITH_ROUTE], [0, 28, 1, 2, 11, 6, 29, ALWAYS], [1, 28, 1, 2, 6, 18, 0, WITHOUT_ROUTE],
      [0, 25, 15, 31, 30, 32, 43, ALWAYS]
    ],
    summary: [1, 2, 3, 29, 11, 43, 7, 8, 61]
  },
  WORKOUT: WORKOUT,
  SKI: SKI_DEFAULTS,
  SNOWBOARD: SKI_DEFAULTS
};
var KIND_DEFAULTS = [RUN, WORKOUT, SKI_DEFAULTS];

function load(key, fallback) {
  var value = localStorage.getItem(key);
  return value ? JSON.parse(value) : fallback;
}

function config() {
  return load('config', {
    backlight: false, overlay: 2, forwardsUp: false, offRoute: false, doubleMs: 300, stopHoldMs: 2000, buttons: DEFAULT_BUTTONS,
    updateCheck: true, activities: {}
  });
}

// The phone's activities as the watch last forwarded them: [{ name, kind, base, from }].
function activities() {
  return load('activities', []);
}

// An activity's settings, by its name; until set, its base's defaults, listed in the picker unless it's skiing,
// which is seasonal. Its buttons are its own, or else null for its kind's.
function settingsOf(c, a) {
  if (c.activities[a.name]) return c.activities[a.name];
  var d = DEFAULTS[a.base] || KIND_DEFAULTS[a.kind];
  return { shown: a.kind !== SKI, screens: JSON.parse(JSON.stringify(d.screens)), summary: d.summary.slice(), buttons: null };
}

// A copy made on the phone takes the watch settings its original has, once.
function copySettings(c) {
  var changed = false;
  activities().forEach(function (a) {
    var from = c.activities[a.from];
    if (!a.from || c.activities[a.name] || !from) return;
    c.activities[a.name] = JSON.parse(JSON.stringify(from));
    changed = true;
  });
  if (changed) localStorage.setItem('config', JSON.stringify(c));
}

// The watch takes one message at a time.
var queue = [];
function send(message) {
  queue.push(message);
  if (queue.length === 1) sendNext();
}
function sendNext() {
  if (!queue.length) return;
  var done = function () { queue.shift(); sendNext(); };
  Pebble.sendAppMessage(queue[0], done, function (e) { console.log('not sent: ' + JSON.stringify(e)); done(); });
}

function sendOptions(c) {
  send({ 141: c.backlight ? 1 : 0, 143: c.overlay, 151: c.forwardsUp ? 1 : 0, 157: c.offRoute ? 1 : 0, 171: c.doubleMs, 160: c.stopHoldMs });
}

function sendShown(c) {
  send({ 159: activities().map(function (a) { return settingsOf(c, a).shown ? 1 : 0; }) });
}

function sendScreens(c, name) {
  var a = activities().filter(function (x) { return x.name === name; })[0];
  if (!a) return;
  var s = settingsOf(c, a);
  send({ 152: [].concat.apply([], s.screens), 170: s.buttons || c.buttons[a.kind], 199: s.summary, 158: name });
}

// Activity records: each the name in UTF-8, NUL, the kind, the Pebble color, the base, NUL, and what it was copied from, NUL.
function parseActivities(bytes) {
  var out = [];
  var i = 0;
  function text() {
    var end = bytes.indexOf(0, i);
    var t = decodeURIComponent(escape(String.fromCharCode.apply(null, bytes.slice(i, end))));
    i = end + 1;
    return t;
  }
  while (i < bytes.length) {
    var name = text();
    var kind = bytes[i++];
    i++;  // the color, for the watch's list
    out.push({ name: name, kind: kind, base: text(), from: text() });
  }
  return out;
}

Pebble.addEventListener('ready', function () {
  sendOptions(config());
  send({ 156: 1 });
});

Pebble.addEventListener('appmessage', function (e) {
  var p = e.payload;
  if (p[23]) {
    localStorage.setItem('activities', JSON.stringify(parseActivities(p[23])));
    copySettings(config());
    sendShown(config());
  }
  if (p[22]) {
    localStorage.setItem('current', p[22]);
    sendScreens(config(), p[22]);
  }
});

// Whether a release-x.y.z tag is newer than this build's version.
function newer(tag, version) {
  var a = tag.replace('release-', '').split('.').map(Number);
  var b = version.split('.').map(Number);
  for (var i = 0; i < 3; i++) if (a[i] !== b[i]) return a[i] > b[i];
  return false;
}

// What the settings page says about updates, from GitHub's newest release: a link to its .pbw when it is newer.
function checkUpdate(done) {
  var req = new XMLHttpRequest();
  req.onload = function () {
    if (req.status !== 200) return done({ text: "Couldn't check for updates: GitHub answered " + req.status });
    var tag = JSON.parse(req.responseText).tag_name;
    if (!newer(tag, BUILD.version)) return done({ text: 'Version ' + BUILD.version + ', up to date' });
    done({ text: 'Update available: ' + tag + ' (installed ' + BUILD.version + ')',
      url: 'https://github.com/seandheath/getafterit-pebble/releases/download/' + tag + '/getafterit-' + tag + '.pbw' });
  };
  req.onerror = function () { done({ text: "Couldn't check for updates: no connection to GitHub" }); };
  req.open('GET', 'https://api.github.com/repos/seandheath/getafterit-pebble/releases/latest');
  req.send();
}

Pebble.addEventListener('showConfiguration', function () {
  var c = config();
  var acts = activities().map(function (a) {
    var s = settingsOf(c, a);
    return { name: a.name, kind: a.kind, shown: s.shown, screens: s.screens, summary: s.summary, buttons: s.buttons };
  });
  var check = c.updateCheck ? checkUpdate : function (done) { done({ text: 'Version ' + BUILD.version }); };
  check(function (update) {
    Pebble.openURL('data:text/html;charset=utf-8,' + encodeURIComponent(page(c, acts, update)));
  });
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e.response) return;
  var c = JSON.parse(decodeURIComponent(e.response));
  localStorage.setItem('config', JSON.stringify(c));
  sendOptions(c);
  sendShown(c);
  var current = localStorage.getItem('current');
  if (current) sendScreens(c, current);
});
