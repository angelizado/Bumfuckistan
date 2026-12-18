"""The game folder files launcher.exe carries for its own skate 3.exe (tools/make_test_folder.py bakes them in as
`bundled_game\\`): that exe's build stamp (sce-build.json) and the game's default config.ini.

A Community Edition folder normally has both in gamedata\\. A folder that holds only launcher.exe and skate 3.exe (gamedata\\
deleted, or the two exes copied somewhere on their own) gets them back from here, so the launcher still knows its game and the
first-launch window can pick the game files at once (user, 2026-11-27: the launcher opened the old "Select and verify" wizard
with "Unsupported executable build." on a folder whose gamedata\\ was gone). The stamp is only put back when skate 3.exe is the
very exe it names (its SHA-256), so verification is unchanged: a different exe still fails.
"""
from __future__ import annotations

import json
import logging
import shutil
from pathlib import Path

from .game_folder import GAMEDATA, gamedata_of
from .game_settings import GameSettings, game_mod_choices
from .verification import BUILD_STAMP_NAME, BUNDLED_GAME_NAME, sha256_file

BUNDLED = "bundled_game"
CONFIG_NAME = "config.ini"

log = logging.getLogger(__name__)


def bundled_dir(resources: Path) -> Path:
    return Path(resources) / BUNDLED


def has_bundled_game(root: Path, resources: Path) -> bool:
    """launcher.exe carries a stamp and skate 3.exe is beside it: this is a Community Edition game folder."""
    return (Path(root) / BUNDLED_GAME_NAME).is_file() and (bundled_dir(resources) / BUILD_STAMP_NAME).is_file()


def bundled_stamp(resources: Path) -> dict | None:
    try:
        value = json.loads((bundled_dir(resources) / BUILD_STAMP_NAME).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    if not isinstance(value, dict) or value.get("schema_version") != 1 or not value.get("sha256") or not value.get("executable"):
        return None
    return value


def add_missing_mods(config: Path, defaults: Path, section: str = "mods") -> list[str]:
    """The game's own mods that `config` has no [mods] line for, added from the bundled default config.ini (`defaults`). The Mods
    page lists the game's mods from those lines, so a config.ini older than a mod gave it no card (user, 2026-12-11: no PB Leaderboard
    in the launcher's mods, the config.ini being from before it). Each line is valued as the game has it: the player's own switch
    from Game Settings > Mods (its local\\mods.txt) when there is one, else the default. Returns the keys added (saved at once).
    section="maps": the same for [maps], at their defaults (user 2026-12-18: an older config.ini had no skate2_data / skate1_data)."""
    try:
        settings = GameSettings(config).load()
        choices = game_mod_choices(config) if section == "mods" else {}
        added = settings.add_missing(GameSettings(defaults).load(), section,
                                     lambda key: None if (on := choices.get(key.replace("_", "-"))) is None else ("on" if on else "off"))
        if added:
            settings.save()
        return added
    except OSError as error:
        log.warning("Could not add the new [%s] lines to %s: %s", section, config, error)
        return []


def restore(root: Path, resources: Path) -> list[str]:
    """Put the bundled stamp and default config.ini into the folder's gamedata\\ where they are missing. Returns what was done."""
    root = Path(root)
    data = gamedata_of(root)
    if data is None:
        return []
    done: list[str] = []
    stamp = bundled_stamp(resources)
    if stamp is not None and not (data / BUILD_STAMP_NAME).exists() and not (root / BUILD_STAMP_NAME).exists():
        exe = root / str(stamp["executable"])
        try:
            same = exe.is_file() and sha256_file(exe) == str(stamp["sha256"]).upper()
        except OSError:
            same = False
        if same:
            shutil.copyfile(bundled_dir(resources) / BUILD_STAMP_NAME, data / BUILD_STAMP_NAME)
            done.append(f"{GAMEDATA}\\{BUILD_STAMP_NAME} (build {stamp.get('build_id', '')})")
        else:
            log.info("The bundled build stamp does not name %s: not restored", exe)
    config = bundled_dir(resources) / CONFIG_NAME
    if config.is_file() and not (data / CONFIG_NAME).exists() and not (root / CONFIG_NAME).exists():
        shutil.copyfile(config, data / CONFIG_NAME)  # the game writes the same file itself when it starts without one
        done.append(f"{GAMEDATA}\\{CONFIG_NAME} (the game's defaults)")
    elif config.is_file() and (data / CONFIG_NAME).is_file():
        for section in ("mods", "maps"):
            if added := add_missing_mods(data / CONFIG_NAME, config, section):
                done.append(f"{GAMEDATA}\\{CONFIG_NAME} [{section}] {', '.join(added)}")
    for line in done:
        log.info("Restored %s from launcher.exe", line)
    return done
