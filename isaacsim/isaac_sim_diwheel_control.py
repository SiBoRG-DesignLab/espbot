# isaac_sim_diwheel_control.py
#
# Drives the simulated two-wheel robot from a student's transmitter (through
# the SimRX board on USB) or from the keyboard. Paste into Isaac Sim's Script
# Editor (Window > Script Editor) and press Run. Run isaac_sim_robot_setup.py
# once first.
#
# The simulated robot behaves like the real one: the "robot brain" below is
# DiwheelRX.ino's loop() translated to Python, with the same constants
# (arcade mix with TURN_SCALE, 150 ms ramp, slow mode on the stick press,
# Button 1/2 actions, 250 ms link failsafe). SimRX only relays packets, so a
# behaviour change goes here, not in the firmware. A transmitter that drives
# this twin correctly drives the real robot the same way.
#
#   INPUT_SOURCE = "tx"        student's transmitter -> BLE -> SimRX -> USB -> here
#   INPUT_SOURCE = "keyboard"  no hardware: the keyboard pretends to be a transmitter
#
# Keyboard (hold keys, like holding the stick):
#   I / K   stick forward / back        J / L   stick left / right
#   U       Button 1                    O       Button 2
#   P       stick press (slow mode)
#   (Not W/A/S/D/Q/E/R/F: those are Isaac Sim viewport and camera hotkeys.)
#
# Re-running is safe: it first stops any earlier run of this script (or of the
# arm package's scripts) in this Isaac Sim session and frees the COM port.
# Stop/Play is fine too: it reconnects to the robot each time Play starts.
#
# To stop it by hand, run:   _update_sub = None; ser.close()

import time
import numpy as np
import carb
import carb.input
import omni.appwindow
import omni.kit.app
import omni.timeline
import omni.usd
from pxr import Usd, UsdPhysics

# ======================= SETTINGS =======================
INPUT_SOURCE = "tx"            # "tx" or "keyboard"

# Serial (INPUT_SOURCE = "tx")
SERIAL_PORT = "COM14"          # Device Manager > Ports (COM & LPT); Linux: "/dev/ttyUSB0" or "/dev/ttyACM0"
BAUD = 115200
# Set to the student's channel (1-99) to switch SimRX to it from here; the
# board saves it and restarts. None = use whatever channel SimRX already has.
CHANNEL = None
ROBOT_TYPE = "diwheel"         # SimRX answers diwheel transmitters

# Robot model ("" = find the Articulation Root automatically)
ROBOT_PRIM_PATH = ""
LEFT_WHEEL_JOINT = "left_wheel_joint"
RIGHT_WHEEL_JOINT = "right_wheel_joint"
# Flip a wheel that turns backwards (same idea as motors[].invert on the robot).
INVERT_LEFT = False
INVERT_RIGHT = False
# Full speed. The robot holds its TT motors at 6 V average: about 120 RPM.
WHEEL_MAX_RPM = 120.0

# ---- Copied from DiwheelRX.ino: keep these the same as the real robot ----
TURN_SCALE = 0.7               # full stick X = 70 % turn rate
RAMP_TIME_S = 0.15             # 0 -> full speed in 150 ms
SLOW_MODE_SCALE = 0.5
LINK_TIMEOUT_MS = 250          # no packets for this long -> wheels stop
SERVO1_POS_A, SERVO1_POS_B = 30.0, 150.0   # degrees; Button 1 toggles, starts at A
SERVO2_POS_A, SERVO2_POS_B = 30.0, 150.0   # degrees; Button 2 toggles, starts at A
# ----------------------------------------------------------------------------

# Optional actuators in the model. None = the model doesn't have it (the
# button logic still runs and shows in the diag line).
# A servo joint's imported pose counts as position A; B is (B - A) degrees
# away from it. Flip the sign with *_DIRECTION if it swings the wrong way.
SERVO1_JOINT = "servo1_joint"
SERVO2_JOINT = None
SERVO1_DIRECTION = 1.0
SERVO2_DIRECTION = 1.0
SERVO_SPEED_DEG_S = 400.0      # a typical hobby servo: ~0.15 s per 60 deg

