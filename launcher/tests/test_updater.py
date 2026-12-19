"""backend/updater.py with a fake GitHub (no network) and a throwaway signing key."""
from __future__ import annotations

import hashlib
import io
import json
import urllib.error
import urllib.request
from pathlib import Path

import pytest

from backend import ed25519
from backend.release_signing import GAME_NAME, LAUNCHER_NAME, format_signature, notes_comment
from backend.updater import UpdateCancelled, UpdateError, Updater, parse_releases, plan_update
from backend.verification import read_build_stamp, verify_executable
from tests.test_community_build import make_packed_game

SEED = bytes(range(32))
PUBLIC = ed25519.public_key(SEED).hex()


@pytest.fixture(autouse=True)
def no_network(monkeypatch):
    def refuse(*args, **kwargs):
        raise AssertionError("a test tried to use the network")
    monkeypatch.setattr(urllib.request, "urlopen", refuse)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def api_release(tag: str, build: str, published: str, launcher: bytes, game: bytes, signed: str = "asset", **extra) -> tuple[dict, dict]:
    """One release as the GitHub API gives it, and the files its URLs serve."""
    base = f"https://example.invalid/{tag}/"
    files = {base + "launcher.exe": launcher, base + "skate.3.exe": game}
    assets = [{"name": "launcher.exe", "size": len(launcher), "browser_download_url": base + "launcher.exe", "digest": "sha256:" + sha(launcher)},
              {"name": "skate.3.exe", "size": len(game), "browser_download_url": base + "skate.3.exe", "digest": "sha256:" + sha(game)}]
    text = format_signature(build, {LAUNCHER_NAME: sha(launcher), GAME_NAME: sha(game)}, SEED)
    body = f"**Skate 3 Community Edition - playtest build {build}**\n\n- changes"
    if signed == "asset":
        files[base + f"sce-release-{build}.sig"] = text.encode()
        assets.append({"name": f"sce-release-{build}.sig", "size": len(text), "browser_download_url": base + f"sce-release-{build}.sig"})
    elif signed == "notes":
        body += "\n\n" + notes_comment(text)
    item = {"tag_name": tag, "name": f"build {build}", "body": body, "html_url": "https://example.invalid/" + tag, "published_at": published,
            "draft": False, "prerelease": False, "assets": assets}
    item.update(extra)
    return item, files


class FakeHttp:
    def __init__(self, releases: list[dict], files: dict, etag: str = '"e1"'):
        self.releases, self.files, self.etag, self.calls, self.corrupt = releases, files, etag, [], set()

    def get_json(self, url, etag=""):
        self.calls.append(("json", url, etag))
        if etag and etag == self.etag:
            return 304, {"ETag": self.etag}, None
        return 200, {"ETag": self.etag}, json.loads(json.dumps(self.releases))

    def get_text(self, url, limit=65536):
        self.calls.append(("text", url))
        return self.files[url].decode()

    def download(self, url, target, progress=None, cancelled=None):
        self.calls.append(("download", url))
        data = self.files[url] + (b"x" if url in self.corrupt else b"")
        if cancelled and cancelled():
            raise UpdateCancelled()
        Path(target).write_bytes(data)
        if progress:
            progress(len(data), len(data))
        return sha(data)


def make_folder(services, game: bytes | None = None, build: str = "111111") -> tuple[Path, Path]:
    """A Community Edition folder in the services' root: launcher.exe, a packed skate 3.exe, gamedata with the player's files."""
    root = services.paths.root
    data = root / "gamedata"
    for rel, content in {"config.ini": b"max_fps = 120\n", "profile/save.dat": b"save", "launcher/mods/x.cea": b"mod",
                         "skate 3.iso": b"iso", "DLC/pack": b"dlc", "maps/m.blend": b"map"}.items():
        (data / rel).parent.mkdir(parents=True, exist_ok=True); (data / rel).write_bytes(content)
    exe = make_packed_game(root, build) if game is None else root / GAME_NAME
    if game is not None:
        exe.write_bytes(game)
    launcher = root / LAUNCHER_NAME
    launcher.write_bytes(b"old launcher")
    services.settings.set("game.executable", str(exe))
    return exe, launcher


def player_files(root: Path) -> dict:
    data = root / "gamedata"
    return {str(p.relative_to(data)): p.read_bytes() for p in data.rglob("*")
            if p.is_file() and p.name not in ("sce-build.json", "settings.json", "settings.json.lock", "update-releases.json")
            and "update" not in p.relative_to(data).parts and "logs" not in p.relative_to(data).parts}


