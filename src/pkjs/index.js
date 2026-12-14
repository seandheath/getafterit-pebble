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
var DEFAULT_SCREENS = [[1, 1, 2, 4, 6, 18, 0], [1, 10, 11, 3, 5, 18, 0], [0, 1, 2, 4, 5, 6, 7]];
// Each a type (0 stats, 1 map, 2 heart rate) then six stats, as Screen in src/c/main.c.
var WORKOUT_SCREENS = [[2, 0, 0, 7, 8, 0, 0], [0, 2, 6, 7, 8, 38, 18]];
var SKI_SCREENS = [[1, 28, 20, 21, 22, 18, 0], [1, 10, 23, 2, 24, 18, 0], [0, 28, 22, 20, 21, 23, 6]];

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

// The phone's activities as the watch last forwarded them: [{ name, kind }].
function activities() {
  return load('activities', []);
}

// An activity's settings, by its name; until set, listed with screens for its kind, except ski, which is seasonal.
// Its buttons are its own, or else null for its kind's.
function settingsOf(c, a) {
  return c.activities[a.name] ||
    { shown: a.kind !== SKI, screens: [DEFAULT_SCREENS, WORKOUT_SCREENS, SKI_SCREENS][a.kind], buttons: null };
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
  send({ 152: [].concat.apply([], s.screens), 170: s.buttons || c.buttons[a.kind], 158: name });
}

// Activity records: each the name in UTF-8, NUL, then the kind.
function parseActivities(bytes) {
  var out = [];
  for (var i = 0; i < bytes.length;) {
    var end = bytes.indexOf(0, i);
    var name = decodeURIComponent(escape(String.fromCharCode.apply(null, bytes.slice(i, end))));
    out.push({ name: name, kind: bytes[end + 1] });
    i = end + 2;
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
    return { name: a.name, kind: a.kind, shown: s.shown, screens: s.screens, buttons: s.buttons };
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
