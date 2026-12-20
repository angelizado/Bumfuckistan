"""Discord status while the launcher is open and the game is not (user, 2026-12-06: "have a thing that says in launcher when the
game is not open").

The game shows its own status while it runs (tools/deck_viewer/discord_presence.hpp: the same Discord application, so both read
"Playing Skate 3 Community Edition" with the com_icon art). The launcher shows "In the launcher" the rest of the time and lets go
while the game runs, so the game's status is the one shown. Off when the game's config.ini says discord_status = off (Settings,
the first-start dialog's "Show what I am playing on Discord").

Discord's local IPC, no library (as the game): the Discord app listens on the named pipes \\\\.\\pipe\\discord-ipc-0..9. Each
message is a frame: opcode (uint32, little-endian), JSON length (uint32), UTF-8 JSON. 0 HANDSHAKE {"v":1,"client_id":ID} ->
READY; 1 FRAME {"cmd":"SET_ACTIVITY",...}; 2 CLOSE; 3 PING -> 4 PONG with the same payload. Discord clears the activity when
the pipe closes. A background thread connects, sets the activity, answers pings and tries again every 15 s while Discord is not
running (or after it restarts); the window only says whether the game runs.
"""
from __future__ import annotations

import json
import logging
import os
import struct
import threading
import time
from typing import Callable, Protocol

log = logging.getLogger(__name__)

APPLICATION_ID = "1571188180726579341"  # the user's "Skate 3 Community Edition" app (public, not a secret; as the game's)
LARGE_IMAGE = "com_icon"  # the application's art asset (the game icon)
LARGE_TEXT = "Skate 3 Community Edition"
PLAYTEST_URL = "https://discord.gg/6TwX3RkGuw"
PLAYTEST_LABEL = "Join the playtest Discord"  # Discord allows 32 characters
DETAILS = "In the launcher"
OP_HANDSHAKE, OP_FRAME, OP_CLOSE, OP_PING, OP_PONG = 0, 1, 2, 3, 4
RETRY_SECONDS = 15.0
ENABLED_SECONDS = 5.0  # config.ini's discord_status is read again at most this often while the status is up


def encode_frame(opcode: int, payload: dict) -> bytes:
    body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
    return struct.pack("<II", opcode, len(body)) + body


def launcher_activity(build_id: str, start_unix: int) -> dict:
    """What the launcher shows: "In the launcher", the time it has been open, the icon; a playtest build (the game folder's build
    stamp) adds "Playtest build N" and the button to the playtest Discord, as the game does."""
    activity: dict = {"details": DETAILS, "timestamps": {"start": int(start_unix)},
                      "assets": {"large_image": LARGE_IMAGE, "large_text": LARGE_TEXT}}
    if build_id:
        activity["state"] = f"Playtest build {build_id}"
        activity["buttons"] = [{"label": PLAYTEST_LABEL, "url": PLAYTEST_URL}]
    return activity


def set_activity(activity: dict | None, pid: int, nonce: str) -> dict:
    return {"cmd": "SET_ACTIVITY", "args": {"pid": pid, "activity": activity}, "nonce": nonce}


class Pipe(Protocol):
    def write(self, data: bytes) -> None: ...
    def read(self, size: int) -> bytes: ...
    def available(self) -> int: ...  # bytes waiting; raises OSError when the pipe broke
    def close(self) -> None: ...


class _WindowsPipe:
    def __init__(self, path: str):
        self._file = open(path, "r+b", buffering=0)  # noqa: SIM115 (kept open while connected)

    def write(self, data: bytes) -> None:
        self._file.write(data)

    def read(self, size: int) -> bytes:
        out = b""
        while len(out) < size:
            chunk = self._file.read(size - len(out))
            if not chunk:
                raise OSError("Discord closed the pipe")
            out += chunk
        return out

    def available(self) -> int:
        import ctypes
        import msvcrt
        from ctypes import wintypes

        waiting = wintypes.DWORD(0)
        handle = msvcrt.get_osfhandle(self._file.fileno())
        if not ctypes.windll.kernel32.PeekNamedPipe(wintypes.HANDLE(handle), None, 0, None, ctypes.byref(waiting), None):
            raise OSError("Discord's pipe is gone")
        return int(waiting.value)

    def close(self) -> None:
        try:
            self._file.close()
        except OSError:
            pass


def connect_discord() -> Pipe | None:
    """The first Discord pipe that opens (discord-ipc-0..9), else None (Discord is not running)."""
    if os.name != "nt":
        return None
    for index in range(10):
        try:
            return _WindowsPipe(rf"\\.\pipe\discord-ipc-{index}")
        except OSError:
            continue
    return None