# Keyboard keys (carb.input names)
KEY_FWD, KEY_BACK, KEY_LEFT, KEY_RIGHT = "I", "K", "J", "L"
KEY_B1, KEY_B2, KEY_SEL = "U", "O", "P"

DIAG = True                    # print a status line once a second
# =========================================================

assert INPUT_SOURCE in ("tx", "keyboard"), 'INPUT_SOURCE must be "tx" or "keyboard"'

# ---------------- Clean up an earlier run in this session ----------------
# The Script Editor's Python keeps running between Run clicks, so an earlier
# run's update loop, keyboard hook and COM port handle are still alive unless
# released here. (Each of these caused a bug in the arm project.)
for _old in ("_update_sub", "_timeline_sub"):
    if _old in globals():
        globals()[_old] = None
try:
    _input.unsubscribe_to_keyboard_events(_keyboard, _keyboard_sub)
except Exception:
    pass
try:
    ser.close()
    print("Closed the serial port left open by a previous run.")
except Exception:
    pass
ser = None

omni.timeline.get_timeline_interface().set_looping(True)
_timeline = omni.timeline.get_timeline_interface()

from isaacsim.core.prims import Articulation


def _as_numpy(x):
    return x.numpy() if hasattr(x, "numpy") else np.asarray(x)


# ---------------- Robot (re)connection ----------------
def _find_robot_path():
    if ROBOT_PRIM_PATH:
        return ROBOT_PRIM_PATH
    stage = omni.usd.get_context().get_stage()
    roots = [p for p in stage.Traverse() if p.HasAPI(UsdPhysics.ArticulationRootAPI)]
    if len(roots) != 1:
        raise RuntimeError(f"found {len(roots)} Articulation Roots "
                           f"{[str(r.GetPath()) for r in roots]}; set ROBOT_PRIM_PATH by hand")
    return str(roots[0].GetPath())


def _joint_prims_by_name(robot_path, names):
    """For the USD fallback: name -> joint prim under the robot's top prim."""
    stage = omni.usd.get_context().get_stage()
    prim = stage.GetPrimAtPath(robot_path)
    while prim.GetParent() and not prim.GetParent().IsPseudoRoot() and str(prim.GetParent().GetPath()) != "/World":
        prim = prim.GetParent()
    out = {}
    for p in Usd.PrimRange(prim, Usd.TraverseInstanceProxies()):
        if p.GetName() in names:
            out[p.GetName()] = p
    return out


robot = None
_wheel_idx = None
_act_idx = []            # dof indices of servo1 / servo2 that exist
_act_keys = []           # matching names: "servo1" / "servo2"
_act_home = None         # their imported positions (rad)
_use_usd_velocity = False
_wheel_prims = {}
_need_home = True


