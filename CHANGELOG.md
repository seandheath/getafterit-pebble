# Changelog

## release-0.4.13 (2026-12-31)

- Fix holding Select (and Up/Down on the map) firing the single-press action on button down before the hold triggers
- Mark long-press Back as reserved ("Back", non-selectable) in watch settings since PebbleOS reserves it to exit the app, and reject Back-hold bindings on the watch
- Move default Lap to double-press Back and map touch lock/unlock to double-press Select

## release-0.4.12 (2026-12-28)

- Keep a stopped workout summary and its heart rate totals intact when reconnecting while the phone is still recording
- Queue unheard stops when a live stop fails or the watch app exits before acknowledgement, and avoid racing bare stop commands ahead of queued workouts
- Fall back to keeping lap and bookmark presses on synchronous send failures
- Change default Lap / next round button from double-press Select to hold Back

## release-0.4.11 (2026-12-27)

- Wrist heart rate now reads the live per-sample sensor value instead of Pebble's 1-minute filtered average, so workout heart rate graphs show continuous readings

## release-0.4.10 (2026-12-20)

- New screenshots: the activity list with its colours and GPS and HR logos, and the appstore images to match.
- README: the coloured list and the update link that opens the browser.

## release-0.4.9 (2026-12-20)

- The settings page's update link now opens in the phone's browser, which downloads the new version; open the download to install it with the Pebble app

## release-0.4.8 (2026-12-20)

- The activity list shows each activity's colour: a bar beside each, the picked one filled with it
- Each activity says what it records: GPS with a map pin, HR with a heart
- A picked activity whose name is too long for its row scrolls
- Stopping while the phone is out of reach asks with Resume over Stop, and says the phone stops at that time when they reconnect
- Update the phone app to 0.3.13 with it: the phone now sends the activities' colours

## release-0.4.6 (2026-12-14)

- Hold to stop is set on the watch's settings page, as a number of ms (needs phone app release-0.3.11)
- Release builds are made locally

## release-0.4.5 (2026-12-14)

- Settings page: shows the installed version and links a newer release's .pbw; Check GitHub for updates turns it off

## release-0.4.4 (2026-12-14)

- Faster release builds: the Nix store, the Pebble SDK and the pebble-tool environment are cached between runs

## release-0.4.3 (2026-12-14)

- Heart rate screen for any activity, with optional rows of stats above and below; workouts start with a heart rate screen and a stats screen
- Workout timer on the watch: phase, time left, round and work time, with a buzz at each phase; Round shows the rounds left in a countdown and counts laps without a timer
- Programmable buttons: press, hold and double press on each screen, per activity type or per activity
- Laps and splits from the phone
- Activity settings fold under each activity on the settings page
- Average pace and speed use moving time
- A rejected screen setting shows its error on the watch

## release-0.4.1 (2026-12-10)

- Version 0.4.1

## release-0.4.0 (2026-12-10)

- Released version 0.4.0 of the watch app.
- Updated the phone/watch message protocol to 1.0, so each message includes a version, mismatched versions clearly say which app needs updating, and unsupported keys are ignored.
- Made the phone authoritative for pause behavior: pause state is controlled by the phone, and the watch only sends pause when the user toggles it on the watch.
- Added backup and restore from a user-selected folder for activities, routes, settings, and optionally maps; protected mode archives files that would be replaced and compares content before replacement.
- Added ski trail map support, allowing any number of maps of any size to be imported, streamed, and managed like routes.
- Improved settings clarity with one-line descriptions, consistent status colours, and clearer separation between actionable rows and text-only rows.
- Reduced watch storage usage by storing only activity names and types on the watch; activity screens are loaded from the phone, so there is no longer a fixed watch-side screen cap.
- Added phone-authoritative recording control: start, pause, resume and bookmark are refused while the phone is unreachable, and stop is confirmed by the phone after it reconnects.
- Added background heart-rate sampling every 5 seconds on the watch, including while the app is closed, with missing samples synced to the phone after reconnection.
- Allowed workout recordings to include points without positions, enabling workouts to be recorded without location data.
- Updated documentation screenshots for the revised Start screen and the new phone-sourced watch activity screens.
