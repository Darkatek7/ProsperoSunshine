#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The web page without a console: serves src/web/page and stands in for the host's API with made-up data, to look at a
change to the page in a browser on the PC. Signed in from the start; what the page posts is answered with ok and
changes nothing, except releasing a stream's controllers, ending a stream and passing the controller (below). The shapes follow src/web/web_server.cpp: the lists are the control socket's lines turned into
records (src/web/web_lines.hpp), so their values are strings.

Usage: python3 tools/web_mock.py [port] [state]     then open http://127.0.0.1:<port>/ (default 8790)
state: busy (default; four streams, one over the internet and in trouble, a forgotten controller, a device asking to
pair, a full history), quiet (one healthy stream, a short history), empty (a fresh host: no device, no history) or old
(busy as a host without seats and link sends it).

The Players tab's data moves with real time: secs, idle and sign_out_in count, the ping series get a new value every 2 s.
In busy mode the foreground cycles through two games and the PS5 home screen.
"Release controller" takes the device's controllers off for 20 s (a device that can choose freely is then asked who uses
it for 6 s); "End stream" takes the stream away for 60 s.
Passing the controller (busy mode): the Tablet, which only watches, asks for the PC's controller; unanswered, the request
expires after 90 s and comes again 30 s later. Accept, Decline and Take back change it as the host would.
"""
import http.server
import json
import os
import random
import re
import sys
import time

PAGE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "web", "page")
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8790
STATE = sys.argv[2] if len(sys.argv) > 2 else "busy"
NOW = int(time.time())
START = time.time()
TV, DECK, PHONE, PC, TABLET = (f"{n:08X}-0000-4000-8000-00000000000{n}" for n in (1, 2, 3, 4, 5))
USER1, SECOND, WEEKEND, COUCH, GUEST1, GUEST2, GUEST3 = (f"1000000{n}" for n in range(1, 8))
USERS = [{"id": USER1, "name": "User1"}, {"id": SECOND, "name": "Second player"}, {"id": WEEKEND, "name": "Weekend guest"},
         {"id": COUCH, "name": "Couch player"}, {"id": GUEST1, "name": "Guest 1"}, {"id": GUEST2, "name": "Guest 2"},
         {"id": GUEST3, "name": "Guest 3"}]
RELEASED = {}  # device uuid -> when "Release controller" was posted
ENDED = {}     # device uuid -> when "End stream" was posted
REFUSED_ONCE = set()  # devices whose left-behind controller the mock's console already refused to remove once
PASS = {"state": "pending", "guest": TABLET, "holder": PC, "at": START}  # passing the controller, as the host keeps it


def fields(line, last):
    """web_lines.hpp's fields(): "key=value key=value last=rest of the line"."""
    record = {}
    while line:
        line = line.lstrip(" ")
        eq = line.find("=")
        if eq < 0:
            break
        key, line = line[:eq], line[eq + 1:]
        if key == last:
            record[key] = line
            break
        space = line.find(" ")
        record[key] = line if space < 0 else line[:space]
        line = "" if space < 0 else line[space + 1:]
    return record


def history_line(ago, secs, codec, hdr, mode, kbps, sent, rtt, asks, lost, internet, uuid, name):
    ended = NOW - ago if ago is not None else 0
    return (f"ended={ended} secs={secs} codec={codec} hdr={hdr} mode={mode} kbps={kbps} sent_kbps={sent} rtt_ms={rtt} "
            f"recoveries={asks} missing_frames={lost} internet={internet} "
            f"{'peak_rtt_ms=157 capture_losses=0 ' if internet else 'peak_rtt_ms=5 capture_losses=3 ' if ago == 120 else ''}"
            f"uuid={uuid} name={name}")


