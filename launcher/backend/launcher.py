from __future__ import annotations

import logging
import os
import shlex
import subprocess
import sys
import threading
import time
from contextlib import contextmanager
from ctypes import WinDLL, get_last_error
from ctypes.wintypes import BOOL, LPCWSTR
from pathlib import Path
from typing import Callable

from .activity import ActivityService
from .errors import LauncherError
from .play_time import STEP, PlayTimeService, format_duration
from .settings import SettingsService
from .runtime import RuntimeManager
from .verification import BUNDLED_GAME_NAME, KIND_COMMUNITY, VerificationResult, verify_executable, write_build_stamp

log = logging.getLogger(__name__)


def child_process_environment() -> dict[str, str]:
    """Return an environment that cannot leak PyInstaller's DLL path to the game."""
    environment = os.environ.copy()
    bundle_directory = getattr(sys, "_MEIPASS", None)
    if not bundle_directory:
        return environment

    bundle_path = os.path.normcase(os.path.abspath(os.fspath(bundle_directory)))
    executable_root = os.path.normcase(os.path.abspath(os.path.dirname(sys.executable)))
    clean_path: list[str] = []
    for entry in environment.get("PATH", "").split(os.pathsep):
        comparable = entry.strip().strip('"')
        if comparable:
            candidate = os.path.normcase(os.path.abspath(comparable))
            if candidate == bundle_path or candidate.startswith(bundle_path + os.sep):
                continue
            if candidate == executable_root or candidate.startswith(executable_root + os.sep):
                continue
        clean_path.append(entry)
    environment["PATH"] = os.pathsep.join(clean_path)
    return environment


def _set_windows_dll_directory(path: str | None) -> None:
    kernel32 = WinDLL("kernel32", use_last_error=True)
    function = kernel32.SetDllDirectoryW
    function.argtypes = [LPCWSTR]
    function.restype = BOOL
    if not function(path):
        raise OSError(get_last_error(), "SetDllDirectoryW failed")


@contextmanager
def external_process_dll_search():
    """Temporarily undo PyInstaller's process-wide DLL search override."""
    bundle_directory = getattr(sys, "_MEIPASS", None)
    if os.name != "nt" or not bundle_directory:
        yield
        return
    _set_windows_dll_directory(None)
    try:
        yield
    finally:
        _set_windows_dll_directory(os.fspath(bundle_directory))


