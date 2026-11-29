#!/usr/bin/env python3
"""Web bridge for the VarioQt simulator.

Fronts a small pool of headless VarioQt instances and gives a browser the
device: its screen, its sound, and its four buttons.

One session is one instance. VarioQt renders offscreen and streams the same
one-bit pixels the ST7306 would show, so what the page draws is the panel, not
a re-drawing of it. Sound is taken where the instrument's amplifier would be:
an .asoundrc points ALSA's default PCM at a FIFO, and the reader below paces
it, which is also what keeps the sound thread running at real time -- ALSA's
null slave does not rate-limit, and without a consumer the app writes as fast
as the CPU allows.

Standard library only, deliberately: the host runs a live site and this should
not need pip, a virtualenv, or a package upgrade to keep working.
"""

import atexit, base64, calendar, fcntl, hashlib, json, os, re, secrets, select, shutil, signal, socket, struct, subprocess
import sys, tempfile, threading, time, zlib

HERE      = os.path.dirname(os.path.abspath(__file__))
WEB       = os.path.join(HERE, "web")
RESCPY    = os.environ.get("VARIOQT_RESCPY", os.path.join(HERE, "..", "rescpy"))
BIN       = os.environ.get("VARIOQT_BIN",    os.path.join(HERE, "..", "..", "build-sim", "VarioQt"))
FLIGHT    = os.environ.get("VARIOQT_FLIGHT", os.path.expanduser("~/qt/raw.log"))
START_LINE= int(os.environ.get("VARIOQT_LINE", "79800"))
# Which airspace file to switch on. The demo flight is over the Serra da
# Estrela, so Portugal; a demo flown somewhere else needs its own country.
AIRSPACE  = os.environ.get("VARIOQT_AIRSPACE", "pt_asp_v1.txt")
# Maps are shared, never copied: this one is 5 GB and a session's tree lives in
# tmpfs, so four visitors would be twenty gigabytes of RAM. A symlink costs
# nothing and every session reads the same file.
MAPS      = os.environ.get("VARIOQT_MAPS", os.path.join(HERE, "..", "maps"))
UI_FILE   = os.environ.get("VARIOQT_UI", "default.xml")
# The task the demo starts with. The instrument reads defaultTask.mtk from its
# working directory at startup, so dropping one in is all it takes.
TASKDIR   = os.environ.get("VARIOQT_TASKDIR", os.path.join(HERE, "tasks"))
TASK      = os.environ.get("VARIOQT_TASK", "brazil.mtk")
FAKETIME  = os.environ.get("VARIOQT_FAKETIME_LIB",
                           "/usr/lib/x86_64-linux-gnu/faketime/libfaketime.so.1")
# Where the demo is flown, so its clock reads local time as the pilot's would.
TZNAME    = os.environ.get("VARIOQT_TZ", "America/Sao_Paulo")
CRASHDIR  = os.environ.get("VARIOQT_CRASHDIR", os.path.join(HERE, "..", "crash"))

# Anonymous settings. The cookie carries a random id and nothing else; the
# settings themselves stay here, which is what lets the whole config file be
# kept rather than a hand-picked subset of it. That file is the instrument's
# input -- Ui/uiFileName, navigation/Airspaces and MapName are all filenames it
# then opens -- so round-tripping it through the browser would mean validating
# every key on the way back in. Kept server-side it can only be changed through
# the instrument's own UI, exactly as on a real device.
PROFILES  = os.environ.get("VARIOQT_PROFILES", os.path.join(HERE, "..", "profiles"))
PROFILE_MAX_BYTES = 256 * 1024      # a profile that grows past this is a bug
PROFILE_MAX_AGE   = 60 * 86400      # idle profiles are swept after 60 days
COOKIE_RE = re.compile(r"^[0-9a-f]{32}$")


def profile_dir(pid):
    return os.path.join(PROFILES, pid) if pid and COOKIE_RE.match(pid) else None


def cookie_id(header):
    """The visitor's id from a Cookie header, or None."""
    for part in (header or "").split(";"):
        k, _, v = part.strip().partition("=")
        if k == "vqsim" and COOKIE_RE.match(v):
            return v
    return None


def sweep_profiles():
    """Drop what nobody has come back for."""
    cutoff = time.time() - PROFILE_MAX_AGE
    try:
        for name in os.listdir(PROFILES):
            d = os.path.join(PROFILES, name)
            try:
                if os.path.isdir(d) and os.path.getmtime(d) < cutoff:
                    shutil.rmtree(d, ignore_errors=True)
            except OSError:
                pass
    except OSError:
        pass
MAX_SESSIONS = int(os.environ.get("VARIOQT_MAX_SESSIONS", "2"))
PORT      = int(os.environ.get("VARIOQT_PORT", "8080"))

WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