HISTORY = [  # newest first, as HISTORY gives them
    history_line(120, 29, "HEVC", 0, "3840x2160@60", 62988, 2047, 1, 2, 0, 0, DECK, "Steam Deck"),
    history_line(600, 29, "H.264", 0, "1920x1080@60", 7308, 1640, 1, 9, 0, 1, DECK, "Steam Deck"),
    history_line(4000, 5400, "HEVC", 1, "3840x2160@60", 80000, 41230, 4, 3, 0, 0, TV, "Living room TV"),
    history_line(90000, 1260, "H.264", 0, "1280x720@60", 5000, 6890, 87, 412, 0, 1, "-",
                 "Phone on the train with a rather long name that has to wrap somewhere"),
    history_line(200000, 62, "H.264", 0, "-", 0, "-", "-", 0, 0, 0, TV, "Living room TV"),
    history_line(None, 300, "HEVC", 0, "2560x1440@60", 20000, 15200, 12, 14, 37, 0, DECK, "Steam Deck"),
]
BUSY = STATE in ("busy", "old")
QUIET = STATE == "quiet"
# name, address, codec, hdr, mode, kbps, sent_kbps, secs at the start, role, channel, recoveries, internet, ping series
# (seed, base ms, spread ms, share of spikes, share of steps with lost frames, share of unknown steps)
STREAMS = {
    PC: ("Living room PC", "192.0.2.10", "HEVC", 1, "3840x2160@60", 40000, 38900, 7300, "capture", 0, 2, False,
         (1, 3, 3, 0, 0, 0)),
    PHONE: ("Phone", "203.0.113.7", "H.264", 0, "1280x720@60", 10000, 9400, 640, "joined", 1, 37, True,
            (2, 40, 50, 0.05, 0.1, 0.02)),
    TABLET: ("Tablet", "192.0.2.31", "H.264", 0, "1280x720@30", 5000, 4700, 48, "joined", 2, 1, False,
             (3, 6, 6, 0, 0, 0)),
    DECK: ("Steam Deck", "192.0.2.23", "HEVC", 0, "1280x800@60", 15000, 14200, 210, "joined", 3, 1, False,
           (4, 2, 5, 0, 0.01, 0)),
}
PHONE_HEALTH = {
    "lossy": True, "over": False,
    "line": "Many lost frames: the device keeps asking for a new picture, so the host keeps sending keyframes. "
            "A lower resolution or bitrate helps.",
    "details": "The device asked for a new picture 9 times in the last 30 s (in 6 of 14 checks)."}


def elapsed():
    return int(time.time() - START)


def ended(uuid):
    return time.time() - ENDED.get(uuid, -1e9) < 60


def live_streams():
    if BUSY:
        return [u for u in (PC, PHONE, TABLET, DECK) if not ended(u)]
    return [PC] if QUIET and not ended(PC) else []