def _connect_robot():
    """Called whenever Play starts. Returns True when the robot is ready."""
    global robot, _wheel_idx, _act_idx, _act_keys, _act_home, _use_usd_velocity, _wheel_prims
    path = _find_robot_path()
    robot = Articulation(path)
    robot.initialize()
    names = list(robot.dof_names)
    missing = [n for n in (LEFT_WHEEL_JOINT, RIGHT_WHEEL_JOINT) if n not in names]
    if missing:
        raise RuntimeError(f"wheel joint(s) {missing} not in this robot. robot.dof_names = {names}")
    _wheel_idx = np.array([robot.get_dof_index(LEFT_WHEEL_JOINT),
                           robot.get_dof_index(RIGHT_WHEEL_JOINT)])
    _act_idx, _act_keys = [], []
    for key, joint in (("servo1", SERVO1_JOINT), ("servo2", SERVO2_JOINT)):
        if joint is None:
            continue
        if joint not in names:
            print(f"Note: {key} joint '{joint}' isn't in this robot (dof_names = {names}); ignoring it.")
            continue
        _act_idx.append(robot.get_dof_index(joint))
        _act_keys.append(key)
    _act_idx = np.array(_act_idx, dtype=int)
    # Home (= position A) is captured only after a real Stop, when PhysX has
    # put every joint back at its imported pose. After a Pause the servos are
    # wherever they were left, so the old home is kept.
    global _need_home
    if len(_act_idx) and (_need_home or _act_home is None or len(_act_home) != len(_act_idx)):
        _act_home = _as_numpy(robot.get_joint_positions())[0][_act_idx].astype(float)
        _need_home = False
    # Velocity targets: the Articulation API if this build has it, else write
    # the USD drive target directly (the same attribute the Property panel edits).
    _use_usd_velocity = not hasattr(robot, "set_joint_velocity_targets")
    if _use_usd_velocity:
        _wheel_prims = _joint_prims_by_name(path, [LEFT_WHEEL_JOINT, RIGHT_WHEEL_JOINT])
        print("This build has no set_joint_velocity_targets(); writing USD drive targets instead.")
    print(f"Robot ready: {path}  wheels {LEFT_WHEEL_JOINT}/{RIGHT_WHEEL_JOINT}"
          + (f"  actuators {_act_keys}" if _act_keys else ""))
    return True


def _apply(wheel_rad_s, act_targets):
    if _use_usd_velocity:
        for name, v in zip((LEFT_WHEEL_JOINT, RIGHT_WHEEL_JOINT), wheel_rad_s):
            UsdPhysics.DriveAPI.Get(_wheel_prims[name], "angular").GetTargetVelocityAttr().Set(
                float(np.degrees(v)))                  # USD angular drives use deg/s
    else:
        robot.set_joint_velocity_targets(np.asarray(wheel_rad_s, dtype=float)[None, :],
                                         joint_indices=_wheel_idx)
    if len(_act_idx):
        robot.set_joint_position_targets(np.asarray(act_targets, dtype=float)[None, :],
                                         joint_indices=_act_idx)


# ---------------- Robot brain (DiwheelRX.ino loop, in Python) ----------------
class Brain:
    def __init__(self):
        self.current = [0.0, 0.0]          # wheel commands, -1..1, after the ramp
        self.slow = False
        self.prev_buttons = 0
        self.servo1_at_b = False
        self.servo2_at_b = False
        self.servo1_deg = SERVO1_POS_A     # commanded angle
        self.servo2_deg = SERVO2_POS_A
        self.servo1_now = SERVO1_POS_A     # where the simulated servo has got to
        self.servo2_now = SERVO2_POS_A

    def handle_buttons(self, btn):
        pressed = btn & ~self.prev_buttons & 0xFF      # rising edges only
        self.prev_buttons = btn
        if pressed & 0x01:                               # Button 1: servo 1
            self.servo1_at_b = not self.servo1_at_b
            self.servo1_deg = SERVO1_POS_B if self.servo1_at_b else SERVO1_POS_A
        if pressed & 0x02:                               # Button 2: servo 2
            self.servo2_at_b = not self.servo2_at_b
            self.servo2_deg = SERVO2_POS_B if self.servo2_at_b else SERVO2_POS_A
        if pressed & 0x04:                               # stick press: slow mode
            self.slow = not self.slow
            print(f"Slow mode {'on' if self.slow else 'off'}")

    def step(self, link_fresh, lx, ly, buttons, dt):
        if not link_fresh:
            self.current = [0.0, 0.0]                    # stopAllMotors()
            self.prev_buttons = 0
        else:
            self.handle_buttons(buttons)
            y = ly / 100.0
            x = lx / 100.0 * TURN_SCALE
            target = [y + x, y - x]                      # arcade mix
            biggest = max(1.0, abs(target[0]), abs(target[1]))
            scale = SLOW_MODE_SCALE if self.slow else 1.0
            step = dt / RAMP_TIME_S
            for i in range(2):
                goal = target[i] / biggest * scale
                self.current[i] += max(-step, min(step, goal - self.current[i]))
        # Servos move at a finite speed, like real ones
        s = SERVO_SPEED_DEG_S * dt
        self.servo1_now += max(-s, min(s, self.servo1_deg - self.servo1_now))
        self.servo2_now += max(-s, min(s, self.servo2_deg - self.servo2_now))

    def flags(self):
        return 0x04 if self.slow else 0                 # telemetry bit2 = slow mode