# --------------------------------------------------------------------------- 
# one headless instance
# ---------------------------------------------------------------------------
class Session:
    def __init__(self, port, ui=None, profile=None):
        self.ui = ui or UI_FILE
        self.profile = profile          # visitor id, or None for a one-off visit
        self.pending = None             # where a catch-up is heading, if one is
        self.save_profile = True        # cleared when the visitor resets
        self.port  = port
        self.work  = tempfile.mkdtemp(prefix="vqsim-")
        self.proc  = None
        self.sock  = None
        self.fifo  = os.path.join(self.work, "audio.fifo")
        self.afd   = None
        self.alive = True

        # Each instance carries its own clock: the flight's time, advancing at
        # whatever speed that instance is replaying at. libfaketime re-reads
        # this file, so the rate can change while the instrument runs.
        self.ts_path    = os.path.join(self.work, "faketime.rc")
        self.anchor     = None      # epoch seconds of the flight's first fix
        self.flown      = 0.0       # flight seconds elapsed since the anchor
        self.rate       = 1.0
        self.paused     = False
        self.last_mono  = None
        self.clock_lock = threading.Lock()
        if FLIGHT_CLOCK:
            try:
                self.anchor = calendar.timegm(
                    time.strptime(FLIGHT_CLOCK, "%Y-%m-%d %H:%M:%S"))
            except ValueError as e:
                sys.stderr.write("cannot parse the flight clock: %s\n" % e)

    def clock_write(self):
        """Offset, not an absolute stamp: between our updates the instrument's
        clock then keeps running by itself instead of standing still."""
        if self.anchor is None:
            return
        offset = (self.anchor + self.flown) - time.time()
        try:
            tmp = self.ts_path + ".new"
            with open(tmp, "w") as f:
                f.write("%.3f\n" % offset)
            os.replace(tmp, self.ts_path)      # never a half-written file
        except OSError as e:
            sys.stderr.write("clock update failed: %s\n" % e)

    def clock_tick(self):
        with self.clock_lock:
            now = time.monotonic()
            if self.last_mono is not None and not self.paused:
                self.flown += (now - self.last_mono) * self.rate
            self.last_mono = now
            self.clock_write()

    def clock_command(self, verb, arg):
        """Keep the clock with the replay: speed it up, or stop it dead."""
        self.clock_tick()                       # bank what elapsed at the old rate
        with self.clock_lock:
            if verb == "rate":
                try:
                    self.rate = max(0.5, min(10.0, float(arg)))
                except (TypeError, ValueError):
                    return
            elif verb == "pause":
                self.paused = True
            elif verb == "play":
                self.paused = False

    def clock_at(self, epoch):
        """Put the clock where the instrument says the replay actually is.

        Cheaper than it looks: while the flight simply plays, this agrees with
        what the clock had already worked out, so it changes nothing. It earns
        its keep after a catch-up, when the instrument has covered an hour of
        flight in a few seconds and our own arithmetic would still be crawling.
        """
        if self.anchor is None:
            return
        with self.clock_lock:
            self.flown = epoch - self.anchor
            self.last_mono = time.monotonic()
            self.clock_write()

    def clock_seek(self, epoch):
        """Put the clock where the scrub put the flight."""
        if self.anchor is None:
            return
        with self.clock_lock:
            self.flown = epoch - self.anchor
            self.last_mono = time.monotonic()
            self.clock_write()

    def jump_target(self, seconds):
        """Where a '+30s' lands, counted from wherever the flight is going --
        not from where it is. A catch-up takes a moment, and during it the
        instrument still reports the old position, so counting from that would
        make four quick taps on +1m add up to about one."""
        here = self.position()
        if here is None or FLIGHT_T1 is None:
            return None
        base = max(here, self.pending or 0)
        return min(FLIGHT_T1, base + seconds)

    def position(self):
        """Where the replay is, as a moment in the flight."""
        if self.anchor is None:
            return None
        with self.clock_lock:
            return self.anchor + self.flown

    def start(self):
        run = os.path.join(self.work, "run")
        shutil.copytree(RESCPY, run)

        # Files a returning visitor gets back. Copied whole, over the demo's
        # own defaults: on the first visit those defaults are what the app
        # saves, so from then on the profile carries them too.
        self.restored = []

        if os.path.isdir(MAPS):
            try:
                os.symlink(os.path.abspath(MAPS), os.path.join(run, "maps"))
            except OSError as e:
                sys.stderr.write("could not link the maps: %s\n" % e)

        # Lay the demo's task over whatever ships in rescpy: the flight is in
        # Brazil, and the shipped default is a task somewhere else entirely.
        if TASK:
            src = os.path.join(TASKDIR, TASK)
            if os.path.isfile(src):
                shutil.copy2(src, os.path.join(run, "defaultTask.mtk"))
            else:
                sys.stderr.write("task %s not found in %s\n" % (TASK, TASKDIR))

        cfg = os.path.join(self.work, "config")
        os.makedirs(cfg, exist_ok=True)

        # Every session starts on a blank config, so nothing is selected and the
        # map draws no airspace at all even though the files are right there.
        # Seed the one setting that turns it on. QSettings writes this file
        # itself on a desktop build -- organisation and application name come
        # from ApplicationManager::init.
        if AIRSPACE and os.path.exists(os.path.join(run, "airspace", AIRSPACE)):
            os.makedirs(os.path.join(cfg, "Techswarm"), exist_ok=True)
            with open(os.path.join(cfg, "Techswarm", "VarioQt2.conf"), "w") as f:
                f.write("[navigation]\nAirspaces=%s\n" % AIRSPACE)
                f.write("\n[TimezoneManager]\nTimezoneName=%s\n" % TZNAME)

        pd = profile_dir(self.profile)
        if pd and os.path.isdir(pd):
            for name, dest in (("VarioQt2.conf", os.path.join(cfg, "Techswarm", "VarioQt2.conf")),
                               ("defaultTask.mtk", os.path.join(run, "defaultTask.mtk"))):
                src = os.path.join(pd, name)
                if os.path.isfile(src):
                    try:
                        os.makedirs(os.path.dirname(dest), exist_ok=True)
                        shutil.copy2(src, dest)
                        self.restored.append(name)
                    except OSError as e:
                        sys.stderr.write("could not restore %s: %s\n" % (name, e))
            if self.restored:
                sys.stderr.write("restored %s for %s\n"
                                 % (", ".join(self.restored), self.profile[:8]))
        elif AIRSPACE:
            sys.stderr.write("airspace file %s not found; map will show none\n" % AIRSPACE)
        os.mkfifo(self.fifo)

        # ALSA writes the mixer output straight into the FIFO; no /dev/snd, no
        # snd-aloop, so this works on a headless server and inside a container.
        with open(os.path.join(self.work, ".asoundrc"), "w") as f:
            f.write('pcm.!default {\n    type file\n    slave.pcm "null"\n'
                    '    file "%s"\n    format "raw"\n}\n' % self.fifo)

        # Open the read end first, and non-blocking. Opening a FIFO for write
        # blocks until a reader exists, so ALSA would otherwise hang inside
        # snd_pcm_open -- and the bridge would sit waiting for a sim port that
        # never opens, each side waiting for the other.
        self.afd = os.open(self.fifo, os.O_RDONLY | os.O_NONBLOCK)

        # A pipe is a buffer, and a full one is latency: Linux defaults to
        # 64 KB, which at 48 kHz mono int16 is 0.68 s of sound sitting between
        # the instrument and the browser while the picture arrives live. Shrink
        # it to ~0.17 s. Back-pressure is preserved -- a smaller pipe blocks the
        # writer sooner, which is the point -- and shrinking never needs
        # privilege (only growing past pipe-max-size does).
        try:
            fcntl.fcntl(self.afd, getattr(fcntl, "F_SETPIPE_SZ", 1031), 16384)
        except OSError as e:
            sys.stderr.write("could not shrink audio pipe: %s\n" % e)

        env = dict(os.environ,
                   HOME=self.work,
                   XDG_CONFIG_HOME=os.path.join(self.work, "config"),
                   QT_QPA_PLATFORM="offscreen",
                   QT_QPA_FONTDIR=os.path.join(run, "resources", "fonts"))

        # Start the instrument's clock at the flight's own time, so the time
        # box, the task gates and anything else that asks the system what time
        # it is get the answer the device would have given. Only the clock is
        # faked; the monotonic one Qt schedules timers on is left alone, or the
        # replay and the audio pacing would drift with it.
        env["TZ"] = TZNAME          # the instrument does this for itself on the
        if FLIGHT_CLOCK and os.path.exists(FAKETIME):   # device; the desktop
            self.clock_write()                          # build compiles it out
            env["LD_PRELOAD"] = FAKETIME
            env["FAKETIME_TIMESTAMP_FILE"] = self.ts_path
            env["FAKETIME_NO_CACHE"] = "1"
            env["FAKETIME_DONT_FAKE_MONOTONIC"] = "1"
        elif FLIGHT_CLOCK:
            sys.stderr.write("libfaketime missing at %s; the instrument will "
                             "show server time\n" % FAKETIME)
        self.proc = subprocess.Popen(
            [os.path.abspath(BIN), "-platform", "offscreen",
             "--sim", str(self.port), "--flight", FLIGHT,
             "--line", str(START_LINE), "--ui", self.ui],
            cwd=run, env=env,
            stdout=subprocess.DEVNULL,
            # Discarding the instrument's own diagnostics leaves the bridge
            # flying blind: a session can fail to load its airspace, its mixer
            # or its layout and the log shows nothing but "session ended".
            # VARIOQT_LOG=1 puts them in the journal alongside the bridge's.
            stderr=(None if os.environ.get("VARIOQT_LOG") else subprocess.DEVNULL))

        # the listener appears a beat after the process does
        for _ in range(100):
            if self.proc.poll() is not None:
                raise RuntimeError("VarioQt exited during start-up")
            try:
                s = socket.create_connection(("127.0.0.1", self.port), 0.25)
                # The connect timeout stays on the socket, and every later recv
                # inherits it -- so a frame that takes longer than 250 ms (far
                # likelier on a single core) would raise socket.timeout and kill
                # the reader. Clear it: reads here are meant to block.
                s.settimeout(None)
                s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                self.sock = s
                return
            except OSError:
                time.sleep(0.1)
        raise RuntimeError("VarioQt never opened its sim port")

    def save_settings(self):
        """Keep what the visitor changed. Last one to leave wins -- two tabs
        share one profile, which is the agreed behaviour, not an oversight."""
        pd = profile_dir(self.profile)
        if not pd or not self.save_profile:
            return
        pairs = ((os.path.join(self.work, "config", "Techswarm", "VarioQt2.conf"),
                  "VarioQt2.conf"),
                 (os.path.join(self.work, "run", "defaultTask.mtk"), "defaultTask.mtk"))
        total = sum(os.path.getsize(src) for src, _ in pairs if os.path.isfile(src))
        if total > PROFILE_MAX_BYTES:
            sys.stderr.write("profile %s is %d bytes, not saving\n"
                             % (self.profile[:8], total))
            return
        try:
            os.makedirs(pd, exist_ok=True)
            for src, name in pairs:
                if os.path.isfile(src):
                    tmp = os.path.join(pd, name + ".new")
                    shutil.copy2(src, tmp)
                    os.replace(tmp, os.path.join(pd, name))
            os.utime(pd, None)          # touch, so the sweep counts from now
        except OSError as e:
            sys.stderr.write("could not save profile %s: %s\n" % (self.profile[:8], e))

    def flush_settings(self):
        """Ask the instrument to write out what it only writes when shutting
        down. It is about to be killed -- a clean exit would take the better
        part of twenty seconds on two thread joins -- so nothing it is still
        holding would otherwise survive."""
        conf = os.path.join(self.work, "config", "Techswarm", "VarioQt2.conf")
        try:
            before = os.path.getmtime(conf)
        except OSError:
            before = 0
        try:
            self.sock.sendall(b"save\n")
        except (OSError, AttributeError):
            return
        deadline = time.time() + 1.0
        while time.time() < deadline:
            try:
                if os.path.getmtime(conf) != before:
                    return
            except OSError:
                pass
            time.sleep(0.02)
        sys.stderr.write("settings flush timed out for port %d\n" % self.port)

    def stop(self):
        self.alive = False
        if self.profile and self.save_profile:
            self.flush_settings()
        self.save_settings()

        # Say how the instrument died. Without this a crash and a clean exit
        # look identical from here -- the socket just closes and the browser
        # reports 1006 -- which is no way to chase a fault.
        if self.proc:
            rc = self.proc.poll()
            if rc is not None and rc < 0:
                sys.stderr.write("VarioQt on port %d was killed by signal %d\n"
                                 % (self.port, -rc))
            elif rc:
                sys.stderr.write("VarioQt on port %d exited with code %d\n"
                                 % (self.port, rc))

        # Keep any crash report: the work tree is about to be deleted.
        src = os.path.join(self.work, "run", "crash")
        if os.path.isdir(src):
            for name in os.listdir(src):
                try:
                    os.makedirs(CRASHDIR, exist_ok=True)
                    shutil.copy2(os.path.join(src, name), os.path.join(CRASHDIR, name))
                    sys.stderr.write("kept crash report %s\n" % name)
                except OSError as e:
                    sys.stderr.write("could not keep %s: %s\n" % (name, e))
        for closer in (lambda: self.sock and self.sock.close(),
                       lambda: self.afd is not None and os.close(self.afd)):
            try: closer()
            except OSError: pass
        if self.proc and self.proc.poll() is None:
            # SIGKILL on purpose: a clean exit waits ~19s on two thread sleeps
            # (InputThread and AirSpaceThread), and nothing here needs saving.
            self.proc.kill()
            try: self.proc.wait(5)
            except subprocess.TimeoutExpired: pass
        shutil.rmtree(self.work, ignore_errors=True)