def series(seed, base, spread, spike, lossy, unknown, age, internet):
    """The link of a stream: one value per 2 s, the newest last, at most 150; the same step gives the same value."""
    now_step = int(time.time()) // 2
    count = min(150, max(0, age // 2))
    rtt, lost = [], []
    for k in range(now_step - count + 1, now_step + 1):
        r = random.Random(seed * 1_000_003 + k)
        if r.random() < unknown or (unknown and k % 140 in (60, 61, 62)):
            rtt.append(None)
        elif r.random() < spike:
            rtt.append(int(r.uniform(180, 260)))
        else:
            rtt.append(int(base + r.random() * spread))
        lost.append(r.choice((1, 1, 2, 3)) if r.random() < lossy else 0)
    return {"internet": internet, "step": 2, "rtt": rtt, "lost": lost}


def stream(uuid):
    name, address, codec, hdr, mode, kbps, sent, secs, role, channel, asks, internet, ping = STREAMS[uuid]
    secs += elapsed()
    link = series(*ping, secs, internet)
    known = [v for v in link["rtt"] if v is not None]
    # A released controller still counts: the host's count stays as it was.
    pads = sum(1 for p in pads_now() if p["uuid"] == uuid and p["state"] in ("on", "announced", "released"))
    record = {"uuid": uuid, "address": address, "codec": codec, "hdr": str(hdr), "mode": mode, "kbps": str(kbps),
              "secs": str(secs), "pads": str(pads), "role": role, "channel": str(channel), "sent_kbps": str(sent),
              "rtt_ms": str(known[-1]) if known else "-", "recoveries": str(asks + elapsed() // 40), "name": name,
              "health": PHONE_HEALTH if uuid == PHONE and BUSY else None}
    if STATE != "old":
        record["link"] = link
    return record


def pad(nr, uuid, state, role, seat, plays_as, idle, streaming="1", problem="-"):
    bus = (plays_as if plays_as != "-" else "none") if state == "on" else "-"
    return {"nr": str(nr), "uuid": uuid, "state": state, "role": role, "seat": seat, "bus": bus, "as": plays_as,
            "idle": idle, "streaming": streaming, "waits": "0",
            "menu_buttons": "1" if state == "on" and role == "host" else "0", "problem": problem}


def live_pad(nr, uuid, role, seat, plays_as, idle, free):
    """A stream's controller, which "Release controller" takes off for 20 s; a device that can choose freely is then
    asked who uses it for 6 s. As on the host: released, it keeps no seat, is a guest, the console says nothing about it
    and its idle time goes on counting from its last input; back on, a device that can choose freely comes back without a
    seat and its role as before, one with its own profile comes back seated in it."""
    released = RELEASED.get(uuid)
    if released is not None:
        at, idle_then = released
        since = time.time() - at
        if since < 20:
            return pad(nr, uuid, "released", "guest", "-", "-", str(int(idle_then + since)))
        if free and since < 26:
            return pad(nr, uuid, "on", role, "-", "-", str(int(since - 20)))
        idle = since - 20
    return pad(nr, uuid, "on", role, seat, plays_as, str(int(idle)))


def pads_now():
    e = elapsed()
    pads = []
    if BUSY:
        if not ended(PC):  # the forgotten stream: nobody pressed anything for two hours
            pads.append(live_pad(0, PC, "host", "-", USER1, 7200 + e, True))
        if not ended(PHONE):
            pads.append(live_pad(1, PHONE, "guest", SECOND, SECOND, e % 11, False))
        if not ended(DECK):
            pads.append(pad(2, DECK, "announced", "guest", "-", "-", "-"))
        if not ended(TABLET):  # set to watch only: its controller's slot watches, also while it drives the PC's
            pads.append(pad(4, TABLET, "watching", "guest", "-", "-", str(e % 13)))
        if TV not in RELEASED:  # left on the console after its device stopped streaming
            pads.append(pad(3, TV, "on", "guest", WEEKEND, WEEKEND, str(3100 + e), streaming="0", problem="kept"))
        else:  # released, and with no stream nothing brings it back
            pads.append(pad(3, TV, "released", "guest", "-", "-", str(3100 + e), streaming="0"))
    elif QUIET and not ended(PC):
        pads.append(live_pad(0, PC, "host", USER1, USER1, e % 7, False))
    return pads


def pass_now(game_in_front=True):
    """SEATS' pass line as a record. A request ends as on the host: the guest's stream or the holder's controller going
    (released or ended) ends it, and nobody answering for 90 s."""
    now = time.time()
    held = [p for p in pads_now() if p["uuid"] == PC and p["state"] == "on"]
    holder_on = bool(held)
    if PASS["state"] != "idle" and (not BUSY or ended(TABLET) or not holder_on):
        PASS.update(state="idle", at=now)
    if PASS["state"] == "pending" and now - PASS["at"] > 90:  # the deadline itself belongs to the request
        PASS.update(state="idle", at=now)
    if PASS["state"] == "idle" and BUSY and holder_on and not ended(TABLET) and now - PASS["at"] >= 30:
        PASS.update(state="pending", at=now)
    if PASS["state"] == "idle":
        return {"state": "idle", "guest": "-", "holder": "-", "as": "-", "left": "-", "waits": "0"}
    left = str(max(0, int(PASS["at"] + 90 - now + 0.999))) if PASS["state"] == "pending" else "-"
    # The guest's input waits while no game is in front: here the home screen of the busy cycle.
    waits = "1" if PASS["state"] == "guest" and not game_in_front else "0"
    # as: the profile the holder's controller plays as (the one in front when the request came).
    return {"state": PASS["state"], "guest": PASS["guest"], "holder": PASS["holder"], "as": held[0]["as"], "left": left,
            "waits": waits}


def pass_answer(body):
    """The host's PASS, through /api/pass: for the waiting request or running turn of that guest only. The checks and
    their answers in the host's order (web_server.cpp, then control_server.cpp and pass_answer_line)."""
    action, uuid = body.get("action"), body.get("uuid", "")
    if action not in ("accept", "decline", "take_back") or not isinstance(uuid, str) or not re.fullmatch(r"[A-Za-z0-9-]{1,64}", uuid):
        return 400, {"error": "check the action and device"}
    if uuid not in {d["uuid"] for d in devices_now()}:
        return 400, {"error": "no such device"}
    # An answer past the 90 s gets the expired request, as on the host (PassControl::answer), not "no request waits".
    if PASS["state"] == "pending" and time.time() - PASS["at"] > 90 and action != "take_back":
        PASS.update(state="idle", at=time.time())
        return 400, {"error": "the request for the controller expired"}
    state = pass_now()["state"]
    wanted = "guest" if action == "take_back" else "pending"
    if state != wanted:
        return 400, {"error": "the controller isn't passed" if action == "take_back" else "no request for the controller is waiting"}
    if uuid != PASS["guest"]:
        return 400, {"error": "another device has the controller" if action == "take_back"
                     else "another device's request is the one waiting"}
    PASS.update(state="guest" if action == "accept" else "idle", at=time.time())
    return 200, {"ok": True, "message": {"accept": "accepted", "decline": "declined", "take_back": "taken back"}[action]}


def profile(uid, signed, front="0", host="-", sign_out_in="-", controllers="0"):
    # controllers: those at the console on it that aren't the host's (the console's controller table), "-" when unknown.
    return {"id": uid, "signed_in": signed, "front": front, "host": host, "sign_out_in": sign_out_in,
            "controllers": controllers}


def profiles_now():
    e = elapsed()
    signed_in = {USER1: profile(USER1, "1", front="1")}
    if BUSY:
        phone_gone = [t for t in (RELEASED.get(PHONE, (None,))[0], ENDED.get(PHONE)) if t is not None]
        held = any(p["uuid"] == PHONE and p["state"] == "on" for p in pads_now())
        countdown = "-" if held or not phone_gone else str(max(0, 45 - int(time.time() - max(phone_gone))))
        signed_in[SECOND] = profile(SECOND, "1", host="signed", sign_out_in=countdown)
        signed_in[WEEKEND] = profile(WEEKEND, "1", host="kept")
        signed_in[COUCH] = profile(COUCH, "1", controllers="1")  # a DualSense at the console plays as it
        if e % 90 <= 45:  # a stream that ended lately: the host signs its profile out after 45 s
            signed_in[GUEST3] = profile(GUEST3, "1", host="signed", sign_out_in=str(45 - e % 90))
    elif QUIET:
        signed_in[COUCH] = profile(COUCH, "1")
    return [signed_in.get(u["id"]) or profile(u["id"], "0") for u in USERS]


def devices_now():
    if STATE == "empty":
        return []
    live = set(live_streams())
    return [
        {"uuid": PC, "streaming": "1" if PC in live else "0", "mode": "3840x2160@60", "name": "Living room PC",
         "profiles": USER1 if QUIET else "free", "follow_size": None},
        {"uuid": PHONE, "streaming": "1" if PHONE in live else "0", "mode": "1280x720@60", "name": "Phone",
         "profiles": SECOND, "follow_size": None},
        {"uuid": TABLET, "streaming": "1" if TABLET in live else "0", "mode": "1280x720@30", "name": "Tablet",
         "profiles": "none", "follow_size": None},
        {"uuid": DECK, "streaming": "1" if DECK in live else "0", "mode": "1280x800@60", "name": "Steam Deck",
         "profiles": "free", "follow_size": True},
        {"uuid": TV, "streaming": "0", "mode": "3840x2160@60", "name": "Living room TV", "profiles": WEEKEND,
         "follow_size": None},
    ]


# The block of the haptic channel, shown until the page clears it.
HAPTIC_BLOCK = {"on": STATE == "quiet"}


def overview():
    empty = STATE == "empty"
    streams = [stream(u) for u in live_streams()]
    record = {
        "host": {"version": "0.0.0", "commit": "mock", "firmware": "13.00", "name": "PS5", "port": 47989,
                 "settings_pending": False, "follow_size_default": False},
        "status": {"audio": {"source_channels": 12, "requested_channels": 6, "rms": [0.015, 0.023, 0, 0, 0, 0],
                             "haptics": {"mode": "native", "state": "blocked" if HAPTIC_BLOCK["on"] else "waveform",
                                         "block": {"reason": "stopped", "restart": False} if HAPTIC_BLOCK["on"] else None, "packets": 234, "active_packets": 50, "blocks_sent": 181, "send_failures": 0}},
                   "capture_unstable": False, "running": "1" if streams else "0", "app": "PS5 Screen" if streams else "",
                   "pending": "1" if BUSY else "0", "lan": "0", "address": "192.0.2.10" if streams else "",
                   "client": "Living room PC" if streams else ""},
        "pairings": [{"id": "1" * 32, "name": "Tablet", "address": "192.0.2.44"},
                     {"id": "2" * 32, "name": "Laptop", "address": "192.0.2.45"}] if BUSY else [],
        "devices": devices_now(),
        "trusted": [] if empty else [PC],
        "risk_ack": [],
        "menus": None,
        "streams": streams,
        "history": [] if empty else [fields(line, "name") for line in (HISTORY if BUSY else HISTORY[:2])],
        "upnp": {"state": "off", "inner": None, "outer": None},
    }
    if STATE != "old":
        screens = ({"state": "title", "name": "Gran Turismo 7"}, {"state": "system"},
                   {"state": "title", "name": "ASTRO's PLAYROOM"})
        screen = elapsed() // 8 % len(screens) if BUSY else int(empty)
        record["foreground"] = screens[screen]
        record["seats"] = {"pads": pads_now(), "profiles": profiles_now(),
                           "pass": pass_now(screens[screen]["state"] != "system")}
    return record


def release_pads(body):
    uuid = body.get("uuid", "")
    on = [p for p in pads_now() if p["uuid"] == uuid and p["state"] == "on"]
    if not on:
        return 400, {"error": "no controller of that device is on the console"}
    # A controller left behind by a stream that ended: the console refuses its removal the first time, so that the page's
    # way through a refusal can be seen. It stays as it was, and asking again takes it off.
    if on[0]["problem"] == "kept" and uuid not in REFUSED_ONCE:
        REFUSED_ONCE.add(uuid)
        return 400, {"error": f"the console didn't remove {len(on)} controller(s) of that device; still on it, try again"}
    RELEASED[uuid] = (time.time(), int(on[0]["idle"]) if on[0]["idle"].isdigit() else 0)
    return 200, {"ok": True, "released": len(on), "refused": 0, "message": f"released={len(on)} refused=0"}


def end_stream(body):
    uuid = body.get("uuid", "")
    if uuid not in live_streams():
        return 400, {"error": "this device doesn't stream"}
    ENDED[uuid] = time.time()
    return 200, {"ok": True, "message": ""}


SETTINGS = {
    "groups": [{"id": 0, "caption": "HOST", "note": ""}, {"id": 1, "caption": "NETWORK", "note": "Made-up options of the mock."},
               {"id": 4, "caption": "CONTROLLER", "note": ""}],
    "options": [
        {"key": "sunshine_name", "group": 0, "label": "Host name", "help": "The name Moonlight shows.", "kind": "text",
         "default": "network name", "choices": [], "min": 0, "max": 0, "step": 1, "app_only": False, "locked": False, "state": "",
         "value": None},
        {"key": "min_log_level", "group": 0, "label": "Log level", "help": "Detail in sunshine.log.", "kind": "choice",
         "default": "Info", "choices": [{"value": "debug", "label": "Debug"}, {"value": "info", "label": "Info"}], "min": 0,
         "max": 0, "step": 1, "app_only": False, "locked": False, "state": "", "value": "debug"},
        {"key": "port", "group": 1, "label": "Base port", "help": "Moonlight's ports count from it.", "kind": "number",
         "default": "47989", "choices": [], "min": 1029, "max": 65514, "step": 1, "app_only": False, "locked": False, "state": "",
         "value": None},
        {"key": "upnp", "group": 1, "label": "UPnP", "help": "Asks the router to forward the ports.", "kind": "toggle",
         "default": "off", "choices": [], "min": 0, "max": 0, "step": 1, "app_only": False, "locked": False, "state": "",
         "value": "on"},
        # The keyboard's three (app/src/psapp/conf.cpp, web_option_specs: the web page only).
        {"key": "keyboard_mouse_profile_by_game", "group": 4, "label": "Keys by game",
         "help": "On: a keyboard and mouse get the keys that suit the game in front, from the host's title map.",
         "kind": "toggle", "default": "Off", "choices": [], "min": 0, "max": 0, "step": 1, "app_only": False, "locked": False,
         "state": "", "value": "1"},
        {"key": "keyboard_mouse_profile", "group": 4, "label": "Keyboard profile",
         "help": "The keys a keyboard and mouse play with where nothing picks a profile for the game.", "kind": "choice",
         "default": "Standard", "choices": [{"value": p, "label": p.capitalize()} for p in
                                            ["standard", "action", "shooter", "driving", "fighting", "platformer", "sports"]],
         "min": 0, "max": 0, "step": 1, "app_only": False, "locked": False, "state": "", "value": None},
        {"key": "keyboard_mouse_sensitivity", "group": 4, "label": "Mouse speed",
         "help": "Where the mouse's speed starts on a device that hasn't turned it with Ctrl+Alt and the wheel.", "kind": "number",
         "default": "100 %", "choices": [], "min": 10, "max": 1000, "step": 10, "app_only": False, "locked": False, "state": "",
         "value": None},
        # Taking a profile over from a controller at the console (the app's list, src/input/take_over.hpp).
        {"key": "take_over_at_console", "group": 4, "label": "Take over",
         "help": "On: a stream that only watches as a controller at the console has its profile takes it with Up+Triangle "
                 "held 2 s.", "kind": "toggle", "default": "Off", "choices": [],
         "min": 0, "max": 0, "step": 1, "app_only": False, "locked": False, "state": "", "value": None},
    ],
}
# /api/keyboard (src/web/web_server.cpp): the profile by game for the Apps tab; POST /api/keyboard/title changes it here.
KEYBOARD = {
    "default": "standard", "by_game": True, "pad": True, "problems": 1,
    "profiles": ["standard", "action", "shooter", "driving", "fighting", "platformer", "sports"],
    "own": ["kart"],
    "titles": [
        {"id": "PPSA00001", "named": "", "gets": "driving", "from": "title_id", "auto": "driving", "auto_from": "title_id",
         "name": "A game"},
        {"id": "PPSA00002", "named": "kart", "gets": "kart", "from": "list", "auto": "standard", "auto_from": "default",
         "name": "Another game"},
    ],
}


def set_keyboard(body):
    for title in KEYBOARD["titles"]:
        if title["id"] == body.get("id"):
            profile = body.get("profile")
            title["named"] = profile or ""
            title["gets"], title["from"] = (profile, "list") if profile else (title["auto"], title["auto_from"])


ANSWERS = {
    "/api/session": lambda: {"user": "owner", "settings_pending": False},
    "/api/overview": overview,
    "/api/status": lambda: overview()["status"],
    "/api/padtest": lambda: {"pads": [{"nr": 0, "lt": 255, "rt": 64, "lx": 100, "ly": 210, "rx": 128,
                                      "ry": 128, "buttons": 768, "age_ms": 35}] if live_streams() else []},
    "/api/users": lambda: {"users": USERS},
    "/api/apps": lambda: {"apps": [{"id": "PPSA00001", "state": "shown", "name": "A game"},
                                   {"id": "PPSA00002", "state": "hidden", "name": "Another game"}]},
    "/api/settings": lambda: SETTINGS,
    "/api/keyboard": lambda: KEYBOARD,
}
LOG = "\n".join(f"[2026-01-01 12:00:{i:02d}.000]: Info: a line of the mock's log, number {i}" for i in range(40))
TYPES = {"html": "text/html; charset=utf-8", "js": "text/javascript", "css": "text/css", "png": "image/png"}


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, body, content_type="application/json", code=200, cache="no-store"):
        body = body if isinstance(body, bytes) else body.encode()
        self.send_response(code)
        self.send_header("Content-Type", content_type)
        self.send_header("Cache-Control", cache)  # as the host's send(): no-store unless the caller names another
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = self.path.split("?")[0]
        if path in ANSWERS:
            return self.reply(json.dumps(ANSWERS[path]()))
        if path in ("/api/logs", "/api/diagnostics"):
            return self.reply(LOG, "text/plain; charset=utf-8")
        if path.startswith("/api/"):
            return self.reply(json.dumps({"error": "not in the mock"}), code=404)
        name = {"/": "index.html", "/app.js": "app.js", "/i18n.js": "i18n.js",
                "/dashboard.js": "dashboard.js", "/style.css": "style.css", "/icon.png": "icon.png"}.get(path)
        if not name:
            return self.reply("", "text/plain", 404)
        kind = name.rsplit(".", 1)[1]
        with open(os.path.join(PAGE, name), "rb") as f:
            # The Cache-Control column of WEB_PAGE_FILES in CMakeLists.txt.
            self.reply(f.read(), TYPES[kind], cache="private, max-age=3600" if kind == "png" else "no-store")

    def do_POST(self):
        raw = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        try:
            body = json.loads(raw or b"{}")
        except ValueError:
            body = {}
        path = self.path.split("?")[0]
        if path == "/api/keyboard/title":
            set_keyboard(body if isinstance(body, dict) else {})
        if path == "/api/haptics/clear":
            HAPTIC_BLOCK["on"] = False
        route = {"/api/streams/release-pads": release_pads, "/api/streams/end": end_stream, "/api/pass": pass_answer}.get(path)
        if route:  # those that change the mock, so the Players tab can be seen reacting
            code, answer = route(body if isinstance(body, dict) else {})
            return self.reply(json.dumps(answer), code=code)
        self.reply(json.dumps({"ok": True, "message": ""}))


if __name__ == "__main__":
    print(f"http://127.0.0.1:{PORT}/  ({STATE})")
    http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
