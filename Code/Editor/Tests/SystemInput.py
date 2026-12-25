# SPDX-License-Identifier: Apache-2.0 OR MIT
"""Opt-in Windows system input for CEE's disposable test desktops. Never run by CTest."""
import argparse
import ctypes as ct
from ctypes import wintypes as wt
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

import psutil


user = ct.WinDLL("user32", use_last_error=True)
kernel = ct.WinDLL("kernel32", use_last_error=True)
for function in (user.GetThreadDesktop, user.OpenInputDesktop, user.OpenDesktopW, user.GetDesktopWindow,
                 user.WindowFromPoint, user.GetForegroundWindow, user.GetAncestor, kernel.OpenProcess):
    function.restype = wt.HANDLE
user.SetProcessDpiAwarenessContext(ct.c_void_p(-4))


class Mouse(ct.Structure):
    _fields_ = [("x", wt.LONG), ("y", wt.LONG), ("data", wt.DWORD),
                ("flags", wt.DWORD), ("time", wt.DWORD), ("extra", ct.c_size_t)]


class Keyboard(ct.Structure):
    _fields_ = [("key", wt.WORD), ("scan", wt.WORD), ("flags", wt.DWORD),
                ("time", wt.DWORD), ("extra", ct.c_size_t)]


class Payload(ct.Union):
    _fields_ = [("mouse", Mouse), ("key", Keyboard)]


class Input(ct.Structure):
    _fields_ = [("kind", wt.DWORD), ("payload", Payload)]


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def desktop_name(handle):
    name = ct.create_unicode_buffer(256)
    require(handle and user.GetUserObjectInformationW(wt.HANDLE(handle), 2, name, ct.sizeof(name), None),
            "Cannot query desktop")
    return name.value


def current():
    handle = user.OpenInputDesktop(0, False, 1)
    try:
        return desktop_name(handle) if handle else None
    finally:
        if handle:
            user.CloseDesktop(wt.HANDLE(handle))


def original():
    handle = user.OpenInputDesktop(0, False, 0x101)
    require(desktop_name(handle) == "Default", "Start on an unlocked Default desktop")
    return handle


def restore(handle, target):
    if current() == target:
        require(user.SwitchDesktop(wt.HANDLE(handle)), "Cannot restore original desktop")
    require(current() != target, "Still on the test desktop")


def watch(target, stop):
    require(target.startswith("CeeTest-") and target[8:].isdecimal(), "Unexpected desktop")
    handle = original()
    deadline = time.monotonic() + 39
    print("armed", flush=True)
    while time.monotonic() < deadline and not stop.exists():
        time.sleep(.05)
    restore(handle, target)


def owner(hwnd):
    pid = wt.DWORD()
    tid = user.GetWindowThreadProcessId(wt.HWND(hwnd), ct.byref(pid))
    return pid.value, tid


def executable(pid):
    handle = kernel.OpenProcess(0x1000, False, pid)
    require(handle, "Cannot inspect test executable")
    try:
        result = ct.create_unicode_buffer(32768)
        length = wt.DWORD(len(result))
        require(kernel.QueryFullProcessImageNameW(wt.HANDLE(handle), 0, result, ct.byref(length)),
                "Cannot confirm test executable")
        return Path(result.value)
    finally:
        kernel.CloseHandle(wt.HANDLE(handle))


def mouse(flags, x=0, y=0):
    return Input(0, Payload(mouse=Mouse(x, y, 0, flags)))


def key(code, release=False):
    return Input(1, Payload(key=Keyboard(code, 0, 2 if release else 0)))