def flight_clock():
    """The GPS date and time the replay starts at.

    On the instrument the clock is the GPS clock: TimeManager calls
    settimeofday() with the fix. A desktop build compiles that out, so every
    clock in the simulator -- the time box, the task gates, the flight log --
    reads the server's wall time instead, which is years away from the flight.
    Rather than teach two dozen call sites to ask a different clock, give the
    process the clock the device would have had.
    """
    try:
        with open(FLIGHT, errors="ignore") as f:
            for i, ln in enumerate(f, 1):
                if i < START_LINE:
                    continue
                if not (ln.startswith("$GNRMC") or ln.startswith("$GPRMC")):
                    continue
                p = ln.split(",")
                if len(p) > 9 and p[2] == "A" and len(p[1]) >= 6 and len(p[9]) == 6:
                    t, d = p[1], p[9]
                    return "20%s-%s-%s %s:%s:%s" % (d[4:6], d[2:4], d[0:2],
                                                    t[0:2], t[2:4], t[4:6])
    except OSError as e:
        sys.stderr.write("cannot read the flight clock: %s\n" % e)
    return None


def flight_index():
    """Line numbers against flight time, so a slider position means something.

    Read once at startup: the log is a quarter of a million lines and every
    session would otherwise pay for the scan. Sampled rather than complete, but
    finely: this log carries position about once a second, so every fifth fix
    puts the entries a few seconds apart -- close enough to drop onto a start
    gate by its clock time.
    """
    idx = []
    try:
        n = 0
        with open(FLIGHT, errors="ignore") as f:
            for line, ln in enumerate(f, 1):
                if not (ln.startswith("$GNRMC") or ln.startswith("$GPRMC")):
                    continue
                p = ln.split(",")
                if len(p) < 10 or p[2] != "A" or len(p[1]) < 6 or len(p[9]) != 6:
                    continue
                n += 1
                if n % 5 and idx:
                    continue
                t, d = p[1], p[9]
                try:
                    ep = calendar.timegm((2000 + int(d[4:6]), int(d[2:4]), int(d[0:2]),
                                          int(t[0:2]), int(t[2:4]), int(float(t[4:])),
                                          0, 0, 0))
                except ValueError:
                    continue
                idx.append((line, ep))
    except OSError as e:
        sys.stderr.write("cannot index the flight: %s\n" % e)
    return idx


