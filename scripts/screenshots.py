"""README screenshots of the watch app, and the appstore listing's in store/, retaken from scratch:
`make screenshots`, or only some with `make screenshots SHOTS="watch-map watch-stats"` (the names in WATCH,
without .png). To try other screens,
give an activity's (the numbers ACTIVITIES has, eight a screen) and a folder to write to instead of docs/screenshots:
`make screenshots SHOTS=watch-workout SCREENS="Workout=2,38,40,7,8,0,0,0" OUT=/tmp/shots`.

Plays the phone's side of the AppMessage protocol to the emery emulator: runs around the Central Park
Reservoir, a workout and a ski day. Map, elevation and tile downloads are cached in
~/.cache/getafterit-screenshots. Runs under pebble-env, whose venv has libpebble2 and Pillow.
"""
import io, json, math, os, subprocess, sys, time, urllib.error, urllib.parse, urllib.request, uuid

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs", "screenshots")
OUT = DOCS
CACHE = os.path.expanduser("~/.cache/getafterit-screenshots")
WATCH = ["watch-picker", "watch-map", "watch-stats", "watch-workout", "watch-ski"]
CHOSEN = set(WATCH)  # main narrows it to the names asked for


def wanted(*names):
    return any(n.removesuffix(".png") in CHOSEN for n in names)
USER_AGENT = "GetAfterIt/0.1 (Pebble watch activity tracker)"

os.makedirs(CACHE, exist_ok=True)


# ---- Data ----

def dist(a, b):
    return math.hypot((a[0] - b[0]) * 111195, (a[1] - b[1]) * 111195 * math.cos(math.radians(a[0])))


def fetch(url, data=None):
    req = urllib.request.Request(url, data=data, headers={"User-Agent": USER_AGENT})
    while True:
        try:
            return urllib.request.urlopen(req).read()
        except urllib.error.HTTPError as e:
            if e.code not in (429, 502, 503, 504):
                raise RuntimeError(f"{url}: {e}") from e
            time.sleep(20)  # Open-Meteo's per-minute limit, Overpass under load


def cached(name, get):
    path = os.path.join(CACHE, name)
    if not os.path.exists(path):
        data = get()
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "wb").write(data)
    return open(path, "rb").read()


def overpass(name, query):
    q = urllib.parse.urlencode({"data": "[out:json][timeout:60];" + query}).encode()
    return json.loads(cached(name, lambda: fetch("https://overpass-api.de/api/interpreter", q)))["elements"]


ELE_FILE = os.path.join(CACHE, "ele.json")
ele = {tuple(map(float, k.split(","))): v for k, v in json.load(open(ELE_FILE)).items()} if os.path.exists(ELE_FILE) else {}


def elevations(points):
    todo = [p for p in points if p not in ele]
    for i in range(0, len(todo), 100):
        chunk = todo[i:i + 100]
        q = urllib.parse.urlencode({"latitude": ",".join(f"{p[0]:.6f}" for p in chunk),
                                    "longitude": ",".join(f"{p[1]:.6f}" for p in chunk)})
        ele.update(zip(chunk, json.loads(fetch("https://api.open-meteo.com/v1/elevation?" + q))["elevation"]))
        json.dump({f"{p[0]},{p[1]}": v for p, v in ele.items()}, open(ELE_FILE, "w"))
        time.sleep(2)




class Reservoir:
    """The reservoir running track, counterclockwise from its south end."""

    def __init__(self):
        way = next(w for w in overpass("reservoir.json", 'way["name"~"Reservoir Running Track"](40.778,-73.968,40.792,-73.954);out geom;'))
        loop = [(g["lat"], g["lon"]) for g in way["geometry"]][:-1]
        south = min(range(len(loop)), key=lambda i: loop[i][0])
        loop = loop[south:] + loop[:south]
        if sum((b[1] - a[1]) * (b[0] + a[0]) for a, b in zip(loop, loop[1:] + loop[:1])) > 0:
            loop = [loop[0]] + loop[:0:-1]  # shoelace sum > 0: clockwise
        elevations(loop)
        self.route = loop + [loop[0]]
        self.legs = [dist(a, b) for a, b in zip(self.route, self.route[1:])]
        self.length = sum(self.legs)

    def where(self, s):
        s %= self.length
        for (a, b), leg in zip(zip(self.route, self.route[1:]), self.legs):
            if s <= leg:
                f = s / leg
                return a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f, ele[a] + (ele[b] - ele[a]) * f
            s -= leg


# ---- Watch ----

APP = uuid.UUID("622e9f96-77f2-4786-aa7d-389cf4852561")
W, H = 200, 228
BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]


def world(lat, lon, z):
    size = 256 * 2 ** z
    s = math.sin(math.radians(lat))
    return (lon + 180) / 360 * size, (0.5 - math.log((1 + s) / (1 - s)) / (4 * math.pi)) * size


