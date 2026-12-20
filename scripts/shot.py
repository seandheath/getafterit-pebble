"""One watch screen from a fixture, in seconds: `make shot DATA=fixtures/workout-hr188.json`.

Plays the phone's side of the protocol to an emery emulator it leaves running for the next shot, so only the first
shot boots one. A fixture is JSON:
  activity  one of screenshots.py's ACTIVITIES ("Run", "Workout", "Ski", ...)
  screens   optional: the activity's screens, eight numbers each, as the config page sends them
  ready     optional: set up on the phone and waiting for Start, with the timer keys the phone sends with READY
            ({"TIMER_MODE": 3, "TIMER_ROUNDS": 5, ...}), or {} for none
  running   true to start the activity
  stats     the phone's stats message, by the names in the phone app's Keys.kt: {"TIME_S": 742, "HR": 188}, over BASE,
            the keys the phone always sends; one of a group it sends together (TIMER_*, LAST_LAP_*) needs all of them
  stopped   optional: true to stop the activity after its stats, showing its summary
  map       optional: true to send the map of a run a quarter of the way round the README's reservoir route
  press     optional: buttons to click after, such as ["down"], to reach another screen
The value types come from the phone app's own code (../getafterit), so any key it sends can be given.
"""
import glob, json, os, re, subprocess, sys, time

from screenshots import ACTIVITIES, APP, Reservoir, config_message, watch_activities, watch_map

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# The phone app's Pebble code, wherever its package puts it.
PHONE = os.path.dirname(glob.glob(os.path.join(os.path.dirname(ROOT), "getafterit", "pebble", "src", "commonMain", "kotlin",
                                               "**", "pebble", "Keys.kt"), recursive=True)[0])
# What every stats message from the phone has (PebbleSession's metrics); the watch reads some only alongside others.
BASE = {"TIME": 0, "DISTANCE": 0, "GAIN": 0, "LOSS": 0, "SKI_RUNS": 0, "SKI_DOWN": 0, "SKI_VERT": 0, "SKI_TOP": 0,
        "SKI_STATE": 0, "LAP": 1, "TIME_S": 0, "LAP_S": 0, "LAP_START_M": 0, "LAP_START_MOVING_S": 0,
        "SPLIT_START_MOVING_S": 0}
INSTALLED = os.path.expanduser("~/.cache/getafterit-screenshots/shot-installed")


def phone_keys():
    """Each key the phone sends: its number and value type, read from Keys.kt and the code that sends it."""
    numbers = dict(re.findall(r"const val (\w+):\s*UInt = (\d+)u", open(os.path.join(PHONE, "Keys.kt")).read()))
    code = "".join(open(f).read() for f in glob.glob(os.path.join(PHONE, "*.kt")))
    types = dict(re.findall(r"Keys\.(\w+)\b[^\n]{0,40}?Value\.(\w+)\(", code))
    return {name: (int(numbers[name]), types[name]) for name in types if name in numbers}


def pebble(*args):
    subprocess.run(["pebble", *args, "--emulator", "emery"], check=True, capture_output=True)


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: shot.py FIXTURE.json OUT.png")
    fixture = json.load(open(sys.argv[1]))
    out = sys.argv[2]
    pbw = os.path.join(ROOT, "build", "getafterit-pebble.pbw")  # not a release's copy beside it
    if not os.path.exists(pbw):
        sys.exit("build/getafterit-pebble.pbw is missing; make build")
    # Installing boots the emulator the first time; after that only a new build is installed again.
    built = str(os.path.getmtime(pbw))
    if not os.path.exists(INSTALLED) or open(INSTALLED).read() != built:
        pebble("install", pbw)
        os.makedirs(os.path.dirname(INSTALLED), exist_ok=True)
        open(INSTALLED, "w").write(built)

    from libpebble2.communication import PebbleConnection
    from libpebble2.protocol.apps import AppRunState, AppRunStateStart, AppRunStateStop
    from libpebble2.services.appmessage import AppMessageService, ByteArray, CString, Int32, Uint8, Uint16, Uint32
    from pebble_tool.sdk.emulator import ManagedEmulatorTransport

    kinds = {"UInt8": Uint8, "UInt16": Uint16, "UInt32": Uint32, "Int32": Int32, "Text": CString,
             "Bytes": lambda v: ByteArray(bytes(v))}
    keys = phone_keys()
    unknown = set(fixture.get("stats", {})) - set(keys)
    if unknown:
        sys.exit(f"keys the phone doesn't send: {', '.join(sorted(unknown))}")

    conn = PebbleConnection(ManagedEmulatorTransport("emery"))
    conn.connect()
    conn.run_async()
    msgs = AppMessageService(conn)

    def send(d, wait=0.4):
        msgs.send_message(APP, d)
        time.sleep(wait)

    # A fresh start: any run the app saved is ended, then the app reopened.
    send({keys["RUN_STOPPED"][0]: Uint8(1)})
    conn.send_packet(AppRunState(data=AppRunStateStop(uuid=APP)))
    time.sleep(1)
    conn.send_packet(AppRunState(data=AppRunStateStart(uuid=APP)))
    time.sleep(2)

    mode = fixture["activity"]
    if "screens" in fixture:
        ACTIVITIES[mode] = (ACTIVITIES[mode][0], fixture["screens"])
    names = list(dict.fromkeys(["Run", "Hike", "Bike", "Walk", "Workout", mode]))
    records, screens = watch_activities(names)
    send({140: Int32(1), 142: Int32(190), 148: ByteArray(bytes([95, 114, 133, 152, 171])), 145: ByteArray(records),
          146: Int32(names.index(mode)), 160: Int32(2000), 153: Uint16(2 << 8)})
    send(config_message(mode, screens))
    if "ready" in fixture:
        send({keys[k][0]: kinds[keys[k][1]](v) for k, v in {"READY": 1, **fixture["ready"]}.items()})
    if fixture.get("running"):
        send({keys["RUN_STARTED"][0]: Uint8(1)})
        # Twice, as the phone repeats its stats: the watch takes some keys only once it has a run's first ones.
        for _ in range(2):
            send({keys[k][0]: kinds[keys[k][1]](v) for k, v in {**BASE, **fixture.get("stats", {})}.items()})
    if fixture.get("stopped"):
        send({keys["RUN_STOPPED"][0]: Uint8(1)})
    if fixture.get("map"):
        res = Reservoir()
        trail = [res.where(t)[:2] for t in range(0, int(res.length * 0.24), 10)]
        palette, img, (mx, my) = watch_map(trail[-1], [(res.route, (255, 0, 255)), (trail, (0, 0, 255))])
        for off in range(0, len(img), 4000):
            piece = {keys["IMG_OFFSET"][0]: Int32(off), keys["IMG_DATA"][0]: ByteArray(img[off:off + 4000])}
            if off == 0:
                piece[keys["IMG_PALETTE"][0]] = ByteArray(palette)
            send(piece, wait=0.3)
        send({keys["MARKER_X"][0]: Int32(mx), keys["MARKER_Y"][0]: Int32(my), keys["MARKER_DIR"][0]: Int32(-1)})
    for button in fixture.get("press", []):
        pebble("emu-button", "click", button)
        time.sleep(0.5)

    from PIL import Image
    raw = out + ".raw.png"
    pebble("screenshot", "--no-open", raw)
    img = Image.open(raw)
    img.resize((img.width * 2, img.height * 2), Image.NEAREST).save(out)
    os.remove(raw)
    print("wrote", out, flush=True)
    # libpebble2's reader thread can't be stopped; leaving at once keeps it from hanging the exit.
    os._exit(0)


if __name__ == "__main__":
    main()