brain = Brain()

# ---------------- Input: transmitter via SimRX ----------------
_rx = None              # latest P line as a dict
_rx_time = 0.0          # when it arrived
_rx_type = None         # from the "# SimRX channel N, type T" line
_buffer = ""
_last_hash_line = ""
_serial_broken = False
_warned_broken = False
_next_reconnect = 0.0
_next_flags_send = 0.0
_sent_flags = -1
_next_channel_request = 0.0


def _open_serial():
    import serial
    s = serial.Serial()
    s.port = SERIAL_PORT
    s.baudrate = BAUD
    s.timeout = 0
    s.write_timeout = 0
    s.dtr = False      # don't hold the ESP32 in reset / boot mode through
    s.rts = False      # the board's auto-reset circuit
    s.open()
    return s


def _parse_line(line):
    global _rx, _rx_time, _rx_type, _last_hash_line
    if line.startswith("#"):
        if line != _last_hash_line:            # print status changes, not repeats
            print("SimRX:", line[1:].strip())
            _last_hash_line = line
        if "type " in line:
            try:
                _rx_type = line.split("type ", 1)[1].split()[0]
            except IndexError:
                pass
        return
    parts = line.split(",")
    if len(parts) != 10 or parts[0] != "P":
        return                                  # partial or garbled line: skip it
    try:
        v = [int(p) for p in parts[1:]]
    except ValueError:
        return
    _rx = dict(channel=v[0], connected=v[1], age=v[2], seq=v[3],
               lx=v[4], ly=v[5], rx=v[6], ry=v[7], buttons=v[8])
    _rx_time = time.perf_counter()


def _serial_poll(now):
    """Read whatever arrived, keep the newest P line, handle reconnects."""
    global ser, _buffer, _serial_broken, _warned_broken, _next_reconnect, _rx
    if ser is None or _serial_broken:
        if now >= _next_reconnect:
            _next_reconnect = now + 2.0
            try:
                if ser is not None:
                    ser.close()
            except Exception:
                pass
            try:
                ser = _open_serial()
                _serial_broken = False
                _buffer = ""
                _rx = None                     # never drive on a packet from before the drop
                print(f"Serial port {SERIAL_PORT} open.")
                _warned_broken = False
            except Exception as e:
                ser = None
                if not _warned_broken:
                    print(f"Can't open {SERIAL_PORT} ({e}). Retrying every 2 s. Check: SimRX "
                          f"plugged into its COM port, SERIAL_PORT right, Arduino Serial "
                          f"Monitor closed (only one program can hold the port).")
                    _warned_broken = True
        return
    try:
        data = ser.read(ser.in_waiting or 1).decode("ascii", errors="ignore")
    except Exception:
        _serial_broken = True
        _next_reconnect = now + 2.0
        print(f"Lost the serial connection on {SERIAL_PORT}; wheels stop, retrying every 2 s. "
              f"On Windows, also turn off USB power saving for this port (README, Troubleshooting).")
        return
    if data:
        _buffer += data
        while "\n" in _buffer:
            line, _buffer = _buffer.split("\n", 1)
            line = line.strip()
            if line:
                _parse_line(line)
        if len(_buffer) > 1000:
            _buffer = ""


