"""Updates of the Community Edition game folder from its GitHub releases (user, 2026-12-07: "something in the launcher that checks
for updates on launch and then asks the user to download the new version it should update both the launcher and the skate 3
exe"). Plan and reasons: the updater plan in the session notes; players' page: docs/TEST_FOLDER.md "Updates".

- A release = two exes, launcher.exe and skate 3.exe (GitHub names it skate.3.exe), and their signature (backend/release_signing.py)
  as a `*.sig` asset or in the notes. Drafts and prereleases are ignored; the newest by publish time is the latest.
- "Newer": build ids are random, so the folder's exes are matched to a release by SHA-256 (GitHub gives each asset's digest). A
  folder whose exes match an older release is offered the files that differ in the latest; a folder that matches no release (a
  test build, the publisher's own playtest) is never prompted at start, only told on Check now.
- Installed only when the signature verifies with the built-in public key and each downloaded file has the signed SHA-256.
- An update writes only launcher.exe, skate 3.exe, gamedata\\sce-build.json and gamedata\\launcher\\update\\ (staging, and the replaced
  exes in previous\\ for Roll back). Never config.ini, the profile, mods, cosmetics, maps or the retail game files.
- launcher.exe cannot be overwritten while it runs, but it can be renamed: it is moved to previous\\, the new one put in its place and
  started with `--after-update <pid>` (it waits for this process to end before taking the single-instance lock).
"""
from __future__ import annotations

import ctypes
import hashlib
import json
import logging
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable

from .release_signing import GAME_NAME, LAUNCHER_NAME, RELEASE_PUBLIC_KEY, SIGNED_FILES, parse_signature, verify_signature
from .verification import read_pack_build, sha256_file, verify_executable, write_build_stamp

log = logging.getLogger(__name__)

RELEASES_URL = "https://api.github.com/repos/driifty/Skate-3-Community-Edition/releases?per_page=20"
RELEASES_PAGE = "https://github.com/driifty/Skate-3-Community-Edition/releases"
USER_AGENT = "Skate3CE-Launcher"
ASSET_NAMES = {"launcher.exe": LAUNCHER_NAME, "skate.3.exe": GAME_NAME, "skate 3.exe": GAME_NAME, "skate_3.exe": GAME_NAME}
LAUNCH_CHECK_INTERVAL = 600  # seconds: a launcher started again within 10 minutes does not ask GitHub again
CACHE_NAME = "update-releases.json"
PREVIOUS_INFO = "previous.json"


class UpdateError(Exception):
    """A check or an update that could not be done. `kind`: offline, rate_limited, http, unsigned, damaged, busy, write."""

    def __init__(self, kind: str, message: str, retry_at: int = 0):
        super().__init__(message)
        self.kind, self.retry_at = kind, retry_at


class UpdateCancelled(Exception):
    pass


@dataclass(frozen=True)
class Asset:
    name: str      # as on GitHub
    install: str   # launcher.exe / skate 3.exe
    url: str
    size: int
    sha256: str    # GitHub's digest, lowercase hex ("" when it gave none)


@dataclass(frozen=True)
class Release:
    tag: str
    name: str
    build_id: str
    published: str
    notes: str
    page: str
    assets: dict = field(default_factory=dict)  # install name -> Asset
    signature_url: str = ""

    def label(self) -> str:
        build = f"build {self.build_id}" if self.build_id else (self.name or self.tag)
        return f"{build} ({self.tag})" if self.tag and self.tag not in build else build

    def download_size(self, files: tuple) -> int:
        return sum(self.assets[name].size for name in files if name in self.assets)

    def signed(self) -> bool:
        """It carries a signature (a .sig asset, or one in the notes); whether it verifies is checked at download."""
        return bool(self.signature_url) or parse_signature(self.notes) is not None


@dataclass(frozen=True)
class CheckResult:
    status: str                # update, current, unknown (the folder is not a release build), none (no releases), skipped,
                               # unsigned (the latest has no signature yet: it cannot be installed, so it is not offered)
    latest: Release | None
    files: tuple = ()          # what an update would replace
    installed: Release | None = None