FLIGHT_CLOCK = flight_clock()
FLIGHT_INDEX = flight_index()
FLIGHT_T0    = FLIGHT_INDEX[0][1] if FLIGHT_INDEX else None
FLIGHT_T1    = FLIGHT_INDEX[-1][1] if FLIGHT_INDEX else None


def flight_tz_offset():
    """Seconds east of UTC where and when the flight happened.

    Worked out for the flight's own date, not today's: Brazil still kept summer
    time in early 2019, so asking what the offset is now would put the whole
    replay an hour out.
    """
    if FLIGHT_T0 is None:
        return 0
    try:
        from datetime import datetime, timezone
        from zoneinfo import ZoneInfo
        when = datetime.fromtimestamp(FLIGHT_T0, timezone.utc).astimezone(ZoneInfo(TZNAME))
        return int(when.utcoffset().total_seconds())
    except Exception as e:
        sys.stderr.write("cannot resolve %s, times will be UTC: %s\n" % (TZNAME, e))
        return 0


TZ_OFFSET = flight_tz_offset()


def epoch_for_line(line):
    """When the flight was at a log line -- the inverse of line_for_epoch."""
    if not FLIGHT_INDEX:
        return None
    lo, hi = 0, len(FLIGHT_INDEX) - 1
    while lo < hi:
        mid = (lo + hi) // 2
        if FLIGHT_INDEX[mid][0] < line:
            lo = mid + 1
        else:
            hi = mid
    return FLIGHT_INDEX[lo][1]