def updater_for(services, http, launcher: Path | None) -> Updater:
    return Updater(services.paths.root, services.paths.data, services.settings, launcher, http, public_key=PUBLIC, clock=lambda: 1_000_000.0)


def two_releases(services, old_game: bytes):
    new_game_path = make_packed_game(services.paths.root / "new", "222222")
    new_game = new_game_path.read_bytes()
    old, files_old = api_release("v.0.1.9", "111111", "2026-12-01T00:00:00Z", b"old launcher", old_game)
    new, files_new = api_release("v.0.2.0", "222222", "2026-12-08T00:00:00Z", b"new launcher", new_game)
    return [old, new], {**files_old, **files_new}, new_game


def test_parse_releases_order_names_and_skips():
    a, _ = api_release("v.0.1.9", "547358", "2026-12-07T21:26:51Z", b"l", b"g")
    b, _ = api_release("v0.1.10", "584196", "2026-12-08T10:00:00Z", b"l2", b"g2")
    draft, _ = api_release("v0.2.0", "999999", "2026-12-09T00:00:00Z", b"l3", b"g3", draft=True)
    pre, _ = api_release("v0.2.1", "888888", "2026-12-09T00:00:00Z", b"l4", b"g4", prerelease=True)
    releases = parse_releases([a, draft, b, pre])
    assert [r.tag for r in releases] == ["v0.1.10", "v.0.1.9"]
    latest = releases[0]
    assert latest.build_id == "584196" and set(latest.assets) == {LAUNCHER_NAME, GAME_NAME}
    assert latest.assets[GAME_NAME].name == "skate.3.exe" and latest.assets[GAME_NAME].sha256 == sha(b"g2") and latest.signature_url
    assert latest.label() == "build 584196 (v0.1.10)"


def test_plan_update_cases():
    old, _ = api_release("v1", "111111", "2026-12-01T00:00:00Z", b"L1", b"G1")
    new, _ = api_release("v2", "222222", "2026-12-08T00:00:00Z", b"L2", b"G2")
    releases = parse_releases([old, new])
    both = plan_update(releases, {LAUNCHER_NAME: sha(b"L1"), GAME_NAME: sha(b"G1")})
    assert both.status == "update" and both.files == (LAUNCHER_NAME, GAME_NAME) and both.installed.tag == "v1"
    launcher_only = plan_update(releases, {LAUNCHER_NAME: sha(b"L1"), GAME_NAME: sha(b"G2")})
    assert launcher_only.status == "update" and launcher_only.files == (LAUNCHER_NAME,)
    assert plan_update(releases, {LAUNCHER_NAME: sha(b"L2"), GAME_NAME: sha(b"G2")}).status == "current"
    unknown = plan_update(releases, {LAUNCHER_NAME: sha(b"dev"), GAME_NAME: sha(b"dev")})
    assert unknown.status == "unknown" and unknown.files == (LAUNCHER_NAME, GAME_NAME)
    assert plan_update(releases, {LAUNCHER_NAME: sha(b"L1"), GAME_NAME: sha(b"G1")}, skipped_tag="v2").status == "skipped"
    assert plan_update(releases, {LAUNCHER_NAME: sha(b"L1"), GAME_NAME: sha(b"G1")}, skipped_tag="v2", force=True).status == "update"
    assert plan_update(releases, {GAME_NAME: sha(b"G1")}).files == (GAME_NAME,)  # python main.py: the launcher is not managed
    assert plan_update([], {}).status == "none"
    unsigned = parse_releases([old, api_release("v3", "333333", "2026-12-09T00:00:00Z", b"L3", b"G3", signed="none")[0]])
    assert plan_update(unsigned, {LAUNCHER_NAME: sha(b"L1"), GAME_NAME: sha(b"G1")}).status == "unsigned"
    assert plan_update(unsigned, {LAUNCHER_NAME: sha(b"dev"), GAME_NAME: sha(b"dev")}, force=True).status == "unsigned"
    assert plan_update(unsigned, {LAUNCHER_NAME: sha(b"L3"), GAME_NAME: sha(b"G3")}).status == "current"