def parse_releases(data: object) -> list[Release]:
    """The published releases in the API's answer, newest first."""
    releases = []
    for item in data if isinstance(data, list) else []:
        if not isinstance(item, dict) or item.get("draft") or item.get("prerelease"):
            continue
        assets, signature_url = {}, ""
        for raw in item.get("assets") or []:
            name = str(raw.get("name", ""))
            install = ASSET_NAMES.get(name.lower())
            digest = str(raw.get("digest") or "")
            if install:
                assets[install] = Asset(name, install, str(raw.get("browser_download_url", "")), int(raw.get("size") or 0),
                                        digest[7:].lower() if digest.startswith("sha256:") else "")
            elif name.lower().endswith(".sig"):
                signature_url = str(raw.get("browser_download_url", ""))
        name, notes = str(item.get("name") or ""), str(item.get("body") or "")
        found = re.search(r"build\s+(\d{6})", name) or re.search(r"build\s+(\d{6})", notes)
        releases.append(Release(str(item.get("tag_name", "")), name, found.group(1) if found else "", str(item.get("published_at", "")),
                                notes, str(item.get("html_url") or RELEASES_PAGE), assets, signature_url))
    releases.sort(key=lambda r: r.published, reverse=True)
    return releases


def plan_update(releases: list[Release], local: dict, skipped_tag: str = "", force: bool = False) -> CheckResult:
    """What to do with the folder whose exes have the SHA-256s in `local` (install name -> lowercase hex; a file the updater does not
    manage is left out). force: Check now (a skipped release is offered again)."""
    if not releases:
        return CheckResult("none", None)
    latest = releases[0]
    installed = next((r for r in releases if GAME_NAME in local and r.assets.get(GAME_NAME) and r.assets[GAME_NAME].sha256 == local[GAME_NAME]), None)
    installed = installed or next((r for r in releases if LAUNCHER_NAME in local and r.assets.get(LAUNCHER_NAME)
                                   and r.assets[LAUNCHER_NAME].sha256 == local[LAUNCHER_NAME]), None)
    files = tuple(name for name in SIGNED_FILES if name in local and name in latest.assets and latest.assets[name].sha256 != local[name])
    if not files:
        return CheckResult("current", latest, (), installed)
    if not latest.signed():  # (user, 2026-12-09: v.0.2.0 went up without its .sig and the launcher offered it, then refused it)
        return CheckResult("unsigned", latest, files, installed)
    if installed is None:
        return CheckResult("unknown", latest, files, None)
    if latest.tag and latest.tag == skipped_tag and not force:
        return CheckResult("skipped", latest, files, installed)
    return CheckResult("update", latest, files, installed)


class HttpClient:
    """The network, replaced by a fake in the tests."""

    def __init__(self, timeout: float = 10.0):
        self.timeout = timeout

    def _request(self, url: str, headers: dict | None = None) -> urllib.request.Request:
        return urllib.request.Request(url, headers={"User-Agent": USER_AGENT, **(headers or {})})

    def get_json(self, url: str, etag: str = "") -> tuple[int, dict, object]:
        """(status, headers, data): 304 (data None) when `etag` still matches."""
        headers = {"Accept": "application/vnd.github+json", "X-GitHub-Api-Version": "2022-11-28"}
        if etag:
            headers["If-None-Match"] = etag
        try:
            with urllib.request.urlopen(self._request(url, headers), timeout=self.timeout) as response:
                return response.status, dict(response.headers), json.loads(response.read().decode("utf-8"))
        except urllib.error.HTTPError as error:
            if error.code == 304:
                return 304, dict(error.headers or {}), None
            raise

    def get_text(self, url: str, limit: int = 65536) -> str:
        with urllib.request.urlopen(self._request(url), timeout=self.timeout) as response:
            return response.read(limit).decode("utf-8", "replace")

    def download(self, url: str, target: Path, progress: Callable[[int, int], None] | None = None,
                 cancelled: Callable[[], bool] | None = None) -> str:
        """Stream `url` into `target`; returns its SHA-256 (lowercase hex)."""
        digest, done = hashlib.sha256(), 0
        with urllib.request.urlopen(self._request(url, {"Accept": "application/octet-stream"}), timeout=self.timeout * 3) as response, \
                open(target, "wb") as out:
            total = int(response.headers.get("Content-Length") or 0)
            while chunk := response.read(1 << 20):
                if cancelled and cancelled():
                    raise UpdateCancelled()
                out.write(chunk); digest.update(chunk); done += len(chunk)
                if progress:
                    progress(done, total)
        return digest.hexdigest()