def _serial_write(text):
    global _serial_broken
    if ser is None or _serial_broken:
        return
    try:
        ser.write(text.encode("ascii"))
    except Exception:
        pass   # a full output buffer just drops this message; it's re-sent later


def _serial_housekeeping(now):
    """Telemetry flags back to the TX, and channel/type switching."""
    global _next_flags_send, _sent_flags, _next_channel_request
    f = brain.flags()
    if f != _sent_flags or now >= _next_flags_send:
        _serial_write(f"F {f}\n")
        _sent_flags = f
        _next_flags_send = now + 1.0
    if _rx is None or now < _next_channel_request:
        return
    if _rx_type is not None and _rx_type != ROBOT_TYPE:
        print(f"Switching SimRX to type {ROBOT_TYPE} (it was {_rx_type}); it restarts.")
        _serial_write(f"TYPE {ROBOT_TYPE}\n")
        _next_channel_request = now + 4.0
    elif CHANNEL is not None and _rx["channel"] != CHANNEL:
        print(f"Switching SimRX to channel {CHANNEL} (it was {_rx['channel']}); it restarts.")
        _serial_write(f"CH {CHANNEL}\n")
        _next_channel_request = now + 4.0


def _tx_input(now):
    """-> (link_fresh, lx, ly, buttons, status text)"""
    _serial_poll(now)
    _serial_housekeeping(now)
    if ser is None or _serial_broken:
        return False, 0, 0, 0, "SimRX not open"
    if _rx is None or now - _rx_time > 0.5:
        return False, 0, 0, 0, "SimRX silent (wrong port? board not running?)"
    if not _rx["connected"]:
        return False, 0, 0, 0, f"waiting for TX on channel {_rx['channel']}"
    if _rx["age"] >= LINK_TIMEOUT_MS:
        return False, 0, 0, 0, f"TX connected, no packets for {_rx['age']} ms"
    return True, _rx["lx"], _rx["ly"], _rx["buttons"], f"TX ch {_rx['channel']} seq {_rx['seq']:3d}"


# ---------------- Input: keyboard ----------------
_held = set()


def _on_keyboard_event(event, *args):
    # event.input arrives as a plain string on 6.2, an enum on other builds
    key = getattr(event.input, "name", event.input)
    if event.type == carb.input.KeyboardEventType.KEY_PRESS:
        _held.add(key)
    elif event.type == carb.input.KeyboardEventType.KEY_RELEASE:
        _held.discard(key)
    return True


def _keyboard_input(now):
    lx = 100 * ((KEY_RIGHT in _held) - (KEY_LEFT in _held))
    ly = 100 * ((KEY_FWD in _held) - (KEY_BACK in _held))
    buttons = (1 if KEY_B1 in _held else 0) | (2 if KEY_B2 in _held else 0) | (4 if KEY_SEL in _held else 0)
    return True, lx, ly, buttons, "keyboard"


# ---------------- Main loop ----------------
_max_rad_s = WHEEL_MAX_RPM * 2.0 * np.pi / 60.0
_was_playing = False
_robot_ready = False
_robot_error = ""
_last_time = time.perf_counter()
_next_diag = 0.0
_told_press_play = False
_next_connect_try = 0.0
_is_stopped = getattr(_timeline, "is_stopped", lambda: True)