class Batch:
    def __init__(self, pid, hwnd, editor, probe_path, folder, cmake_pid):
        self.pid = pid
        self.pressed = 0
        self.last_click = None
        self.last_click_time = 0
        self.completed = {p for p in folder.glob("sandbox_*.log") if b" finished (" in p.read_bytes()}
        self.home = original()
        self.thread_desktop = user.GetThreadDesktop(kernel.GetCurrentThreadId())
        probe = psutil.Process(pid).parent()
        require(probe and probe.ppid() == cmake_pid and executable(pid) == editor,
                "Expected the built test editor")
        self.target = f"CeeTest-{probe.pid}"
        require(executable(probe.pid) == probe_path,
                "Expected a desktop owned by the CEE probe")
        self.handle = user.OpenDesktopW(self.target, 0, False, 0x1ff)
        require(self.handle and desktop_name(self.handle) == self.target, "Cannot open test desktop")
        self.stop = folder / f"{pid}-{time.monotonic_ns()}.stop"
        self.guard = subprocess.Popen([sys.executable, __file__, "--watch", self.target, str(self.stop)],
                                      stdout=subprocess.PIPE, text=True, creationflags=subprocess.CREATE_NO_WINDOW)
        require(self.guard.stdout.readline().strip() == "armed", "Return watchdog unavailable")
        self.start = time.monotonic()
        try:
            require(user.SetThreadDesktop(wt.HANDLE(self.handle)), "Cannot bind input worker")
            require(owner(hwnd)[0] == pid, "Expected an editor window on the test desktop")
            require(current() == "Default" and self.guard.poll() is None, "Desktop changed")
            def geometry():
                frame = wt.RECT()
                require(user.GetWindowRect(wt.HWND(hwnd), ct.byref(frame)), "Missing input target")
                return frame.left, frame.top, frame.right, frame.bottom, user.GetDpiForWindow(wt.HWND(hwnd))
            before = geometry()
            require(user.SwitchDesktop(wt.HANDLE(self.handle)), "SwitchDesktop failed")
            time.sleep(.15)
            require(current() == self.target, "Wrong input desktop")
            if not user.GetForegroundWindow():
                user.SetForegroundWindow(wt.HWND(user.GetAncestor(wt.HWND(hwnd), 2)))
                time.sleep(.1)
            self.check()
            print("Input target before and after activation", before, geometry(), flush=True)
            require(not any(user.GetAsyncKeyState(code) & 0x8000 for code in (1, 2, 4, 16, 17, 18, 91, 92)),
                    "Mouse or modifier already held")
            print("Active", self.target, "editor", self.pid, flush=True)
        except BaseException:
            self.close()
            raise

    def check(self):
        require(time.monotonic() - self.start < 35 and self.guard.poll() is None, "Batch timed out")
        require(current() == self.target and owner(user.GetForegroundWindow())[0] == self.pid,
                "Input desktop or foreground changed")

    def send(self, *inputs):
        self.check()
        events = (Input * len(inputs))(*inputs)
        require(user.SendInput(len(inputs), events, ct.sizeof(Input)) == len(inputs), "SendInput failed")

    def move(self, x, y, crossing=False):
        coords = []
        for value, axis in ((x, 0), (y, 1)):
            offset = value - user.GetSystemMetrics(76 + axis)
            size = user.GetSystemMetrics(78 + axis)
            require(0 <= offset < size, "Outside virtual desktop")
            coords.append(int((offset + .5) * 65536 / size))
        self.send(mouse(0xC001, *coords))
        point = wt.POINT()
        deadline = time.monotonic() + .4
        while True:
            self.check()
            require(user.GetCursorPos(ct.byref(point)), "No cursor on the test desktop")
            if (point.x, point.y) == (x, y):
                break
            require(time.monotonic() < deadline, f"Cursor missed ({x},{y}) at ({point.x},{point.y})")
            time.sleep(.005)
        under = user.WindowFromPoint(point)
        require(owner(under)[0] == self.pid or (crossing and under in (None, user.GetDesktopWindow())),
                "Pointer left the editor")

    def action(self, hwnd, operation, a, b, c, d):
        require(owner(hwnd)[0] == self.pid, "Wrong target window")
        self.check()
        print(f"{time.monotonic() - self.start:.3f} {operation} {a} {b} {c} {d}", flush=True)
        if operation in ("undo-burst", "redo-burst"):
            require(1 <= a <= 3 and not any((b, c, d)), "Unexpected history burst")
            modifiers = [17, 16] if operation == "redo-burst" else [17]
            self.send(*(key(code) for code in modifiers),
                      *([key(90), key(90, True)] * a),
                      *(key(code, True) for code in reversed(modifiers)))
        elif operation == "key":
            # Never send clipboard shortcuts on the interactive window station.
            require((b and a in map(ord, "ADSYZ")) or
                    (not b and (a in (13, 27, 32, 40, 46, 113, 189, 190)
                                or 48 <= a <= 57 or 65 <= a <= 90)), "Unexpected key")
            modifier = 17 if b else 16 if 65 <= c <= 90 else 0
            self.send(*(([key(modifier)] if modifier else []) + [key(a), key(a, True)] +
                        ([key(modifier, True)] if modifier else [])))
        else:
            if operation in ("click", "drag", "drag-undo", "drag-release") and (a, b) == self.last_click:
                # Distinct actions like Save followed by Retry must not be
                # recognized as a double-click. The same applies when starting
                # a drag at the position of a just-selected Outliner item.
                elapsed = time.monotonic() - self.last_click_time
                time.sleep(max(0, user.GetDoubleClickTime() / 1000 - elapsed))
            self.move(a, b)
            if operation in ("dock", "caption"):
                hit = user.SendMessageW(wt.HWND(hwnd), 0x84, 0, (b << 16) | (a & 0xffff))
                bounds = wt.RECT()
                require(user.GetWindowRect(wt.HWND(hwnd), ct.byref(bounds)), "Missing window frame")
                print("Caption hit", hit, "bounds", bounds.left, bounds.top, bounds.right, bounds.bottom,
                      "DPI", user.GetDpiForWindow(wt.HWND(hwnd)), flush=True)
                actual = user.WindowFromPoint(wt.POINT(a, b))
                require(user.GetAncestor(wt.HWND(actual), 2) == hwnd, "Obscured title bar")
                if operation == "dock":
                    require(hit == 2, "Not a native caption")
            if operation == "click":
                point = wt.POINT()
                require(user.GetCursorPos(ct.byref(point)) and (point.x, point.y) == (a, b),
                        "Pointer moved before the click")
                self.send(mouse(2), mouse(4))
                require(user.GetCursorPos(ct.byref(point)) and (point.x, point.y) == (a, b),
                        "Pointer moved during the click")
                self.last_click = a, b
                self.last_click_time = time.monotonic()
            elif operation in ("down", "drag", "drag-undo", "drag-release", "undock", "dock", "caption"):
                require(not self.pressed, "Nested button press")
                middle = operation == "down" and c
                self.send(mouse(32 if middle else 2))
                self.pressed = 64 if middle else 4
                if operation != "down":
                    time.sleep(.12)
                    docking = operation not in ("drag", "drag-undo", "drag-release")
                    if operation == "undock":
                        self.move(a, b + 48)
                        time.sleep(.15)
                    elif operation in ("caption", "dock"):
                        self.move(a + (12 if c > a else -12), b)
                        time.sleep(.15)
                    steps = 24 if docking else 8
                    for i in range(1, steps + 1):
                        self.move(round(a + (c - a) * i / steps), round(b + (d - b) * i / steps), docking)
                        time.sleep(.04)
                        if operation in ("caption", "dock") and i % 4 == 0:
                            user.GetWindowRect(wt.HWND(hwnd), ct.byref(bounds))
                            print("Moving", i, bounds.left, bounds.top, bounds.right, bounds.bottom, flush=True)
                    if docking:
                        time.sleep(.25)
                    if operation == "drag-undo":
                        self.send(mouse(4), key(17), key(90), key(90, True), key(17, True))
                    else:
                        self.send(mouse(4))
                    self.pressed = 0
            elif operation == "up":
                require(self.pressed == (64 if c else 4), "Unmatched release")
                self.send(mouse(self.pressed))
                self.pressed = 0
            else:
                require(operation == "move", "Unexpected mouse operation")
        if operation != "drag-release":
            time.sleep(.035)

    def close(self):
        try:
            if self.pressed and current() == self.target and owner(user.GetForegroundWindow())[0] == self.pid:
                user.SendInput(1, ct.byref(mouse(self.pressed)), ct.sizeof(Input))
        finally:
            restore(self.home, self.target)
            self.stop.touch()
            user.SetThreadDesktop(wt.HANDLE(self.thread_desktop))
            user.CloseDesktop(wt.HANDLE(self.handle))
            user.CloseDesktop(wt.HANDLE(self.home))
            self.guard.wait(timeout=3)
            print("Restored", current(), f"after {time.monotonic() - self.start:.2f}s", flush=True)