class GameLauncher:
    def __init__(self, settings: SettingsService, activity: ActivityService, runtime: RuntimeManager,
                 play_time: PlayTimeService | None = None):
        self.settings, self.activity, self.runtime, self.play_time = settings, activity, runtime, play_time
        self.play_time_step, self.clock = STEP, time.monotonic  # both replaced by tests
        self._process: subprocess.Popen[bytes] | None = None
        self._lock = threading.Lock()

    @property
    def running(self) -> bool:
        return self._process is not None and self._process.poll() is None

    def verify(self) -> VerificationResult:
        path = Path(str(self.settings.get("game.executable")))
        result = verify_executable(path)
        log.info("Executable verification: path=%s valid=%s hash=%s error=%s", path, result.valid, result.actual_hash, result.error)
        self._restamp(path, result)
        return result

    @staticmethod
    def _restamp(path: Path, result: VerificationResult) -> None:
        """A playtest exe verified by its own pack (newer exes dropped into an older game folder): the folder's stamp is written
        for it, so the stamp, the build shown and anything that reads gamedata\\sce-build.json agree. A stamp that cannot be
        written never stops a launch (the pack check passes again next time)."""
        if not (result.valid and result.restamp):
            return
        try:
            write_build_stamp(path, result.build_id)
            log.info("Build stamp written for %s: build %s (the folder's stamp named another exe or was missing)", path, result.build_id)
        except OSError as exc:
            log.warning("Could not write the build stamp for %s: %s", path, exc)

    def launch(self, arguments: str | None = None, on_exit: Callable[[int], None] | None = None, profile_id: str | None = None) -> subprocess.Popen[bytes]:
        with self._lock:
            if self.running:
                raise LauncherError("Skate 3 is already running.")
            result = self.verify()
            if not result.valid:
                raise LauncherError(result.error or "Executable verification failed.")
            executable = Path(result.path)
            selected_profile = profile_id or str(self.settings.get("active_profile"))
            prepared = self.runtime.prepare(executable, selected_profile, result.kind)
            log.info("Prepared launch: profile=%s game=%s build=%s", prepared.profile, result.kind, result.build_id)
            if prepared.cosmetic_mods or prepared.cosmetics_copied:
                log.info("Custom cosmetics in the game's cosmetics folder: %s (copied now: %s)", ", ".join(prepared.cosmetic_mods) or "none",
                         ", ".join(prepared.cosmetics_copied) or "none")
            if prepared.cosmetics_blocked:
                log.warning("Cosmetics mods not copied (a pack of the same name is already in the game's cosmetics folder): %s",
                            ", ".join(prepared.cosmetics_blocked))
                self.activity.add("cosmetics_blocked", "Cosmetics mods not copied: the game's cosmetics folder has its own pack of that name",
                                  {"mods": list(prepared.cosmetics_blocked)})
            if prepared.replay_fx_mods or prepared.replay_fx_copied:
                log.info("Replay Editor FX packs in the game's replay_fx folder: %s (copied now: %s)", ", ".join(prepared.replay_fx_mods) or "none",
                         ", ".join(prepared.replay_fx_copied) or "none")
            if prepared.replay_fx_blocked:
                log.warning("FX packs not copied (a pack of the same name is already in the game's replay_fx folder): %s",
                            ", ".join(prepared.replay_fx_blocked))
            if prepared.tas_mods or prepared.tas_copied:
                log.info("TAS tools in the game's tas folder: %s (copied now: %s)", ", ".join(prepared.tas_mods) or "none",
                         ", ".join(prepared.tas_copied) or "none")
            if prepared.tas_blocked:
                log.warning("TAS mods not copied (a folder of the same name is already in the game's tas folder): %s", ", ".join(prepared.tas_blocked))
            if prepared.weather_mods or prepared.weather_copied:
                log.info("Weather packs in the game's weather folder: %s (copied now: %s)", ", ".join(prepared.weather_mods) or "none",
                         ", ".join(prepared.weather_copied) or "none")
            if prepared.weather_blocked:
                log.warning("Weather mods not copied (a folder of the same name is already in the game's weather folder): %s",
                            ", ".join(prepared.weather_blocked))
            if prepared.christmas_mods or prepared.christmas_copied:
                log.info("Christmas packs in the game's christmas folder: %s (copied now: %s)", ", ".join(prepared.christmas_mods) or "none",
                         ", ".join(prepared.christmas_copied) or "none")
            if prepared.challenges_mods or prepared.challenges_copied:
                log.info("Challenge packs in the game's challenges folder: %s (copied now: %s)", ", ".join(prepared.challenges_mods) or "none",
                         ", ".join(prepared.challenges_copied) or "none")
            if prepared.tricks_mods or prepared.tricks_copied:  # ==== trick packs ====
                log.info("Trick packs in the game's tricks folder: %s (copied now: %s)", ", ".join(prepared.tricks_mods) or "none",
                         ", ".join(prepared.tricks_copied) or "none")
            if prepared.tricks_blocked:
                log.warning("Trick packs not copied (a folder of the same name is already in the game's tricks folder): %s",
                            ", ".join(prepared.tricks_blocked))
            if prepared.challenges_blocked:
                log.warning("Challenge packs not copied (a folder of the same name is already in the game's challenges folder): %s",
                            ", ".join(prepared.challenges_blocked))
            if prepared.christmas_blocked:
                log.warning("Christmas mods not copied (a folder of the same name is already in the game's christmas folder): %s",
                            ", ".join(prepared.christmas_blocked))
            if prepared.plugin_mods or prepared.plugins_copied:
                log.info("Plugin mods in the game's plugins folder: %s (copied now: %s)", ", ".join(prepared.plugin_mods) or "none",
                         ", ".join(prepared.plugins_copied) or "none")
            if prepared.plugins_blocked:
                log.warning("Plugin mods not copied (a folder of the same name is already in the game's plugins folder): %s",
                            ", ".join(prepared.plugins_blocked))
            if prepared.plugins_refused:
                log.warning("Plugin mods left out (their code is not signed by the Community Edition, or changed): %s",
                            ", ".join(prepared.plugins_refused))
            if prepared.cosmetics_not_applied:
                log.warning("Cosmetics mods are for the Community Edition game: not applied to the recomp: %s", ", ".join(prepared.cosmetics_not_applied))
            raw_args = arguments if arguments is not None else str(self.settings.get("game.launch_arguments"))
            try:
                args = [str(executable), *shlex.split(raw_args, posix=False)]
                # Developer mode (Settings > Developer) tells the Community Edition game too: Ctrl+C in Edit Skater copies the
                # highlighted item's code for the Cosmetic Builder.
                developer = bool((self.settings.load().get("ui") or {}).get("developer_mode", False))
                if result.kind == KIND_COMMUNITY and developer and "--developer-mode" not in args:
                    args.append("--developer-mode")
                with external_process_dll_search():
                    self._process = subprocess.Popen(
                        args,
                        cwd=executable.parent,
                        shell=False,
                        env=child_process_environment(),
                    )
            except OSError as exc:
                raise LauncherError(f"Could not launch Skate 3: {exc}") from exc
            self.activity.add("game_launched", "Launched Skate 3", {"profile": selected_profile})
            if self.play_time:
                self._record(self.play_time.begin)
            threading.Thread(target=self._wait, args=(self._process, on_exit, selected_profile), daemon=True, name="game-monitor").start()
            return self._process

    @staticmethod
    def _record(function: Callable[..., float | None], *args: object) -> float | None:
        """Play time is kept on the side: a file that cannot be written never stops a launch or the exit message."""
        try:
            return function(*args)
        except Exception:  # noqa: BLE001 (logged; play time is not worth failing a launch for)
            log.exception("Could not record play time")
            return None

    def adopt_bundled_game(self, root: Path) -> Path | None:
        """The Community Edition game folder holds the launcher (`launcher.exe` beside `skate 3.exe`, or the older
        `<game folder>/launcher/`; tools/make_test_folder.py): when no game is chosen yet, or the chosen one is gone (the folder
        was moved), take the stamped game beside it. A game the player chose that still exists is left alone; launching
        verifies it as always."""
        configured = str(self.settings.get("game.executable") or "")
        if configured and Path(configured).is_file():
            return None
        for candidate in (root.parent / BUNDLED_GAME_NAME, root / BUNDLED_GAME_NAME):
            if not candidate.is_file():
                continue
            result = verify_executable(candidate)  # stamped, or a playtest exe naming its own build (its stamp written below)
            if result.valid and result.kind == KIND_COMMUNITY:
                self._restamp(candidate, result)
                settings = self.settings.load()
                settings["game"]["executable"] = str(candidate)
                settings["setup_complete"] = True
                self.settings.save(settings)
                log.info("Using the Community Edition game beside the launcher: %s", candidate)
                return candidate
        return None

    def _wait(self, process: subprocess.Popen[bytes], on_exit: Callable[[int], None] | None, profile_id: str = "") -> None:
        """Waits for the game, crediting the time it runs to the play time every `play_time_step` seconds (backend/play_time.py).
        A step that runs far over (the PC slept with the game open) counts as two steps; a credit that cannot be written is
        carried to the next one."""
        last, played, pending = self.clock(), 0.0, 0.0
        while True:
            try:
                code = process.wait(timeout=self.play_time_step)
                exited = True
            except subprocess.TimeoutExpired:
                exited = False
            now = self.clock()
            pending += min(now - last, 2 * self.play_time_step); last = now
            if self.play_time:
                added = self._record(self.play_time.credit, profile_id, pending)
                if added is not None:
                    played += added; pending = 0.0
            if exited:
                break
        after = f" after {format_duration(played)}" if played >= 60 else ""
        self.activity.add("game_exited", f"Skate 3 exited with code {code}{after}", {"played_seconds": round(played)} if self.play_time else None)
        if on_exit:
            on_exit(code)