class DiscordPresence:
    """The launcher's status. `enabled()` (the game's discord_status) and `build_id()` are read each time it connects."""

    def __init__(self, enabled: Callable[[], bool], build_id: Callable[[], str], connect: Callable[[], Pipe | None] = connect_discord,
                 clock: Callable[[], float] = time.time, retry: float = RETRY_SECONDS):
        self._enabled, self._build_id, self._connect, self._retry, self._clock = enabled, build_id, connect, retry, clock
        self._start = int(clock())
        self._on, self._recheck, self._checked = False, True, 0.0  # discord_status, read again every ENABLED_SECONDS or on refresh
        self._game_running = False
        self._pipe: Pipe | None = None
        self._nonce = 0
        self._wake = threading.Event()
        self._stopping = False
        self._thread: threading.Thread | None = None
        self.shown = False  # the launcher's status is up (tests, the log)

    # ---- the window's side
    def start(self) -> None:
        if self._thread is None:
            self._thread = threading.Thread(target=self._run, name="discord-presence", daemon=True)
            self._thread.start()

    def set_game_running(self, running: bool) -> None:
        """The game started (its own status takes over: the launcher lets go) or exited (the launcher's comes back)."""
        self._game_running = running
        self._wake.set()

    def refresh(self) -> None:
        """Settings changed (discord_status, another game folder): looked at again now."""
        self._recheck = True
        self._wake.set()

    def stop(self) -> None:
        self._stopping = True
        self._wake.set()
        if self._thread is not None:
            self._thread.join(timeout=2.0)
        self._close()

    # ---- one step of the worker (tests call it directly)
    def step(self) -> None:
        if self._recheck or self._pipe is None or self._clock() - self._checked >= ENABLED_SECONDS:
            self._recheck, self._checked = False, self._clock()
            try:
                self._on = bool(self._enabled())
            except Exception:  # an unreadable config.ini (being written): keep the last answer
                pass
        wanted = not self._game_running and self._on
        if not wanted:
            if self._pipe is not None:
                log.info("Discord status: off (%s)", "the game is running" if self._game_running else "discord_status = off")
            self._close()
            return
        try:
            if self._pipe is not None:
                self._pump()
            if self._pipe is None:
                self._open()
        except OSError as exc:
            log.info("Discord status: connection lost (%s); trying again", exc)
            self._close()

    def _run(self) -> None:
        while not self._stopping:
            self.step()
            self._wake.wait(timeout=self._retry if self._pipe is None else 1.0)
            self._wake.clear()

    def _open(self) -> None:
        pipe = self._connect()
        if pipe is None:
            return
        self._pipe = pipe
        pipe.write(encode_frame(OP_HANDSHAKE, {"v": 1, "client_id": APPLICATION_ID}))
        opcode, ready = self._read()
        if opcode != OP_FRAME or ready.get("evt") != "READY":
            raise OSError(f"Discord refused the handshake: {ready}")
        self._nonce += 1
        activity = launcher_activity(self._build_id() or "", self._start)
        pipe.write(encode_frame(OP_FRAME, set_activity(activity, os.getpid(), str(self._nonce))))
        opcode, reply = self._read()
        if reply.get("evt") == "ERROR":
            raise OSError(f"Discord refused the status: {reply.get('data')}")
        self.shown = True
        log.info("Discord status: %s", activity.get("details"))

    def _read(self) -> tuple[int, dict]:
        assert self._pipe is not None
        opcode, length = struct.unpack("<II", self._pipe.read(8))
        body = self._pipe.read(length) if length else b"{}"
        try:
            payload = json.loads(body.decode("utf-8"))
        except ValueError:
            payload = {}
        if opcode == OP_CLOSE:
            raise OSError(f"Discord closed the connection: {payload}")
        return opcode, payload if isinstance(payload, dict) else {}

    def _pump(self) -> None:
        """Answers Discord's pings and drops what else it sends; an OSError when the pipe broke (Discord quit)."""
        assert self._pipe is not None
        while self._pipe.available() >= 8:
            opcode, payload = self._read()
            if opcode == OP_PING:
                self._pipe.write(encode_frame(OP_PONG, payload))

    def _close(self) -> None:
        if self._pipe is not None:
            try:
                self._pipe.write(encode_frame(OP_CLOSE, {}))
            except OSError:
                pass
            self._pipe.close()
        self._pipe = None
        self.shown = False
