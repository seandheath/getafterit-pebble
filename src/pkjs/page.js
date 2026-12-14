// The settings page the Pebble app shows: the watch's options, then each activity's place in the picker and its
// screens. Saving returns the settings as JSON in the same shape index.js keeps them.

// Order matches the Stat enum in src/c/main.c.
var STAT_NAMES = [
  'None', 'Distance', 'Elapsed time', 'Moving time', 'Current pace', 'Average pace',
  'Heart rate', 'Average HR', 'Max HR', 'HR zone', 'Elevation', 'Elevation gain',
  'Elevation loss', 'Distance to go', 'ETA', 'Lap time', 'Lap pace', 'Cadence',
  'Clock', 'Battery', 'Ski runs', 'Vertical', 'Top speed', 'Downhill distance', 'Lift or run',
  'Lap number', 'Lap to go', 'Lap ETA', 'Current speed', 'Average speed', 'Lap speed',
  'Lap distance', 'Last lap time', 'Last lap pace', 'This mile or km: time', 'This mile or km: pace',
  'Last mile or km: time', 'Last mile or km: pace', 'Time in this HR zone', 'Time in zone 2 and above',
  'Time in zone 3 and above', 'Time in zone 4 and above', 'Time in zone 5', 'Max speed', 'Climb to go',
  'Daylight left', 'Last run: vertical', 'Last run: time', 'Last run: top speed', 'Last run: average speed',
  'Last run: distance', 'Longest run', 'Tallest run', 'Peak altitude', 'Average vertical per run', 'Time on runs',
  'Time on lifts', 'Above base', 'Round', 'Work time'
];
// Order matches the Action enum in src/c/main.c.
var ACTION_NAMES = [
  'Nothing', 'Bookmark', 'Lap', 'Pause', 'Resume', 'Stop and save', 'Next screen', 'Previous screen', 'Zoom in',
  'Zoom out', 'Recentre the map', 'Map north or forwards up', 'Lock the map against touch', 'Backlight on or off'
];
var OVERLAY_NAMES = ['Map only', 'Bottom bar (2 fields)', 'Corners and top centre (5 fields)'];
var MAP_FIELDS = ['Top left', 'Top right', 'Bottom left', 'Bottom right', 'Top centre'];