def test_github_game_name_becomes_skate_3_exe(tmp_path: Path):
    """GitHub serves skate 3.exe as skate.3.exe: the launcher makes it the folder's skate 3.exe (backend/game_folder.py)."""
    import os
    from backend.game_folder import take_github_game_name
    from backend.paths import AppPaths

    def downloaded(folder: Path, build: str, mtime: float) -> Path:
        exe = make_packed_game(folder / "dl", build).rename(folder / "skate.3.exe")
        os.utime(exe, (mtime, mtime))
        return exe

    fresh = tmp_path / "fresh"  # launcher.exe + skate.3.exe straight from the release page
    fresh.mkdir(); (fresh / LAUNCHER_NAME).write_bytes(b"launcher")
    new = downloaded(fresh, "222222", 2_000_000_000).read_bytes()
    assert take_github_game_name(fresh) == "renamed" and (fresh / GAME_NAME).read_bytes() == new and not (fresh / "skate.3.exe").exists()
    assert take_github_game_name(fresh) == ""

    old_folder = tmp_path / "old"  # an older folder the two downloaded exes were copied into
    old = make_packed_game(old_folder, "111111")
    os.utime(old, (1_000_000_000, 1_000_000_000))
    new = downloaded(old_folder, "222222", 2_000_000_000).read_bytes()
    assert AppPaths.discover(old_folder).root == old_folder.resolve()  # the launcher's start does it
    assert old.read_bytes() == new and not (old_folder / "skate.3.exe").exists() and verify_executable(old).build_id == "222222"

    stale = downloaded(old_folder, "000000", 500_000_000)  # older than skate 3.exe: left alone
    assert take_github_game_name(old_folder) == "" and stale.is_file() and old.read_bytes() == new
    stale.unlink()
    (old_folder / "skate.3.exe").write_bytes(b"not the game")  # newer, but not a playtest exe: left alone
    os.utime(old_folder / "skate.3.exe", (3_000_000_000, 3_000_000_000))
    assert take_github_game_name(old_folder) == "" and old.read_bytes() == new


def test_check_uses_etag_cache_and_launch_throttle(services):
    exe, launcher = make_folder(services)
    releases, files, _ = two_releases(services, exe.read_bytes())
    http = FakeHttp(releases, files)
    updater = updater_for(services, http, launcher)
    assert updater.check_on_launch()
    result = updater.check()
    assert result.status == "update" and result.latest.tag == "v.0.2.0" and result.installed.tag == "v.0.1.9"
    assert not updater.check_on_launch()  # checked a moment ago
    again = updater.check()
    assert http.calls[-1] == ("json", http.calls[-1][1], '"e1"') and again.status == "update"  # 304: the cached answer
    services.settings.set("updates.check_on_launch", False)
    services.settings.set("updates.last_check", 0)
    assert not updater.check_on_launch()


def test_check_offline_and_rate_limited(services):
    exe, launcher = make_folder(services)

    class Offline(FakeHttp):
        def get_json(self, url, etag=""):
            raise urllib.error.URLError("no route")

    with pytest.raises(UpdateError) as error:
        updater_for(services, Offline([], {}), launcher).check()
    assert error.value.kind == "offline"

    class Limited(FakeHttp):
        def get_json(self, url, etag=""):
            raise urllib.error.HTTPError(url, 403, "rate limit", {"X-RateLimit-Remaining": "0", "X-RateLimit-Reset": "1000500"}, io.BytesIO())

    updater = updater_for(services, Limited([], {}), launcher)
    with pytest.raises(UpdateError) as error:
        updater.check()
    assert error.value.kind == "rate_limited" and error.value.retry_at == 1000500
    services.settings.set("updates.last_check", 0)
    assert not updater.check_on_launch()  # waits for the reset


def test_update_installs_both_and_keeps_player_files(services):
    exe, launcher = make_folder(services)
    old_game, before = exe.read_bytes(), player_files(services.paths.root)
    releases, files, new_game = two_releases(services, old_game)
    updater = updater_for(services, FakeHttp(releases, files), launcher)
    result = updater.check()
    staged = updater.download(result)
    assert updater.install(result, staged) is True  # the launcher changed: restart
    assert exe.read_bytes() == new_game and launcher.read_bytes() == b"new launcher"
    assert verify_executable(exe).valid and read_build_stamp(exe)["build_id"] == "222222"
    assert player_files(services.paths.root) == before
    previous = updater.previous()
    assert previous["build_id"] == "111111" and set(previous["present"]) == {LAUNCHER_NAME, GAME_NAME}
    assert (updater.previous_dir / GAME_NAME).read_bytes() == old_game
    updater.finish_after_update()
    assert [p.name for p in updater.update_dir.iterdir()] == ["previous"]
    assert updater.check().status == "current"
    # Roll back: the old build again, the newer one kept, and its release not offered straight away
    assert updater.roll_back() is True
    assert exe.read_bytes() == old_game and launcher.read_bytes() == b"old launcher" and read_build_stamp(exe)["build_id"] == "111111"
    assert (updater.previous_dir / GAME_NAME).read_bytes() == new_game and updater.previous()["build_id"] == "222222"
    assert updater.check().status == "skipped" and updater.check(force=True).status == "update"
    assert player_files(services.paths.root) == before


