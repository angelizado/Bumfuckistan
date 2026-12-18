"""A game folder with only launcher.exe and skate 3.exe (gamedata\\ deleted): the launcher's bundled stamp and default config.ini
bring it back (backend/bundled_game.py, backend/paths.py)."""
from __future__ import annotations

import json
from pathlib import Path

from backend import bundled_game
from backend.paths import AppPaths
from backend.services import Services
from backend.verification import sha256_file, verify_executable


def bare_folder(tmp_path: Path, exe_bytes: bytes = b"MZ community edition") -> tuple[Path, Path]:
    """(the folder, the launcher's resources) with skate 3.exe and a bundle that stamps it; no gamedata\\."""
    root = tmp_path / "game"
    root.mkdir()
    exe = root / "skate 3.exe"
    exe.write_bytes(exe_bytes)
    bundle = root / bundled_game.BUNDLED  # not frozen: the resources are the root itself
    bundle.mkdir()
    (bundle / "sce-build.json").write_text(json.dumps({"schema_version": 1, "game": "Skate 3 Community Edition", "executable": "skate 3.exe",
                                                        "sha256": sha256_file(exe), "build_id": "242518"}), encoding="utf-8")
    (bundle / "config.ini").write_text("online_speed = on\nonline_name =\n", encoding="utf-8")
    return root, bundle


def test_bare_folder_gets_gamedata_stamp_and_config(tmp_path: Path) -> None:
    root, _ = bare_folder(tmp_path)
    services = Services.create(root)
    data = root / "gamedata"
    assert data.is_dir() and services.paths.data == data / "launcher" / "data"  # the launcher's state is in gamedata\launcher
    assert not (root / "data").exists() and not (root / "mods").exists()  # nothing of it beside the exes
    assert (data / "sce-build.json").is_file() and (data / "config.ini").read_text(encoding="utf-8").startswith("online_speed = on")
    assert verify_executable(root / "skate 3.exe").valid
    settings = services.settings.load()
    assert settings["setup_complete"] and Path(settings["game"]["executable"]) == root / "skate 3.exe"  # no setup wizard


def test_a_different_exe_gets_no_stamp(tmp_path: Path) -> None:
    root, _ = bare_folder(tmp_path)
    (root / "skate 3.exe").write_bytes(b"MZ another build")
    paths = AppPaths.discover(root)
    assert bundled_game.restore(paths.root, paths.resources) == ["gamedata\\config.ini (the game's defaults)"]
    assert not (root / "gamedata" / "sce-build.json").exists() and not verify_executable(root / "skate 3.exe").valid


def test_existing_files_are_kept(tmp_path: Path) -> None:
    root, _ = bare_folder(tmp_path)
    data = root / "gamedata"
    data.mkdir()
    (data / "config.ini").write_text("online_speed = off\n", encoding="utf-8")
    paths = AppPaths.discover(root)
    restored = bundled_game.restore(paths.root, paths.resources)
    assert restored == ["gamedata\\sce-build.json (build 242518)"]
    assert (data / "config.ini").read_text(encoding="utf-8") == "online_speed = off\n"


def test_no_bundle_no_gamedata(tmp_path: Path) -> None:
    root = tmp_path / "old"
    root.mkdir()
    (root / "skate 3.exe").write_bytes(b"MZ")
    AppPaths.discover(root)
    assert not (root / "gamedata").exists()  # an older folder without the launcher's bundle keeps the older layout


DEFAULTS = """max_fps = 300
# Mods (on / off).
[mods]
# Graphics Overhaul: lights.
graphics_overhaul = on
# Media Controls: your music
# (off by default).
media_controls = off
# Custom Font: any font.
custom_font = on
# PB Leaderboard: every score of each session.
pb_leaderboard = on

# Custom maps.
[maps]
blender =
# Your Skate 2.
skate2_data =
# Your Skate 1.
skate1_data =
"""


def test_an_older_config_gets_the_new_mods_lines(tmp_path: Path) -> None:
    # a config.ini from before a mod has no [mods] line for it, so the launcher's Mods page had no card for it (user, 2026-12-11:
    # PB Leaderboard missing): the bundled defaults' lines go in at the end of [mods], valued as the game has them (its mods.txt)
    root, bundle = bare_folder(tmp_path)
    (bundle / "config.ini").write_text(DEFAULTS, encoding="utf-8")
    data = root / "gamedata"
    data.mkdir()
    (data / "config.ini").write_bytes(b"max_fps = 144\r\n[mods]\r\n# Graphics Overhaul: lights.\r\ngraphics_overhaul = off\r\n\r\n[maps]\r\nblender = C:\\b.exe\r\n")
    local = data / "cache" / "files" / "local"
    local.mkdir(parents=True)
    (local / "mods.txt").write_text("# switched in the game\noff pb-leaderboard\non media-controls\n", encoding="utf-8")
    paths = AppPaths.discover(root)
    restored = bundled_game.restore(paths.root, paths.resources)
    assert "gamedata\\config.ini [mods] media_controls, custom_font, pb_leaderboard" in restored
    assert (data / "config.ini").read_bytes() == (b"max_fps = 144\r\n[mods]\r\n# Graphics Overhaul: lights.\r\ngraphics_overhaul = off\r\n"
                                                  b"# Media Controls: your music\r\n# (off by default).\r\nmedia_controls = on\r\n"
                                                  b"# Custom Font: any font.\r\ncustom_font = on\r\n"
                                                  b"# PB Leaderboard: every score of each session.\r\npb_leaderboard = off\r\n"
                                                  b"\r\n[maps]\r\nblender = C:\\b.exe\r\n# Your Skate 2.\r\nskate2_data =\r\n# Your Skate 1.\r\nskate1_data =\r\n")
    assert "gamedata\\config.ini [maps] skate2_data, skate1_data" in restored
    assert bundled_game.restore(paths.root, paths.resources) == []  # once: nothing more to add


def test_a_maps_key_kept_elsewhere_is_not_added_again(tmp_path: Path) -> None:
    # (user, 2026-12-18: "the launcher still doesnt add the skate2_data/skate1_data things into the config if they are not there") an
    # older config.ini kept skate2_data above [maps]: only skate1_data goes in
    root, bundle = bare_folder(tmp_path)
    (bundle / "config.ini").write_text(DEFAULTS, encoding="utf-8")
    data = root / "gamedata"
    data.mkdir()
    (data / "config.ini").write_text("skate2_data = D:\\s2.iso\n[mods]\ngraphics_overhaul = on\nmedia_controls = off\ncustom_font = on\n"
                                     "pb_leaderboard = on\n[maps]\nblender =\n", encoding="utf-8")
    paths = AppPaths.discover(root)
    assert bundled_game.restore(paths.root, paths.resources)[-1] == "gamedata\\config.ini [maps] skate1_data"
    assert (data / "config.ini").read_text(encoding="utf-8").endswith("[maps]\nblender =\n# Your Skate 1.\nskate1_data =\n")