// Runs in the page: [data] is { config, activities }, each activity { name, kind, shown, screens }.
function script(data, stats, overlays, mapFields, actions) {
  var acts = data.activities;
  var c = data.config;
  function select(options, value, onchange) {
    return '<select onchange="' + onchange + '">' + options.map(function (o, i) {
      return '<option value="' + i + '"' + (i === value ? ' selected' : '') + '>' + o + '</option>';
    }).join('') + '</select>';
  }
  function check(label, on, onchange) {
    return '<label class="row"><span>' + label + '</span><input type="checkbox"' + (on ? ' checked' : '') +
      ' onchange="' + onchange + '"></label>';
  }
  // Which sections are open, by key, so a redraw keeps them as they were.
  var opened = {};
  window.opened = opened;
  function fold(key, title, body, cls) {
    return '<details' + (cls ? ' class="' + cls + '"' : '') + (opened[key] ? ' open' : '') +
      ' ontoggle="opened[\'' + key + '\']=this.open"><summary>' + title + '</summary>' + body + '</details>';
  }
  function slot(a, i, k, label) {
    return '<label class="row"><span>' + label + '</span>' +
      select(stats, acts[a].screens[i][k], 'setSlot(' + a + ',' + i + ',' + k + ',this.value)') + '</label>';
  }
  // A heart rate screen's rows of two: on when either stat is set.
  function hrRows(a, i) {
    var s = acts[a].screens[i];
    return [['Top row', 1], ['Bottom row', 3]].map(function (row) {
      var k = row[1];
      var on = !!(s[k] || s[k + 1]);
      return check(row[0], on, 'setRow(' + a + ',' + i + ',' + k + ',this.checked)') +
        (on ? slot(a, i, k, 'Left') + slot(a, i, k + 1, 'Right') : '');
    }).join('');
  }
  function screen(a, i) {
    var s = acts[a].screens[i];
    var fields = s[0] === 1 ? mapFields : [1, 2, 3, 4, 5, 6].map(function (n) { return 'Field ' + n; });
    var n = acts[a].screens.length;
    return '<div class="screen"><div class="head">Screen ' + (i + 1) + ' · ' + SCREEN_TYPES[s[0]] +
      '<span><button ' + (i ? '' : 'disabled ') + 'onclick="move(' + a + ',' + i + ',-1)">Up</button>' +
      '<button ' + (i < n - 1 ? '' : 'disabled ') + 'onclick="move(' + a + ',' + i + ',1)">Down</button>' +
      '<button ' + (n > 1 ? '' : 'disabled ') + 'onclick="removeScreen(' + a + ',' + i + ')">Remove</button></span></div>' +
      (s[0] === 2 ? hrRows(a, i) : fields.map(function (f, k) { return slot(a, i, k + 1, f); }).join('')) + '</div>';
  }
  var SCREEN_TYPES = ['stats', 'map', 'heart rate'];
  var KINDS = ['GPS activities', 'Workouts', 'Skiing'];
  var PLACES = ['Map screen', 'Stats and heart rate screens', 'Paused'];
  var BUTTONS = ['Back', 'Up', 'Select', 'Down'];
  var DOUBLE_MS = [200, 250, 300, 400, 500];
  // The layout at [ref] (an expression for its array), for the map screen unless a workout's, stats and paused.
  function buttons(ref, layout, kind) {
    return '<div class="screen"><div class="row cols"><span></span><span>Press</span><span>Hold</span><span>Double</span></div>' +
      PLACES.map(function (place, p) {
        if (p === 0 && kind === 1) return '';
        return '<div class="head">' + place + '</div>' +
          BUTTONS.map(function (b, i) {
            return '<div class="row buttons"><span>' + b + '</span>' + [0, 1, 2].map(function (g) {
              var at = (p * 4 + i) * 3 + g;
              return select(actions, layout[at], ref + '[' + at + ']=+this.value');
            }).join('') + '</div>';
          }).join('');
      }).join('') + '</div>';
  }
  function render() {
    var html = '<h2>Watch</h2>' +
      check('Keep the backlight on', c.backlight, 'c.backlight=this.checked') +
      '<label class="row"><span>Fields on the map</span>' + select(overlays, c.overlay, 'c.overlay=+this.value;render()') + '</label>' +
      check('Map forwards up', c.forwardsUp, 'c.forwardsUp=this.checked') +
      check('Vibrate when off the route', c.offRoute, 'c.offRoute=this.checked') +
      '<label class="row"><span>Double press within</span>' +
      select(DOUBLE_MS.map(function (ms) { return ms + ' ms'; }), DOUBLE_MS.indexOf(c.doubleMs),
        'c.doubleMs=' + JSON.stringify(DOUBLE_MS) + '[this.value]') + '</label>' +
      '<label class="row"><span>Hold to stop</span><span><input type="number" inputmode="numeric" min="100" max="10000" ' +
        'style="width:6em" value="' + c.stopHoldMs + '" onchange="c.stopHoldMs=+this.value"> ms</span></label>' +
      check('Check GitHub for updates', c.updateCheck, 'c.updateCheck=this.checked') +
      '<h2>Buttons</h2><p>What each button does during an activity, for each kind of activity; an activity can have ' +
      'its own. The activity list and the summary keep theirs.</p>' +
      KINDS.map(function (k, kind) {
        return fold('k' + kind, k, buttons('c.buttons[' + kind + ']', c.buttons[kind], kind));
      }).join('');
    if (!acts.length) html += '<p>Open Get After It on the watch with the phone app running to list your activities.</p>';
    if (acts.length) html += '<h2>Activities</h2>';
    acts.forEach(function (act, a) {
      var body = check('In the picker', act.shown, 'acts[' + a + '].shown=this.checked') +
        check('Its own buttons', !!act.buttons, 'ownButtons(' + a + ',this.checked)');
      if (act.buttons) body += fold('b' + a, 'Buttons', buttons('acts[' + a + '].buttons', act.buttons, act.kind));
      act.screens.forEach(function (s, i) { body += screen(a, i); });
      // A workout has no track to map.
      body += '<div class="add">' + (act.kind === 1 ? '' : '<button onclick="addScreen(' + a + ',1)">Add map screen</button>') +
        '<button onclick="addScreen(' + a + ',0)">Add stats screen</button>' +
        '<button onclick="addScreen(' + a + ',2)">Add heart rate screen</button></div>';
      html += fold('a' + a, act.name, body, 'act');
    });
    document.getElementById('body').innerHTML = html;
  }
  window.c = c;
  window.acts = acts;
  window.render = render;
  window.setSlot = function (a, i, k, v) { acts[a].screens[i][k] = +v; };
  window.move = function (a, i, step) {
    var s = acts[a].screens;
    s.splice(i + step, 0, s.splice(i, 1)[0]);
    render();
  };
  window.removeScreen = function (a, i) { acts[a].screens.splice(i, 1); render(); };
  // A heart rate screen starts with its bottom row: average and max HR.
  window.addScreen = function (a, type) { acts[a].screens.push(type === 2 ? [2, 0, 0, 7, 8, 0, 0] : [type, 0, 0, 0, 0, 0, 0]); render(); };
  // A row turned on starts as its default: zone times on top, average and max HR below.
  window.setRow = function (a, i, k, on) {
    var s = acts[a].screens[i];
    s[k] = on ? (k === 1 ? 38 : 7) : 0;
    s[k + 1] = on ? (k === 1 ? 40 : 8) : 0;
    render();
  };
  window.ownButtons = function (a, own) {
    acts[a].buttons = own ? c.buttons[acts[a].kind].slice() : null;
    render();
  };
  // Why [act]'s buttons leave it without a way to pause on a screen it shows, or to resume or stop; null if they don't.
  function stuck(act) {
    var b = act.buttons || c.buttons[act.kind];
    function offers(place, action) { return b.slice(place * 12, place * 12 + 12).indexOf(action) >= 0; }
    var map = act.screens.some(function (s) { return s[0] === 1; });
    var stats = act.screens.some(function (s) { return s[0] !== 1; });
    if (map && !offers(0, 3)) return 'nothing pauses on the map screen';
    if (stats && !offers(1, 3)) return 'nothing pauses on the stats screen';
    if (!offers(2, 4)) return 'nothing resumes while paused';
    if (!offers(2, 5)) return 'nothing stops while paused';
    return null;
  }
  window.save = function () {
    // The watch takes 100 to 10000 ms.
    if (!(c.stopHoldMs % 1 === 0 && c.stopHoldMs >= 100 && c.stopHoldMs <= 10000)) {
      alert('Hold to stop: a whole number of ms from 100 to 10000.');
      return;
    }
    for (var i = 0; i < acts.length; i++) {
      var why = stuck(acts[i]);
      if (why) {
        alert(acts[i].name + ': ' + why + '.');
        return;
      }
    }
    c.activities = {};
    acts.forEach(function (a) { c.activities[a.name] = { shown: a.shown, screens: a.screens, buttons: a.buttons }; });
    location.href = 'pebblejs://close#' + encodeURIComponent(JSON.stringify(c));
  };
  render();
}