def run(build, stage, root, mixed, native_dpi, fixture):
    embedded = stage in ("Luban", "Reparent")
    binary = build / ("editor/bin/RelWithDebInfo" if embedded else "bin/profile")
    editor = binary / ("LubanEditor.exe" if embedded else "CrossEngineEditor.exe")
    probe = binary / "EditorProbe.exe" if embedded else build / "tests/profile/CeeDesktopTests.exe"
    root.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix=stage + "-", dir=root))
    print("Evidence", work, flush=True)
    env = dict(os.environ, CEE_WINDOWS_INPUT="1", CEE_SYSTEM_INPUT_DIR=str(work))
    for variable in ("CEE_TEST_PRIVATE_CLIPBOARD", "CEE_MIXED_DPI", "CEE_LUBAN_STRESS",
                     "CEE_OBSERVE_REMOVAL", "CEE_VISUAL_CASE"):
        env.pop(variable, None)
    if mixed or native_dpi:
        require(stage in ("Dock", "Luban") and user.GetSystemMetrics(80) >= 2, "Need two displays")
        env["CEE_MIXED_DPI"] = "1"
        for variable in ("QT_SCALE_FACTOR", "QT_SCREEN_SCALE_FACTORS", "QT_FONT_DPI", "QT_SCALE_FACTOR_ROUNDING_POLICY"):
            env.pop(variable, None)
        if mixed:
            env["QT_SCREEN_SCALE_FACTORS"] = "1;2"
        print("Qt scale overrides:", env.get("QT_SCREEN_SCALE_FACTORS", "none (Windows DPI)"), flush=True)
    script = {"Dock": "Documents", "Reparent": "Luban"}.get(stage, stage)
    command = ["cmake", f"-DPROBE={probe}", f"-DBIN={binary}",
               *([f"-DFIXTURE={binary}/EditorFixture.exe"] if embedded else []),
               *(["-DSTAGE=A2"] if stage == "Dock" else []),
               *(["-DREPARENT=ON"] if stage == "Reparent" else []),
               *([f"-DREPARENT_FIXTURE={fixture.resolve().as_posix()}"] if fixture else []),
               "-P", str(Path(__file__).with_name(f"Run{script}.cmake"))]
    active = None
    batches = 0
    try:
        with (work / "run.log").open("wb") as log:
            child = subprocess.Popen(command, cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT,
                                     creationflags=subprocess.CREATE_NO_WINDOW)
            deadline = time.monotonic() + 175
            while child.poll() is None:
                require(time.monotonic() < deadline, "Runner timed out")
                if active:
                    finished = any(path not in active.completed and b" finished (" in path.read_bytes()
                                   for path in work.glob("sandbox_*.log"))
                    require(time.monotonic() - active.start < 35, "Test exceeded a single input batch")
                    if finished:
                        active.close()
                        active = None
                for path in work.glob("*.request"):
                    pid = int(path.name.split("-")[0])
                    window, operation, *args = path.read_text().split()
                    if not active:
                        active = Batch(pid, int(window), editor, probe, work, child.pid)
                        batches += 1
                    require(active.pid == pid, "Editor changed during batch")
                    if operation == "pause":
                        require(not active.pressed, "Cannot end a batch during a drag")
                        active.close()
                        active = None
                    else:
                        active.action(int(window), operation, *map(int, args))
                    path.rename(path.with_suffix(".done"))
                time.sleep(.004)
            require(child.returncode == 0 and batches > 0 and not list(work.glob("*.request")),
                    "Test failed or did not use system input. Inspect run.log and sandbox logs")
    finally:
        if active:
            active.close()


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--watch":
        watch(sys.argv[2], Path(sys.argv[3]))
    else:
        parser = argparse.ArgumentParser(description=__doc__)
        parser.add_argument("--build", type=Path, required=True,
                            help="Luban windows-editor build for Luban/Reparent, CEE profile build otherwise")
        parser.add_argument("--fixture", type=Path, help="Copy a generated Luban fixture for the Reparent case")
        parser.add_argument("--stage", choices=["Luban", "Godot", "Dock", "Reparent"], required=True)
        scales = parser.add_mutually_exclusive_group()
        scales.add_argument("--mixed", action="store_true", help="Use Qt 1x and 2x on two real screens")
        scales.add_argument("--native-dpi", action="store_true", help="Require different Windows scales, no Qt overrides")
        parser.add_argument("--output", type=Path, required=True)
        parser.add_argument("--switch-desktop", action="store_true", required=True,
                            help="Switch to the isolated editor for at most 39 seconds per batch")
        options = parser.parse_args()
        if options.fixture and options.stage != "Reparent":
            parser.error("--fixture requires --stage Reparent")
        run(options.build.resolve(), options.stage, options.output.resolve(), options.mixed, options.native_dpi,
            options.fixture)