def in_use(path: Path) -> bool:
    """A running exe cannot be opened for writing (tools/make_test_folder.py in_use)."""
    if not path.is_file():
        return False
    try:
        with path.open("r+b"):
            return False
    except PermissionError:
        return True


def _retry(function: Callable, *args, attempts: int = 10, delay: float = 0.2):
    """Antivirus scanners hold a fresh exe for a moment: try a rename again before giving up."""
    for attempt in range(attempts):
        try:
            return function(*args)
        except PermissionError:
            if attempt == attempts - 1:
                raise
            time.sleep(delay)


def wait_for_process(pid: int, timeout: float = 15.0) -> None:
    """Wait until process `pid` (the launcher that started this one) has ended."""
    if os.name != "nt" or pid <= 0:
        return
    kernel32 = ctypes.windll.kernel32
    handle = kernel32.OpenProcess(0x00100000, False, pid)  # SYNCHRONIZE
    if not handle:
        return  # already gone
    try:
        kernel32.WaitForSingleObject(handle, int(timeout * 1000))
    finally:
        kernel32.CloseHandle(handle)


class Updater:
    """Checks, downloads, installs and rolls back updates of one game folder (`root`: launcher.exe and skate 3.exe)."""

    def __init__(self, root: Path, data: Path, settings, launcher_exe: Path | None, http: HttpClient | None = None,
                 public_key: str = RELEASE_PUBLIC_KEY, clock: Callable[[], float] = time.time):
        self.root, self.data, self.settings = Path(root), Path(data), settings
        self.launcher_exe = launcher_exe  # None: not a built launcher.exe (python main.py): never replaced
        self.http, self.public_key, self.clock = http or HttpClient(), public_key, clock
        self.update_dir = self.data.parent / "update"
        self.previous_dir = self.update_dir / "previous"

    @classmethod
    def for_services(cls, services) -> "Updater":
        exe = Path(sys.executable)
        frozen = getattr(sys, "frozen", False) and exe.name.casefold() == LAUNCHER_NAME
        return cls(services.paths.root, services.paths.data, services.settings, exe if frozen else None)

    # ---- settings
    def _get(self, key: str, default=None):
        try:
            return self.settings.get(f"updates.{key}")
        except KeyError:
            return default

    def _set(self, key: str, value) -> None:
        self.settings.set(f"updates.{key}", value)

    def check_on_launch(self) -> bool:
        """Settings > Automatic updates is on, this is a built launcher, and the last check is not too recent."""
        if not self._get("check_on_launch", True) or self.launcher_exe is None:
            return False
        now = self.clock()
        return now >= float(self._get("rate_limited_until", 0) or 0) and now - float(self._get("last_check", 0) or 0) >= LAUNCH_CHECK_INTERVAL

    # ---- the folder
    def game_exe(self) -> Path | None:
        """The folder's own skate 3.exe when it is the game the launcher plays (else the updater leaves the game alone)."""
        try:
            configured = Path(self.settings.get("game.executable") or "")
        except KeyError:
            return None
        exe = self.root / GAME_NAME
        try:
            same = configured.is_file() and configured.resolve() == exe.resolve()
        except OSError:
            same = False
        return exe if same else None

    def local_hashes(self) -> dict:
        hashes = {}
        if self.launcher_exe is not None and self.launcher_exe.is_file():
            hashes[LAUNCHER_NAME] = sha256_file(self.launcher_exe).lower()
        game = self.game_exe()
        if game is not None:
            hashes[GAME_NAME] = sha256_file(game).lower()
        return hashes

    # ---- check
    def fetch_releases(self) -> list[Release]:
        url = self._get("api_url", "") or RELEASES_URL
        cache = self.data / CACHE_NAME
        try:
            status, headers, data = self.http.get_json(url, self._get("etag", "") if cache.is_file() else "")
        except urllib.error.HTTPError as error:
            headers = dict(error.headers or {})
            if error.code in (403, 429) and (headers.get("X-RateLimit-Remaining") == "0" or error.code == 429):
                retry_at = int(headers.get("X-RateLimit-Reset") or (self.clock() + 3600))
                self._set("rate_limited_until", retry_at)
                raise UpdateError("rate_limited", "GitHub's limit for update checks is reached for now.", retry_at) from None
            raise UpdateError("http", f"GitHub answered {error.code}.") from None
        except (urllib.error.URLError, OSError, ValueError) as error:
            raise UpdateError("offline", f"GitHub could not be reached ({error}).") from None
        self._set("last_check", int(self.clock()))
        if status == 304:
            try:
                data = json.loads(cache.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                self._set("etag", "")
                return self.fetch_releases()
        else:
            cache.write_text(json.dumps(data), encoding="utf-8")
            self._set("etag", headers.get("ETag") or headers.get("Etag") or "")
        return parse_releases(data)

    def check(self, force: bool = False) -> CheckResult:
        result = plan_update(self.fetch_releases(), self.local_hashes(), self._get("skipped_tag", ""), force)
        log.info("Update check: %s (latest %s, files %s)", result.status, result.latest.label() if result.latest else "none", result.files)
        return result

    def skip(self, release: Release) -> None:
        self._set("skipped_tag", release.tag)

    # ---- download
    def _signature(self, release: Release):
        text = ""
        if release.signature_url:
            try:
                text = self.http.get_text(release.signature_url)
            except (urllib.error.URLError, OSError) as error:
                raise UpdateError("offline", f"The release's signature could not be downloaded ({error}).") from None
        signature = parse_signature(text) or parse_signature(release.notes)
        if signature is None or not verify_signature(signature, self.public_key):
            raise UpdateError("unsigned", f"{release.label()} is not signed by the Community Edition, so it was not installed.")
        if release.build_id and signature.build_id != release.build_id:
            raise UpdateError("unsigned", f"The signature of {release.label()} is for build {signature.build_id}: not installed.")
        return signature

    def download(self, result: CheckResult, progress: Callable[[str, int, int], None] | None = None,
                 cancelled: Callable[[], bool] | None = None) -> dict:
        """Download and check the files of `result`. Returns install name -> staged path."""
        release = result.latest
        signature = self._signature(release)
        staging = self.update_dir / re.sub(r"[^0-9A-Za-z_.-]", "_", release.tag or release.build_id or "latest")
        staging.mkdir(parents=True, exist_ok=True)
        staged = {}
        for name in result.files:
            asset, target = release.assets[name], staging / name
            partial = target.with_name(name + ".partial")
            try:
                digest = self.http.download(asset.url, partial, (lambda done, total, n=name: progress(n, done, total)) if progress else None, cancelled)
            except UpdateCancelled:
                partial.unlink(missing_ok=True); raise
            except (urllib.error.URLError, OSError) as error:
                partial.unlink(missing_ok=True)
                raise UpdateError("offline", f"{name} could not be downloaded ({error}). Nothing was changed.") from None
            if digest != signature.hashes[name] or (asset.sha256 and digest != asset.sha256):
                partial.unlink(missing_ok=True)
                raise UpdateError("damaged", f"The downloaded {name} is not the signed file. Nothing was changed.")
            os.replace(partial, target)
            staged[name] = target
        return staged

    # ---- install
    def _swap_in(self, current: Path, new: Path, backup: Path) -> None:
        backup.parent.mkdir(parents=True, exist_ok=True)
        if current.exists():
            _retry(os.replace, current, backup)
        try:
            _retry(os.replace, new, current)
        except OSError:
            if backup.exists() and not current.exists():
                os.replace(backup, current)
            raise

    def install(self, result: CheckResult, staged: dict, game_running: bool = False) -> bool:
        """Put the staged files in place. Returns True when launcher.exe was replaced (restart it: relaunch())."""
        game = self.root / GAME_NAME
        if GAME_NAME in staged and (game_running or in_use(game)):
            raise UpdateError("busy", "Close Skate 3 to update it.")
        old_build = (self._previous_build_label())
        if self.previous_dir.exists():
            shutil.rmtree(self.previous_dir)  # one build is kept for Roll back: the one being replaced now
        self.previous_dir.mkdir(parents=True)
        replaced = {}
        try:
            if GAME_NAME in staged:
                replaced[GAME_NAME] = sha256_file(game).lower() if game.is_file() else ""
                self._swap_in(game, staged[GAME_NAME], self.previous_dir / GAME_NAME)
                self._stamp_game(game, result.latest.build_id)
            if LAUNCHER_NAME in staged:
                launcher = self.launcher_exe or self.root / LAUNCHER_NAME
                replaced[LAUNCHER_NAME] = sha256_file(launcher).lower() if launcher.is_file() else ""
                self._swap_in(launcher, staged[LAUNCHER_NAME], self.previous_dir / LAUNCHER_NAME)
        except OSError as error:
            raise UpdateError("write", f"The update could not be written into {self.root} ({error}).") from None
        info = {"build_id": old_build, "files": replaced, "replaced_by": result.latest.tag}
        (self.previous_dir / PREVIOUS_INFO).write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
        log.info("Updated %s to %s (previous build %s kept)", ", ".join(staged), result.latest.label(), old_build or "unknown")
        return LAUNCHER_NAME in staged

    def _previous_build_label(self) -> str:
        game = self.root / GAME_NAME
        return (read_pack_build(game) or "") if game.is_file() else ""

    def _stamp_game(self, game: Path, build_id: str) -> None:
        write_build_stamp(game, read_pack_build(game) or build_id)
        if not verify_executable(game).valid:
            os.replace(game, self.update_dir / "rejected.exe")
            os.replace(self.previous_dir / GAME_NAME, game)
            write_build_stamp(game, read_pack_build(game) or "")
            raise UpdateError("damaged", "The new skate 3.exe did not verify: the old one was put back.")

    def finish_after_update(self) -> None:
        """The new launcher's first start: remove the staging folders (previous\\ stays)."""
        for folder in self.update_dir.glob("*"):
            if folder.is_dir() and folder != self.previous_dir:
                shutil.rmtree(folder, ignore_errors=True)
        (self.update_dir / "rejected.exe").unlink(missing_ok=True)

    def relaunch(self, extra: tuple = ()) -> None:
        """Start the folder's (new) launcher.exe, which waits for this process to end. `extra`: its other arguments (--play: start the game)."""
        from .launcher import child_process_environment
        env = child_process_environment()
        env["PYINSTALLER_RESET_ENVIRONMENT"] = "1"  # PyInstaller 6.9+: the new launcher unpacks its own files, not ours
        flags = getattr(subprocess, "DETACHED_PROCESS", 0) | getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)
        subprocess.Popen([str(self.root / LAUNCHER_NAME), "--after-update", str(os.getpid()), *extra], cwd=str(self.root), env=env,
                         creationflags=flags, close_fds=True)

    # ---- roll back
    def previous(self) -> dict | None:
        """The kept build ({"build_id", "files", ...}) when Roll back can put it back."""
        try:
            info = json.loads((self.previous_dir / PREVIOUS_INFO).read_text(encoding="utf-8"))
        except (OSError, ValueError):
            return None
        files = [name for name in SIGNED_FILES if (self.previous_dir / name).is_file()]
        return {**info, "present": files} if files else None

    def roll_back(self, game_running: bool = False) -> bool:
        """Swap the kept build and the current one. Returns True when launcher.exe changed (restart it)."""
        info = self.previous()
        if info is None:
            raise UpdateError("write", "There is no earlier build to roll back to.")
        game = self.root / GAME_NAME
        if GAME_NAME in info["present"] and (game_running or in_use(game)):
            raise UpdateError("busy", "Close Skate 3 to roll it back.")
        swap = self.update_dir / "swap"
        swap.mkdir(parents=True, exist_ok=True)
        current_build, now = self._previous_build_label(), {}
        try:
            for name in info["present"]:
                current = (self.launcher_exe or self.root / LAUNCHER_NAME) if name == LAUNCHER_NAME else game
                now[name] = sha256_file(current).lower() if current.is_file() else ""
                if current.exists():
                    _retry(os.replace, current, swap / name)
                _retry(os.replace, self.previous_dir / name, current)
                os.replace(swap / name, self.previous_dir / name)
            if GAME_NAME in info["present"]:
                write_build_stamp(game, read_pack_build(game) or str(info.get("build_id", "")))
        except OSError as error:
            raise UpdateError("write", f"Roll back could not write into {self.root} ({error}).") from None
        if info.get("replaced_by"):
            self._set("skipped_tag", info["replaced_by"])  # do not offer the build just rolled back from straight away
        (self.previous_dir / PREVIOUS_INFO).write_text(json.dumps({"build_id": current_build, "files": now,
                                                                    "replaced_by": info.get("replaced_by", "")}, indent=2) + "\n", encoding="utf-8")
        shutil.rmtree(swap, ignore_errors=True)
        log.info("Rolled back %s to build %s", ", ".join(info["present"]), info.get("build_id") or "unknown")
        return LAUNCHER_NAME in info["present"]