function escapeHtml(s) {
  return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
}

// update: { text, url } from index.js's update check; url only when a newer release has a .pbw to install.
module.exports = function (config, activities, update) {
  var notice = escapeHtml(update.text);
  if (update.url) notice = '<a href="' + escapeHtml(update.url) + '">' + notice + '</a>';
  var data = JSON.stringify({ config: config, activities: activities });
  return '<!DOCTYPE html><html><head><meta charset="utf-8">' +
    '<meta name="viewport" content="width=device-width,initial-scale=1"><title>Get After It</title><style>' +
    'body{font-family:sans-serif;margin:0;padding:0 16px 96px;background:#f4f4f4}h2{margin:24px 0 8px}' +
    '.row{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:8px 0}' +
    '.screen{background:#fff;border-radius:8px;padding:8px 12px;margin:8px 0}.head{display:flex;justify-content:space-between;font-weight:bold}' +
    'select{max-width:60%}button{margin-left:4px}.add button{margin:4px 8px 4px 0}' +
    '.buttons select{width:27%}.cols span{width:27%;text-align:center;font-weight:bold}.buttons span,.cols span:first-child{width:56px}' +
    'details{margin:8px 0}summary{padding:8px 0;font-weight:bold}.act>summary{font-size:1.2em}' +
    '.update{padding:12px 0;margin:0}' +
    '#save{position:fixed;left:16px;right:16px;bottom:16px;padding:14px;font-size:18px;background:#2e7d32;color:#fff;border:0;border-radius:8px}' +
    '</style></head><body><p class="update">' + notice + '</p><div id="body"></div><button id="save" onclick="save()">Save</button><script>(' +
    script.toString() + ')(' + data + ',' + JSON.stringify(STAT_NAMES) + ',' + JSON.stringify(OVERLAY_NAMES) + ',' +
    JSON.stringify(MAP_FIELDS) + ',' + JSON.stringify(ACTION_NAMES) + ')</script></body></html>';
};