def watch_map(center, lines, z=16):
    """The north-up 16-colour image and its palette the phone sends: toPalette16 in pebble/WatchMap.kt."""
    cx, cy = world(*center, z)
    x0, y0 = int(cx - W / 2), int(cy - H / 2)
    img = Image.new("RGB", (W, H))
    for tx in range(x0 // 256, (x0 + W) // 256 + 1):
        for ty in range(y0 // 256, (y0 + H) // 256 + 1):
            png = cached(f"tiles/{z}/{tx}/{ty}.png", lambda: fetch(f"https://tile.openstreetmap.org/{z}/{tx}/{ty}.png"))
            img.paste(Image.open(io.BytesIO(png)).convert("RGB"), (tx * 256 - x0, ty * 256 - y0))
    px = img.load()
    for points, rgb in lines:
        screen = [(wx - x0, wy - y0) for wx, wy in (world(lat, lon, z) for lat, lon in points)]
        for (au, av), (bu, bv) in zip(screen, screen[1:]):
            steps = max(1, math.ceil(max(abs(bu - au), abs(bv - av)) * 2))
            for s in range(steps + 1):
                cu, cv = round(au + (bu - au) * s / steps), round(av + (bv - av) * s / steps)
                for y in range(cv - 1, cv + 2):
                    for x in range(cu - 1, cu + 2):
                        if 0 <= x < W and 0 <= y < H:
                            px[x, y] = rgb
    def gcolor8(rgb):
        c = 0xC0
        for ch, value in enumerate(rgb):
            c |= min(3, max(0, round(value / 85))) << (4 - ch * 2)
        return c

    counts = [0] * 256
    for y in range(H):
        for x in range(W):
            counts[gcolor8(px[x, y])] += 1
    palette = sorted(range(256), key=lambda c: -counts[c])[:16]
    levels = [[(c >> (4 - ch * 2) & 3) * 85 for ch in range(3)] for c in palette]
    out = bytearray(W * H // 2)
    for y in range(H):
        for x in range(W):
            offset = int((BAYER[(y & 3) * 4 + (x & 3)] / 16 - 0.5) * 85)
            want = [v + offset for v in px[x, y]]
            index = min(range(16), key=lambda i: sum((l - w) ** 2 for l, w in zip(levels[i], want)))
            out[(y * W + x) // 2] |= index << (4 if x % 2 == 0 else 0)
    marker = world(*lines[-1][0][-1], z)
    return bytes(palette), bytes(out), (round(marker[0] - x0), round(marker[1] - y0))


# The phone app's starter activities, as Settings.toWatch sends them: name and kind (0 GPS, 1 workout,
# 2 ski); each one's screens as the config page sends them (src/pkjs/index.js's DEFAULTS), a type byte (0 stats,
# 1 map, 2 heart rate), six stat slots, then when it shows (0 always, 1 with a route, 2 without); and its summary.
_RUN = [(1, 1, 2, 4, 6, 18, 0, 1), (0, 2, 1, 4, 5, 6, 7, 0), (0, 25, 15, 31, 16, 32, 33, 0), (2, 2, 1, 38, 7, 0, 0, 0),
        (1, 1, 2, 4, 6, 18, 0, 2)]
ACTIVITIES = {
    "Run": (0, _RUN),
    "Hike": (0, [(1, 1, 2, 44, 45, 18, 0, 1), (0, 2, 1, 11, 10, 4, 6, 0), (2, 2, 1, 38, 7, 0, 0, 0), (1, 1, 2, 11, 10, 18, 0, 2)]),
    "Bike": (0, [(1, 28, 1, 2, 6, 18, 0, 1), (0, 28, 1, 2, 11, 6, 29, 0), (1, 28, 1, 2, 6, 18, 0, 2), (0, 25, 15, 31, 30, 32, 43, 0)]),
    "Walk": (0, _RUN),
    "Workout": (1, [(2, 58, 60, 2, 7, 0, 0, 0), (0, 2, 6, 7, 8, 38, 18, 0)]),
    "Ski": (2, [(0, 20, 21, 28, 22, 24, 2, 0), (0, 46, 47, 48, 49, 50, 20, 0), (1, 28, 20, 21, 22, 18, 0, 0)]),
}
SUMMARIES = [[1, 2, 3, 5, 11, 7, 8, 61], [2, 7, 8, 25, 58, 59, 61], [20, 21, 22, 23, 2, 7, 8]]


# Each kind's buttons, as DEFAULT_BUTTONS in src/pkjs/index.js.
BUTTONS = [
    [10, 0, 12, 7, 8, 0, 1, 3, 2, 6, 9, 0, 0, 0, 0, 7, 0, 0, 1, 3, 2, 6, 0, 0, 0, 0, 0, 0, 5, 0, 11, 0, 0, 4, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 1, 3, 2, 6, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 4, 0, 0],
    [10, 0, 12, 7, 8, 0, 1, 3, 0, 6, 9, 0, 0, 0, 0, 7, 0, 0, 1, 3, 0, 6, 0, 0, 0, 0, 0, 0, 5, 0, 11, 0, 0, 4, 0, 0],
]


# Each activity's color in the phone app's STARTER_ACTIVITIES, as ARGB.
COLORS = {"Run": 0x1E88E5, "Hike": 0x43A047, "Bike": 0x8E24AA, "Walk": 0x00ACC1, "Workout": 0xFB8C00, "Ski": 0xD81B60}


def pebble_color(rgb):
    """The nearest Pebble color, as the phone's SettingsMessage sends it."""
    return 0xC0 | sum(((rgb >> shift & 0xFF) + 42) // 85 << (shift // 4) for shift in (16, 8, 0))


def watch_activities(names):
    """SET_ACTIVITIES records for [names] and each one's SET_SCREENS bytes."""
    records = b"".join(n.upper().encode() + b"\0" + bytes([ACTIVITIES[n][0], pebble_color(COLORS[n])]) + n.upper().encode() + b"\0\0"
                       for n in names)
    return records, {n: b"".join(bytes(sc) for sc in ACTIVITIES[n][1]) for n in names}


def config_message(mode, screens):
    """What the config page sends for the activity in hand: its screens, buttons and summary."""
    from libpebble2.services.appmessage import ByteArray, CString
    kind = ACTIVITIES[mode][0]
    return {158: CString(mode.upper()), 152: ByteArray(screens[mode]), 170: ByteArray(bytes(BUTTONS[kind])),
            199: ByteArray(bytes(SUMMARIES[kind]))}

def pebble(*args):
    subprocess.run(["pebble", *args, "--emulator", "emery"], check=True, capture_output=True)


# The appstore listing's screenshots, at the watch's own size, from the README's.
STORE = {"watch-map.png": "emery_1-map.png", "watch-stats.png": "emery_2-stats.png", "watch-workout.png": "emery_3-workout.png",
         "watch-picker.png": "emery_4-picker.png"}


def watch_shot(name):
    if not wanted(name):
        return
    path = os.path.join(CACHE, "watch.png")
    pebble("screenshot", "--no-open", path)
    img = Image.open(path).convert("RGB")
    img.resize((img.width * 2, img.height * 2), Image.NEAREST).save(os.path.join(OUT, name))
    print("wrote", name, flush=True)
    # Not for other screens tried with --out.
    if name in STORE and OUT == DOCS:
        img.save(os.path.join(ROOT, "store", STORE[name]))
        print("wrote", STORE[name], flush=True)


def watch():
    from libpebble2.communication import PebbleConnection
    from libpebble2.protocol.apps import AppRunState, AppRunStateStart, AppRunStateStop
    from libpebble2.services.appmessage import AppMessageService, ByteArray, CString, Int32, Uint8, Uint16, Uint32
    from pebble_tool.sdk.emulator import ManagedEmulatorTransport

    conn = PebbleConnection(ManagedEmulatorTransport("emery"))
    conn.connect()
    conn.run_async()
    msgs = AppMessageService(conn)

    def send(d, wait=1.0):
        msgs.send_message(APP, d)
        time.sleep(wait)

    def settings(extra=(), mode="Run"):
        names = ["Run", "Hike", "Bike", "Walk", "Workout", *extra]
        records, screens = watch_activities(names)
        send({140: Int32(1), 142: Int32(190), 148: ByteArray(bytes([95, 114, 133, 152, 171])),
              145: ByteArray(records), 146: Int32(names.index(mode)), 160: Int32(2000),
              153: Uint16(2 << 8)})  # protocol 2.0
        # Then, as the config page does, the screens and buttons of the activity in hand.
        send(config_message(mode, screens))

    def metrics(dist_m, moving_s, pace_s_km, gain, loss, hr, ski=(0, 0, 0, 0, 0)):
        runs, down, vert, top_cms, state = ski
        send({123: Uint32(dist_m), 120: Uint16(pace_s_km), 122: Uint32(moving_s), 124: Uint32(gain), 125: Uint32(loss),
              136: Uint16(hr), 137: Uint32(runs), 112: Uint32(down), 138: Uint32(vert), 139: Uint16(top_cms), 113: Uint8(state),
              126: Uint8(1), 127: Int32(30)})

    ahead = 0  # how far the watch's clock is ahead of this computer's

    def restart(by=0):
        """Quits and reopens the app, moving the watch's clock [by] seconds on in between.
        The watch counts elapsed time itself; a run it saved on quitting resumes with the time since added.
        The clock only ever moves forward: moved back, the watch's second ticks stop until it catches up."""
        nonlocal ahead
        conn.send_packet(AppRunState(data=AppRunStateStop(uuid=APP)))
        time.sleep(2)
        if by:
            ahead += by
            pebble("emu-set-time", str(int(time.time()) + ahead))
        conn.send_packet(AppRunState(data=AppRunStateStart(uuid=APP)))
        time.sleep(3)

    def relaunch():
        send({111: Uint8(1)})  # stopped, so the run isn't saved for the next one
        restart()

    def reservoir():
        """Following the reservoir route a quarter of the way round, 7:43 in."""
        res = Reservoir()
        send({110: Uint8(1)})
        restart(by=463)
        settings()  # as the phone does when the app opens: the watch keeps no screens of its own
        trail = [res.where(s)[:2] for s in range(0, int(res.length * 0.24), 10)]
        palette, img, (mx, my) = watch_map(trail[-1], [(res.route, (255, 0, 255)), (trail, (0, 0, 255))])
        for off in range(0, len(img), 4000):
            piece = {130: Int32(off), 131: ByteArray(img[off:off + 4000])}
            if off == 0:
                piece[197] = ByteArray(palette)
            send(piece, wait=0.3)
        # With the laps to follow it for, 0 for until stopping, as the phone sends on a route: without them it's no route.
        left = int(res.length * 0.76)
        send({132: Int32(mx), 133: Int32(my), 134: Int32(-1), 128: Int32(left), 115: Uint16(0), 116: Int32(left), 129: Uint8(0)})
        for k in range(5):
            metrics(1530 + k * 3, 463 + k, 298, 9, 7, 152 + k % 2)
        watch_shot("watch-map.png")
        pebble("emu-button", "click", "down")  # on from the route's map to the stats page
        time.sleep(1)
        watch_shot("watch-stats.png")

    def workout():
        """Three minutes into a workout, heart rate climbing."""
        relaunch()
        settings(mode="Workout")
        send({110: Uint8(1)})
        restart(by=200)
        settings(mode="Workout")  # over the screens the config page sends on opening
        for k, hr in enumerate([148, 152, 155, 158, 161, 161]):
            metrics(0, 185 + k * 5, 0, 0, 0, hr)
        watch_shot("watch-workout.png")

    def ski():
        """Mid-afternoon on a ski day, on a run."""
        relaunch()
        settings(extra=("Ski",), mode="Ski")
        # Set up, then started, as the phone does: getting ready opens the watch on the first screen, the day's stats.
        send({201: Uint8(1)})
        send({110: Uint8(1)})
        for k in range(3):  # metres, seconds, cm/s
            metrics(30200, 9100 + k, 80, 4700, 4604, 138, ski=(11, 14900, 3520, 1283, 1))
        watch_shot("watch-ski.png")

    relaunch()  # the emulator keeps the app's storage, so a run it saved before could still be going
    settings()
    watch_shot("watch-picker.png")
    # Only the scenes of the shots asked for are played.
    if wanted("watch-map", "watch-stats"):
        reservoir()
    if wanted("watch-workout"):
        workout()
    if wanted("watch-ski"):
        ski()
    send({111: Uint8(1)})  # make screenshots closes the emulator once this exits: libpebble2's reader thread can't be stopped and dies loudly with it


def main():
    global CHOSEN, OUT
    args = sys.argv[1:]
    while args and args[0] in ("--out", "--screens"):
        flag, value, args = args[0], args[1], args[2:]
        if flag == "--out":
            OUT = value
            continue
        name, numbers = value.split("=")
        numbers = [int(n) for n in numbers.split(",")]
        if name not in ACTIVITIES or len(numbers) % 8:
            sys.exit(f"--screens wants one of {', '.join(ACTIVITIES)}=, then eight numbers a screen: {value}")
        ACTIVITIES[name] = (ACTIVITIES[name][0], [numbers[i:i + 8] for i in range(0, len(numbers), 8)])
    asked = {a.removesuffix(".png") for a in args}
    if asked - CHOSEN:
        sys.exit(f"no such screenshot: {' '.join(sorted(asked - CHOSEN))}; they are {' '.join(WATCH)}")
    CHOSEN = asked or CHOSEN
    pbw = os.path.join(ROOT, "build", "getafterit-pebble.pbw")  # not a release's copy beside it
    if not os.path.exists(pbw):
        sys.exit("build/getafterit-pebble.pbw is missing; make build")
    # A fresh watch emulator, whose clock is this computer's; [watch] only moves it forward.
    subprocess.run(["pebble", "kill"], capture_output=True)
    pebble("install", pbw)
    watch()


if __name__ == "__main__":
    main()
