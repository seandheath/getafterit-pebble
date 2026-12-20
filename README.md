<p align="center"><img src="resources/images/menu_icon.svg" width="120" alt="Get After It logo: a goat"></p>

<h1 align="center">Get After It for Pebble</h1>

> [!WARNING]
> Get After It is in alpha. Expect bugs and changes from one release to the next.

The Pebble Time 2 watch app for [Get After It](https://github.com/seandheath/getafterit), an open
source run, hike, ski and workout tracker for Android. The phone records the activity; the watch
starts, pauses and stops it, shows its stats and draws a live map that the phone renders.

<p align="center">
  <img src="docs/screenshots/watch-map.png" width="240" alt="The watch following a route around the Central Park Reservoir">
</p>

## Requirements

- Pebble Time 2.
- An Android phone with the Core Devices Pebble app, paired with the watch, and
  [Get After It](https://github.com/seandheath/getafterit) installed, with **Settings → Pebble** turned on.

The watch app needs the phone app: without it the watch shows "Phone app needed". When one of the two
is too old for the other, the watch says which to update.

## Installing

1. From the [latest release](../../releases/latest), download the `.pbw` on your phone.
2. Open it and choose the Pebble app. The Pebble app installs it on the watch, where it appears in
   the app list as **Get After It**.

The settings page shows the installed version and, unless **Check GitHub for updates** is off, a link to a newer
release. Tapping it asks to open the phone's browser, which downloads the `.pbw`; open the download and
choose the Pebble app to install it.

Activities are set in the phone app; their watch screens and buttons, and the watch's other settings, on the
watch app's settings page in the Pebble app. Besides the activity so far, a screen can show lap and split
stats, time in heart rate zones, max speed, climb left on the route, daylight left and the ski day's runs,
lifts and altitude.

## Using it

- The app opens on the list of activities, each with its color from the phone and what it records: **GPS**
  or **HR** (heart rate). **Up / Down** choose, **Select** picks; a picked name too long for its row scrolls.
- **Hold Select** to start, with or without the phone in reach. Before starting, **Back** returns to the list.
  You can also start from the phone. **Get ready** on the phone opens the watch on that activity with its
  workout timer, so you can walk away with the watch and start there.

<table><tr><td align="center" valign="top"><img src="docs/screenshots/watch-picker.png" width="200" alt="The watch's activity list"><br><sub>The watch's activity list</sub></td></tr></table>

During an activity, until you change them (see below):

- **Up / Down** switch screens.
- **Select** bookmarks the moment; **double press Select** starts a new lap.
- **Hold Up / Down** zooms the map; **drag** the map to look around and **Back** returns to your position.
  The map starts locked against touch; **double press Back** to unlock it, and again to relock.
- **Hold Select** pauses. While paused, **hold Up for 2 seconds** to stop and save, or press **Down** to resume.
  On activities with a map screen, **Select** while paused switches the map between north up and forwards up.

On the settings page, **Buttons** sets what a press, hold or double press of each button does on the map
screen, the stats and heart rate screens and while paused, for GPS activities, workouts and skiing; an activity can have
its own. The paused screen shows what its buttons do. A layout needs a way to pause on each kind of
screen the activity shows, and to resume and stop while paused. A held Stop takes the **Hold to stop**
time; a pressed one asks you to press the same button again. **Double press within** sets how
quickly the second press must follow. The activity list and the summary keep their buttons.

Each activity's screens are map, stats or heart rate screens, added and ordered on the settings page;
a workout starts with a heart rate screen and a stats screen, and has no map. A GPS activity's screen can show
always, only while following a route or only without one: out of the box a route opens on its map, and without one
the stats come first and the map last. The heart rate screen shows your heart rate
on its zone arc with the time inside it, and can have a row of two stats above and below; the arc
shrinks to fit. The summary after Stop lists the stats set for it on the same page.

The phone's own activities start with their watch screens and summary, and one copied on the phone starts
with the watch settings of the activity it was copied from.

With a workout timer set on the phone, the heart rate screen shows the phase and the time left in it in
place of the time; the Round, Round time and Work time stats show the round (the rounds left, for a round countdown), the time into it and the work so far; without a timer they stay empty. A new round of work buzzes long, rest buzzes twice and the end three
times. Lap ends a round counter's or countdown's round, or a round window's work.

<table><tr><td align="center" valign="top"><img src="docs/screenshots/watch-map.png" width="200" alt="Map screen: the route in magenta, your trail in blue"><br><sub>Map screen: the route in magenta, your trail in blue</sub></td><td align="center" valign="top"><img src="docs/screenshots/watch-stats.png" width="200" alt="Stats screen of a map activity"><br><sub>Stats screen of a map activity</sub></td><td align="center" valign="top"><img src="docs/screenshots/watch-workout.png" width="200" alt="Workout: heart rate on its zone arc"><br><sub>Workout: heart rate on its zone arc</sub></td><td align="center" valign="top"><img src="docs/screenshots/watch-ski.png" width="200" alt="The watch on a ski day: speed, top speed, runs, vertical and downhill distance"><br><sub>The watch on the slopes</sub></td></tr></table>

The phone holds the recording, and starting needs it. Once started, the watch carries on without it:
laps, bookmarks, pauses and resumes it can't send are kept with their times, the workout timer runs on
the watch, and when they reconnect the phone places each at the moment it was pressed. Stopping asks
first; confirmed, the watch stops, and the phone, which records on meanwhile, stops at that moment once
they reconnect. While apart, or with the watch app closed (a background worker takes over), the watch
keeps heart rate and fills the phone's gaps with it when they reconnect.

## Development

Everything builds inside a Nix dev shell (`flake.nix`) that provides the Pebble tool. You need:

- x86_64 Linux with [Nix](https://nixos.org/download/) and flakes enabled
  (`experimental-features = nix-command flakes` in `~/.config/nix/nix.conf`).
- On Ubuntu 23.10 or later, unprivileged user namespaces allowed, which the Pebble tool's sandbox
  needs: `sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0`.

```sh
make build       # build/*.pbw; the first build installs the pinned Pebble SDK and the Pebble tool
make emu         # run it in the Pebble emulator (emery)
make install     # install on the watch through the Pebble app's developer connection (adb)
```

Entering the dev shell turns on `.githooks/pre-commit`, which runs Betterleaks on staged changes and
blocks a commit that contains a secret.

The phone and watch talk over AppMessage with numeric keys defined in `src/c/main.c` and the phone
app's `Keys.kt`. Both send their protocol version, `major.minor`: the apps work together when the
majors match, and a minor version only adds keys, which the other side ignores.

`make publish` uploads it to the Pebble appstore, after a one-time
`nix develop --command pebble-env pebble login`; add release notes with `NOTES="..."`. The listing's
description, icons and screenshots come from `store/` and apply only when the listing is first
created.

## License

[GPL-3.0](LICENSE).