def test_signature_in_notes_and_refusals(services):
    exe, launcher = make_folder(services)
    old_game = exe.read_bytes()
    releases, files, _ = two_releases(services, old_game)
    new_game = files["https://example.invalid/v.0.2.0/skate.3.exe"]
    notes_signed, notes_files = api_release("v.0.2.0", "222222", "2026-12-08T00:00:00Z", b"new launcher", new_game, signed="notes")
    updater = updater_for(services, FakeHttp([releases[0], notes_signed], {**files, **notes_files}), launcher)
    assert set(updater.download(updater.check())) == {LAUNCHER_NAME, GAME_NAME}

    unsigned, unsigned_files = api_release("v.0.2.0", "222222", "2026-12-08T00:00:00Z", b"new launcher", new_game, signed="none")
    updater = updater_for(services, FakeHttp([releases[0], unsigned], {**files, **unsigned_files}, etag='"e2"'), launcher)
    result = updater.check(force=True)
    assert result.status == "unsigned" and result.latest.tag == "v.0.2.0"  # not offered: it could not be installed
    with pytest.raises(UpdateError) as error:
        updater.download(result)
    assert error.value.kind == "unsigned"

    other_key = Updater(services.paths.root, services.paths.data, services.settings, launcher, FakeHttp(releases, files, etag='"e3"'),
                        public_key=ed25519.public_key(bytes(32)).hex())
    with pytest.raises(UpdateError) as error:
        other_key.download(other_key.check(force=True))
    assert error.value.kind == "unsigned"

    http = FakeHttp(releases, files, etag='"e4"')
    http.corrupt.add("https://example.invalid/v.0.2.0/skate.3.exe")
    updater = updater_for(services, http, launcher)
    with pytest.raises(UpdateError) as error:
        updater.download(updater.check(force=True))
    assert error.value.kind == "damaged" and exe.read_bytes() == old_game and launcher.read_bytes() == b"old launcher"
    assert not list(updater.update_dir.rglob("*.partial"))


def test_game_running_refused_and_dev_launcher(services):
    exe, launcher = make_folder(services)
    old_game = exe.read_bytes()
    releases, files, _ = two_releases(services, old_game)
    updater = updater_for(services, FakeHttp(releases, files), launcher)
    result = updater.check()
    staged = updater.download(result)
    with pytest.raises(UpdateError) as error:
        updater.install(result, staged, game_running=True)
    assert error.value.kind == "busy" and exe.read_bytes() == old_game and launcher.read_bytes() == b"old launcher"
    dev = updater_for(services, FakeHttp(releases, files), None)  # python main.py
    assert not dev.check_on_launch() and dev.check(force=True).files == (GAME_NAME,)


def test_game_elsewhere_is_left_alone(services, tmp_path: Path):
    exe, launcher = make_folder(services)
    other = tmp_path / "elsewhere" / GAME_NAME
    other.parent.mkdir(); other.write_bytes(b"recomp")
    services.settings.set("game.executable", str(other))
    releases, files, _ = two_releases(services, exe.read_bytes())
    updater = updater_for(services, FakeHttp(releases, files), launcher)
    assert updater.game_exe() is None and updater.check().files == (LAUNCHER_NAME,)


def test_relaunch_command(services, monkeypatch):
    _, launcher = make_folder(services)
    seen = {}
    monkeypatch.setattr("subprocess.Popen", lambda args, **kw: seen.update(args=args, **kw))
    updater_for(services, FakeHttp([], {}), launcher).relaunch()
    assert seen["args"][0].endswith(LAUNCHER_NAME) and seen["args"][1] == "--after-update" and int(seen["args"][2]) > 0
    assert seen["env"]["PYINSTALLER_RESET_ENVIRONMENT"] == "1"
    updater_for(services, FakeHttp([], {}), launcher).relaunch(("--play",))  # ==== update check ==== the game's Yes: back into the game after
    assert seen["args"][1] == "--after-update" and seen["args"][3:] == ["--play"]