def line_for_epoch(ep):
    """The log line closest to a moment in the flight."""
    lo, hi = 0, len(FLIGHT_INDEX) - 1
    while lo < hi:
        mid = (lo + hi) // 2
        if FLIGHT_INDEX[mid][1] < ep:
            lo = mid + 1
        else:
            hi = mid
    return FLIGHT_INDEX[lo][0]


class Pool:
    def __init__(self, size):
        self.size, self.used, self.lock = size, {}, threading.Lock()
        self.next_port = 5900

    def acquire(self, ui=None, profile=None):
        with self.lock:
            if len(self.used) >= self.size:
                return None
            while self.next_port in self.used:
                self.next_port += 1
            port = self.next_port
            self.next_port += 1
            sess = Session(port, ui, profile)
            self.used[port] = sess
            return sess

    def release(self, sess):
        with self.lock:
            self.used.pop(sess.port, None)

    def shutdown(self):
        """Take the instances down with us. Without this a bridge that is
        restarted leaves its VarioQt children holding their ports, and the next
        start cannot bind them."""
        with self.lock:
            sessions = list(self.used.values())
            self.used.clear()
        for sess in sessions:
            try: sess.stop()
            except Exception: pass

POOL = Pool(MAX_SESSIONS)
sweep_profiles()


# ---------------------------------------------------------------------------
# websocket (RFC 6455, the subset this needs)
# ---------------------------------------------------------------------------
def ws_frame(payload, opcode=0x2):
    """Server -> client. Never masked."""
    n, out = len(payload), bytearray([0x80 | opcode])
    if   n < 126:   out.append(n)
    elif n < 65536: out.append(126); out += struct.pack(">H", n)
    else:           out.append(127); out += struct.pack(">Q", n)
    return bytes(out) + payload


def ws_read(sock):
    """Client -> server. Returns (opcode, payload) or None when it closes."""
    def want(n):
        b = b""
        while len(b) < n:
            c = sock.recv(n - len(b))
            if not c: return None
            b += c
        return b
    h = want(2)
    if not h: return None
    opcode, masked, n = h[0] & 0x0f, h[1] & 0x80, h[1] & 0x7f
    if   n == 126: n = struct.unpack(">H", want(2))[0]
    elif n == 127: n = struct.unpack(">Q", want(8))[0]
    key = want(4) if masked else b"\0\0\0\0"
    body = want(n) if n else b""
    if body is None: return None
    if masked:
        body = bytes(b ^ key[i % 4] for i, b in enumerate(body))
    return opcode, body


def changed_spans(old, new, gap=16):
    """Byte ranges that differ, merging runs closer together than `gap`.

    The panel is one bit deep and mostly still, so a repaint usually touches a
    handful of rows. Sending those spans keeps a frame in the tens of bytes
    without asking the browser to inflate anything.
    """
    spans, i, n = [], 0, len(new)
    while i < n:
        if old[i] == new[i]:
            i += 1
            continue
        j = i
        run_end = i
        while j < n:
            if old[j] != new[j]:
                run_end = j
            elif j - run_end > gap:
                break
            j += 1
        spans.append((i, run_end + 1))
        i = run_end + 1
    return spans