def _on_update(event):
    global _was_playing, _robot_ready, _robot_error, _last_time, _next_diag, _told_press_play
    global _next_connect_try, brain, _need_home
    now = time.perf_counter()
    dt = min(max(now - _last_time, 0.0), 0.1)
    _last_time = now

    if INPUT_SOURCE == "tx":
        link, lx, ly, buttons, status = _tx_input(now)
    else:
        link, lx, ly, buttons, status = _keyboard_input(now)

    playing = _timeline.is_playing()
    if not playing:
        if _was_playing:
            print("Timeline stopped/paused. Press Play to drive again.")
        elif not _told_press_play:
            print("Press Play to start driving.")
            _told_press_play = True
        _was_playing = False
        _robot_ready = False
        brain.current = [0.0, 0.0]
        if _is_stopped():                      # Stop = robot power-cycled: fresh state
            brain = Brain()
            _need_home = True
        return

    if not _was_playing or not _robot_ready:
        _was_playing = True
        if now < _next_connect_try:
            return
        _next_connect_try = now + 1.0
        try:
            _robot_ready = _connect_robot()
            _robot_error = ""
        except Exception as e:
            _robot_ready = False
            msg = f"Robot not ready: {e}"
            if msg != _robot_error:
                print(msg)
                _robot_error = msg
            return

    brain.step(link, lx, ly, buttons, dt)

    sign = (-1.0 if INVERT_LEFT else 1.0, -1.0 if INVERT_RIGHT else 1.0)
    wheel = [brain.current[0] * _max_rad_s * sign[0], brain.current[1] * _max_rad_s * sign[1]]

    act = []
    for k, key in enumerate(_act_keys):
        if key == "servo1":
            act.append(_act_home[k] + np.radians((brain.servo1_now - SERVO1_POS_A) * SERVO1_DIRECTION))
        else:
            act.append(_act_home[k] + np.radians((brain.servo2_now - SERVO2_POS_A) * SERVO2_DIRECTION))

    try:
        _apply(wheel, act)
    except Exception as e:
        # Usually a stale physics view after editing the stage during Play
        print(f"Couldn't command the robot ({e}); reconnecting.")
        _robot_ready = False
        return

    if DIAG and now >= _next_diag:
        _next_diag = now + 1.0
        try:
            vel = _as_numpy(robot.get_joint_velocities())[0][_wheel_idx]
            actual = (f"{round(vel[0] * 60 / (2 * np.pi) * sign[0]) + 0.0:+5.0f} "
                      f"{round(vel[1] * 60 / (2 * np.pi) * sign[1]) + 0.0:+5.0f}")
        except Exception:
            actual = "  n/a"
        extra = f" servo1 {brain.servo1_deg:.0f} servo2 {brain.servo2_deg:.0f}"
        print(f"[diag] {status:<34} | stick {lx:+4d} {ly:+4d} btn 0x{buttons:X}"
              f" | {'SLOW ' if brain.slow else ''}cmd L {brain.current[0] * WHEEL_MAX_RPM:+5.0f}"
              f" R {brain.current[1] * WHEEL_MAX_RPM:+5.0f} rpm | actual {actual} rpm |{extra}")


if INPUT_SOURCE == "tx":
    try:
        import omni.kit.pipapi
        omni.kit.pipapi.install("pyserial", module="serial")
    except Exception as e:
        print(f"omni.kit.pipapi couldn't install pyserial ({e}); if the import below fails, "
              f"install pyserial into Isaac Sim's own Python (README, Troubleshooting).")
    import serial  # noqa: F401  (fails here, clearly, if pyserial is missing)
else:
    _appwindow = omni.appwindow.get_default_app_window()
    _input = carb.input.acquire_input_interface()
    _keyboard = _appwindow.get_keyboard()
    _keyboard_sub = _input.subscribe_to_keyboard_events(_keyboard, _on_keyboard_event)

_update_sub = omni.kit.app.get_app().get_update_event_stream().create_subscription_to_pop(_on_update)

if INPUT_SOURCE == "tx":
    print(f"Diwheel twin: transmitter control via SimRX on {SERIAL_PORT}"
          + (f", channel {CHANNEL}" if CHANNEL is not None else "") + ".")
else:
    print("Diwheel twin: keyboard control. Hold I/K (fwd/back), J/L (turn); "
          "U = Button 1, O = Button 2, P = slow mode. Click the viewport first so it has focus.")