# ---------------------------------------------------------------------------
# one browser <-> one instance
# ---------------------------------------------------------------------------
def pump(ws, sess):
    """Own the session for as long as the socket lives."""
    lock = threading.Lock()
    state = {"cur": None, "sent": None, "geom": None, "run": True}

    def send(payload):
        with lock:
            try: ws.sendall(ws_frame(payload))
            except OSError: state["run"] = False

    def read_exact(sock, n):
        b = b""
        while len(b) < n:
            c = sock.recv(n - len(b))
            if not c: return None
            b += c
        return b

    def video():
        """Rebuild each frame here, then send the browser only what moved."""
        while state["run"]:
            h = read_exact(sess.sock, 5)
            if not h: break
            typ, n = chr(h[0]), struct.unpack(">I", h[1:5])[0]
            body = read_exact(sess.sock, n) if n else b""
            if body is None: break

            if typ == "L":
                line = struct.unpack(">I", body)[0]
                ep = epoch_for_line(line)
                if ep is not None:
                    sess.clock_at(ep)
                    if sess.pending is not None and ep >= sess.pending - 1:
                        sess.pending = None
                continue

            if typ == "H":
                w, ht, bpl = struct.unpack(">III", body)
                # Geometry can change mid-session: choosing a landscape layout
                # swaps the panel's axes. Everything held about the old shape --
                # the frame we are tracking and the one the page last saw -- is
                # the wrong size now, so start again from a full frame.
                if state.get("geom") not in (None, (w, ht, bpl)):
                    sys.stderr.write("panel is now %dx%d\n" % (w, ht))
                    state["cur"] = None
                    state["sent"] = None
                state["geom"] = (w, ht, bpl)
                send(b"H" + body)
            elif typ == "F":
                # [stamp:4][flags:1][qCompress] -- the stamp is when the panel
                # was drawn, and it is carried through to the browser so the
                # page can present frames evenly instead of as they land.
                stamp = body[0:4]
                flags = body[4]
                # bit 0: whole frame rather than a diff. bit 1: caused by a
                # button, so the page should show it at once instead of
                # putting it through the smoothing buffer.
                urgent = bytes([flags & 2])
                blob  = zlib.decompress(body[9:])      # Qt prefixes 4 bytes
                if (flags & 1) or state["cur"] is None:
                    state["cur"] = bytearray(blob)
                else:
                    # A Python loop over every byte of the panel, ten times a
                    # second, competes with the audio thread for the GIL and
                    # lands the jitter straight in the picture. One big integer
                    # XOR does the same work in C.
                    n = len(blob)
                    cur = int.from_bytes(state["cur"], "big") ^ int.from_bytes(blob, "big")
                    state["cur"] = bytearray(cur.to_bytes(n, "big"))
                if state["sent"] is None:
                    state["sent"] = bytes(state["cur"])
                    send(b"K" + stamp + urgent + state["sent"])  # one full frame to start
                else:
                    spans = changed_spans(state["sent"], state["cur"])
                    if spans:
                        msg = bytearray(b"P") + stamp + urgent
                        for a, b in spans:
                            msg += struct.pack(">IH", a, b - a)
                            msg += bytes(state["cur"][a:b])
                        send(bytes(msg))
                        state["sent"] = bytes(state["cur"])
        state["run"] = False

    def guarded(name, fn):
        """Report a stream that stops unexpectedly, and stay quiet about the
        one that stops because the session is being torn down -- stop() closes
        the descriptors out from under these threads by design."""
        def run():
            try:
                fn()
            except Exception as e:
                if state["run"]:
                    sys.stderr.write("%s thread stopped: %s: %s\n"
                                     % (name, type(e).__name__, e))
                state["run"] = False
        return run

    def audio():
        """Draining this is also what paces the instrument's sound thread; see
        the module header. The descriptor is already open (non-blocking) --
        Session.start had to do that before spawning."""
        fd = sess.afd
        if fd is None: return
        RATE = 48000 * 2                                # bytes per second, mono int16

        # The instrument has been running since sess.start(): it replays the
        # flight up to the start line, and everything it sounded on the way is
        # still in the pipe. Playing that first would put the audio permanently
        # behind the picture, so throw it away and start from now.
        while True:
            try:
                if not os.read(fd, 65536): break
            except (BlockingIOError, OSError):
                break
        t0, total = time.time(), 0
        while state["run"]:
            # Pace the drain at 48 kHz. This is the only thing keeping the
            # instrument's sound thread at real time: ALSA's null slave does
            # not rate-limit, so a reader that empties the FIFO as fast as it
            # fills lets the app generate audio as fast as the CPU allows.
            # Reading slowly fills the pipe and blocks the writer, which is
            # exactly what a sound card does.
            behind = (total / RATE) - (time.time() - t0)
            if behind > 0:
                time.sleep(min(behind, 0.02))
            elif behind < -0.20:
                # Pacing against a running total is only a ceiling on the average:
                # while the instrument is silent it writes nothing, the total falls
                # behind the clock, and that deficit becomes credit to send the next
                # burst as fast as the socket takes it. The browser then holds half a
                # second of audio it has not played yet, which is exactly the lag
                # between the sound and the picture. Forget the deficit instead, so
                # the drain is smooth from here rather than owed a catch-up.
                t0, total = time.time(), 0
            r, _, _ = select.select([fd], [], [], 0.5)
            if not r: continue
            try:
                d = os.read(fd, 1920)                   # 20 ms at 48 kHz mono
            except BlockingIOError:
                continue
            except OSError:
                break
            if d:
                total += len(d)
                send(b"A" + d)

    def clock():
        """The instrument's own clock, nudged four times a second, and the
        progress the page draws its slider from."""
        last_sent = 0.0
        while state["run"]:
            sess.clock_tick()
            pos = sess.position()
            if pos is not None and FLIGHT_T1 and time.time() - last_sent > 0.5:
                last_sent = time.time()
                # Elapsed for the slider's geometry, plus the flight's own
                # start and its timezone, so the page can label the bar with the
                # time the pilot's watch showed rather than a count from zero.
                send(b"S" + struct.pack(">IIIi",
                                        max(0, int((pos - FLIGHT_T0) * 1000)),
                                        int((FLIGHT_T1 - FLIGHT_T0) * 1000),
                                        int(FLIGHT_T0),
                                        TZ_OFFSET))
            time.sleep(0.25)

    tc = threading.Thread(target=guarded("clock", clock), daemon=True); tc.start()
    tv = threading.Thread(target=guarded("video", video), daemon=True); tv.start()
    ta = threading.Thread(target=guarded("audio", audio), daemon=True); ta.start()

    # "down"/"up" are the button edges; the instrument times them itself, so
    # the long press and the auto-repeat behave as they do on the real case.
    ALLOWED = ("down", "up", "key", "hold", "rate", "pause", "play", "seek", "ff",
               "skip", "reset", "save")
    why, t_start = "?", time.time()
    try:
        while state["run"]:
            m = ws_read(ws)
            if m is None:
                why = "client closed the socket"
                break
            opcode, body = m
            if opcode == 0x8:
                why = "client sent close"
                break
            if opcode not in (0x1, 0x2): continue
            cmd = body.decode("utf-8", "replace").strip()
            # Whitelist: this reaches a process that can open files and shell
            # out, so nothing unrecognised is forwarded.
            parts = cmd.split(" ")
            verb = parts[0].lower()
            if verb not in ALLOWED:
                continue
            if verb in ("rate", "pause", "play"):
                sess.clock_command(verb, parts[1] if len(parts) > 1 else None)
            if verb == "reset":
                # Throw the settings away and stop this session writing them
                # back on the way out, or leaving would simply restore them.
                pd = profile_dir(sess.profile)
                if pd:
                    shutil.rmtree(pd, ignore_errors=True)
                sess.save_profile = False
                sys.stderr.write("settings reset for %s\n"
                                 % ((sess.profile or "-")[:8]))
                continue

            if verb in ("seek", "skip"):
                # The page scrubs in fractions of the flight and steps in
                # seconds; only here is it known which log line either means.
                if not FLIGHT_INDEX or FLIGHT_T1 is None:
                    continue
                if verb == "skip":
                    try:
                        target = sess.jump_target(float(parts[1]))
                    except (IndexError, ValueError):
                        continue
                    if target is None:
                        continue
                else:
                    try:
                        frac = min(1.0, max(0.0, float(parts[1])))
                    except (IndexError, ValueError):
                        continue
                    target = FLIGHT_T0 + frac * (FLIGHT_T1 - FLIGHT_T0)

                # Forward only. Going back means starting the log again and
                # re-flying it, because the instrument cannot un-see what it has
                # been told -- so it is refused rather than done slowly.
                here = sess.position()
                if here is not None and target <= max(here, sess.pending or 0) + 1:
                    continue
                sess.pending = target
                # Wind the flight forward rather than dropping the instrument
                # somewhere new: it arrives with its trail, thermal map, task
                # and contest built from the flight it actually saw. It reports
                # its own position as it goes, so the clock and the bar follow.
                cmd = "ff %d" % line_for_epoch(target)
            try: sess.sock.sendall((cmd + "\n").encode("ascii", "ignore"))
            except OSError:
                why = "sim socket gone"
                break
    except Exception as e:
        why = "%s: %s" % (type(e).__name__, e)
    finally:
        sys.stderr.write("session on port %d ended after %.1fs: %s\n"
                         % (sess.port, time.time() - t_start, why))
        state["run"] = False
        sess.stop()
        POOL.release(sess)


# ---------------------------------------------------------------------------
# http + upgrade, on a plain socket
#
# Deliberately not http.server. Serving the page with http.server and
# then taking its socket over for the WebSocket means two layers own the same
# descriptor -- its buffered reader, its keep-alive bookkeeping, its idea of
# when the response is finished -- and that is exactly the sort of thing that
# works for a lenient client and fails for a browser. Everything below is bytes
# this file wrote.
# ---------------------------------------------------------------------------
CTYPES = {".html": "text/html; charset=utf-8",
          ".js":   "application/javascript",
          ".css":  "text/css",
          ".ico":  "image/x-icon",
          ".webp": "image/webp",
          ".png":  "image/png",
          ".svg":  "image/svg+xml"}


def http_send(conn, status, body=b"", ctype="text/plain; charset=utf-8", extra=""):
    conn.sendall(("HTTP/1.1 %s\r\n"
                  "Content-Type: %s\r\n"
                  "Content-Length: %d\r\n"
                  "Cache-Control: no-store\r\n"
                  "Connection: close\r\n%s\r\n" % (status, ctype, len(body), extra)).encode()
                 + body)


def serve(conn, addr):
    sess = None
    conn.settimeout(20)
    try:
        head = b""
        while b"\r\n\r\n" not in head:
            d = conn.recv(4096)
            if not d:
                return
            head += d
            if len(head) > 65536:
                return
        lines = head.split(b"\r\n\r\n", 1)[0].decode("latin-1").split("\r\n")
        if not lines or len(lines[0].split(" ")) < 2:
            return
        path = lines[0].split(" ")[1]
        hdr = {}
        for line in lines[1:]:
            if ": " in line:
                k, v = line.split(": ", 1)
                hdr[k.lower()] = v

        if hdr.get("upgrade", "").lower() != "websocket":
            # Strip the query before deciding what was asked for: "/?ui=..."
            # is still the index, and testing the raw path first made it a 404.
            path = path.split("?")[0]
            path = "index.html" if path in ("/", "") else path.lstrip("/")
            full = os.path.normpath(os.path.join(WEB, path))
            if not full.startswith(WEB) or not os.path.isfile(full):
                http_send(conn, "404 Not Found", b"not found")
                return
            body = open(full, "rb").read()

            # The id is minted with the page, so the socket that follows carries
            # it. HttpOnly because nothing in the page needs to read it -- the
            # browser sends it on the upgrade by itself. No Secure flag while
            # this is served over plain HTTP; add one behind TLS.
            extra = ""
            if path == "index.html" and not cookie_id(hdr.get("cookie")):
                extra = ("Set-Cookie: vqsim=%s; Path=/; Max-Age=%d; "
                         "SameSite=Lax; HttpOnly\r\n"
                         % (secrets.token_hex(16), PROFILE_MAX_AGE))
            http_send(conn, "200 OK", body,
                      CTYPES.get(os.path.splitext(full)[1], "application/octet-stream"),
                      extra)
            return

        key = hdr.get("sec-websocket-key")
        if not key:
            http_send(conn, "400 Bad Request", b"missing key")
            return
        sys.stderr.write("--- upgrade from %s ---\n" % addr[0])
        for k, v in hdr.items():
            sys.stderr.write("    %s: %s\n" % (k, v[:120]))

        accept = base64.b64encode(
            hashlib.sha1((key + WS_GUID).encode()).digest()).decode()
        resp = ("HTTP/1.1 101 Switching Protocols\r\n"
                "Upgrade: websocket\r\n"
                "Connection: Upgrade\r\n"
                "Sec-WebSocket-Accept: %s\r\n\r\n" % accept)

        # A layout is chosen per session, because the instrument reads it once
        # when it builds the UI -- selecting one in the menu saves the setting
        # and takes effect on the next start, exactly as on the device. Only
        # files that actually exist are accepted; this string becomes an
        # argument to a process.
        want_ui = None
        if "?" in path:
            for part in path.split("?", 1)[1].split("&"):
                if part.startswith("ui="):
                    cand = part[3:]
                    if cand and cand.replace(".", "").replace("_", "").isalnum():
                        if os.path.isfile(os.path.join(RESCPY, "ui", cand + ".xml")):
                            want_ui = cand + ".xml"
                        else:
                            sys.stderr.write("unknown layout requested: %r\n" % cand)

        sess = POOL.acquire(want_ui, cookie_id(hdr.get("cookie")))
        if sess is None:
            conn.sendall(resp.encode())
            try:
                conn.sendall(ws_frame(b"Ebusy", opcode=0x1))
                # Close properly, with a reason. Dropping the socket instead
                # gives the browser 1006 -- the same code a crash gives -- so a
                # simulator that is merely busy looks like a broken one.
                conn.sendall(ws_frame(struct.pack(">H", 1013) + b"all instances in use",
                                      opcode=0x8))
            except OSError:
                pass
            sys.stderr.write("refused %s: all %d instances in use\n"
                             % (addr[0], MAX_SESSIONS))
            return
        try:
            sess.start()
        except Exception as e:
            sys.stderr.write("session start failed: %s\n" % e)
            http_send(conn, "503 Service Unavailable", b"simulator failed to start")
            return

        conn.sendall(resp.encode())
        conn.settimeout(None)          # the pump blocks on purpose
        pump(conn, sess)
    except Exception as e:
        sys.stderr.write("connection from %s failed: %s: %s\n" % (addr[0], type(e).__name__, e))
    finally:
        # The instance belongs to the connection. Letting pump() return without
        # this leaves VarioQt running and the pool slot taken for the lifetime
        # of the bridge: two visits and the simulator is full for everyone,
        # while the orphans keep burning CPU the live session needs.
        if sess is not None:
            try: sess.stop()
            except Exception as e:
                sys.stderr.write("session stop failed: %s\n" % e)
            POOL.release(sess)
        try: conn.close()
        except OSError: pass


def main():
    for p, what in ((BIN, "VarioQt binary"), (RESCPY, "rescpy"), (FLIGHT, "flight log")):
        if not os.path.exists(p):
            sys.exit("missing %s: %s" % (what, p))

    atexit.register(POOL.shutdown)
    for sig in (signal.SIGINT, signal.SIGTERM):
        signal.signal(sig, lambda *_: (POOL.shutdown(), sys.exit(0)))

    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("0.0.0.0", PORT))
    srv.listen(16)
    print("bridge on :%d  max %d session(s)  flight=%s"
          % (PORT, MAX_SESSIONS, os.path.basename(FLIGHT)), flush=True)
    while True:
        try:
            conn, addr = srv.accept()
        except KeyboardInterrupt:
            break
        except OSError:
            continue
        conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        threading.Thread(target=serve, args=(conn, addr), daemon=True).start()


if __name__ == "__main__":
    main()
