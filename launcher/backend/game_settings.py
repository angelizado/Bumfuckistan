"""The game's own settings (config.ini beside skate 3.exe), read and written for the launcher's Game Settings page.

The file is the game's (tools/deck_viewer/playtest_config.hpp writes its defaults): every key has a comment block above it
that says what it does. This reads that layout as it is, so a new key in a later build shows up here without launcher
changes:

  # comment lines           the description of the key (or of the section, above a [section] line)
  key = value               on / off -> a switch; a number -> a number (a "-3 to 3" / "(0 to 500)" in the comment is its
                            range); "a = ..., b = ..., c = ..." in the comment -> a choice of a / b / c; else text
  [section]                 a group ([dev] is the testing settings: shown apart, marked as such)

Writing changes only the value on the key's line; comments, order, blank lines and keys this does not know stay as they are.
The game reads the file when it starts (the Mods switches also while it runs, from its own pause menu).
"""
from __future__ import annotations

import os
import re
import time
from dataclasses import dataclass, field
from pathlib import Path

from .game_folder import game_file

_KEY = re.compile(r"^(\s*)([A-Za-z0-9_.]+)(\s*=\s*)(.*?)(\s*)$")
_SECTION = re.compile(r"^\s*\[([^\]]+)\]\s*$")
_RANGE = re.compile(r"(-?\d+(?:\.\d+)?)\s+to\s+(-?\d+(?:\.\d+)?)")
_NUMBER = re.compile(r"^-?\d+(?:\.\d+)?$")
_UP_TO = re.compile(r"up to (\d+(?:\.\d+)?)")
_DECIMAL = re.compile(r"\b\d+\.\d+\b")


@dataclass
class Setting:
    section: str           # "" for the keys before the first [section]
    key: str
    value: str
    description: str       # the comment block above it, as one paragraph
    kind: str              # "switch", "number", "choice", "text"
    choices: list[str] = field(default_factory=list)
    minimum: float | None = None
    maximum: float | None = None
    decimals: int = 0
    line: int = 0          # 0-based line in the file

    @property
    def label(self) -> str:
        return self.key.replace("_", " ").capitalize()


@dataclass
class Section:
    name: str
    description: str = ""
    settings: list[Setting] = field(default_factory=list)

    @property
    def developer(self) -> bool:
        return self.name.lower() == "dev"

    @property
    def title(self) -> str:
        return {"": "Game", "mods": "Mods", "maps": "Custom maps and online", "controls": "Controllers", "dev": "Testing (dev)"}.get(
            self.name.lower(), self.name.capitalize())


def _choices(comment: str) -> list[str]:
    """`auto = ..., xbox = ..., playstation = ...` -> [auto, xbox, playstation] (two or more word = ... items)."""
    found = re.findall(r"(?:^|[:,.]\s*)([a-z][a-z0-9_]*) = ", comment)
    return list(dict.fromkeys(found)) if len(found) >= 2 else []


def _kind(value: str, comment: str) -> tuple[str, list[str], float | None, float | None, int]:
    if value.lower() in ("on", "off") or "(on / off)" in comment:
        return "switch", [], None, None, 0
    choices = _choices(comment)
    if choices and (value in choices or not value):
        return "choice", choices, None, None, 0
    if _NUMBER.match(value):
        decimals = len(value.split(".")[1]) if "." in value else 0
        lo = hi = None
        ranges = _RANGE.findall(comment)
        if ranges:
            lo, hi = float(ranges[-1][0]), float(ranges[-1][1])
            decimals = max(decimals, max((len(r.split(".")[1]) if "." in r else 0) for r in ranges[-1]))
        elif _UP_TO.search(comment):
            lo, hi = 0.0, float(_UP_TO.search(comment).group(1))
        if _DECIMAL.search(comment):  # "0.5 = half": fractions are allowed
            decimals = max(decimals, 2)
        return "number", [], lo, hi, decimals
    return "text", [], None, None, 0


class GameSettings:
    """One config.ini: load() it, look at sections, set(section, key, value), save()."""

    def __init__(self, path: Path):
        self.path = Path(path)
        self.lines: list[str] = []
        self.sections: list[Section] = []
        self.newline = "\n"

    def exists(self) -> bool:
        return self.path.is_file()

    def load(self) -> "GameSettings":
        return self._parse(self.path.read_bytes().decode("utf-8-sig", errors="replace"))

    def _parse(self, raw: str) -> "GameSettings":
        self.newline = "\r\n" if "\r\n" in raw else "\n"
        self.lines = raw.replace("\r\n", "\n").split("\n")
        self.sections = [Section("")]
        comment: list[str] = []
        for number, line in enumerate(self.lines):
            stripped = line.strip()
            if stripped.startswith("#"):
                text = stripped.lstrip("#").strip()
                if text and not set(text) <= set("-"):
                    comment.append(text)
                continue
            if not stripped:
                continue
            section = _SECTION.match(line)
            if section:
                self.sections.append(Section(section.group(1).strip(), " ".join(comment)))
                comment = []
                continue
            key = _KEY.match(line)
            if not key:
                comment = []
                continue
            description = " ".join(comment)
            value = key.group(4)
            kind, choices, lo, hi, decimals = _kind(value, description)
            self.sections[-1].settings.append(Setting(self.sections[-1].name, key.group(2), value, description, kind, choices, lo, hi,
                                                      decimals, number))
            comment = []
        self.sections = [s for s in self.sections if s.settings]
        if self.sections and self.sections[0].name == "" and not self.sections[0].description:
            # the file's first comment line is its heading, not the first key's: keep it off the first key
            first = self.sections[0].settings[0]
            head = self.lines[0].strip().lstrip("#").strip() if self.lines and self.lines[0].strip().startswith("#") else ""
            if head and first.description.startswith(head):
                self.sections[0].description = head
                first.description = first.description[len(head):].strip()
        return self

    def find(self, section: str, key: str) -> Setting | None:
        for s in self.sections:
            if s.name.lower() == section.lower():
                for setting in s.settings:
                    if setting.key == key:
                        return setting
        return None

    def set(self, section: str, key: str, value: str) -> bool:
        """The new value on the key's line (only the value changes). False when the file has no such key."""
        setting = self.find(section, key)
        if setting is None:
            return False
        m = _KEY.match(self.lines[setting.line])
        separator = m.group(3)
        if value and not separator.endswith((" ", "\t")):
            separator += " "  # an empty key the game wrote as "key =": "key = value", as the game's own lines read
        self.lines[setting.line] = f"{m.group(1)}{m.group(2)}{separator}{value}"
        setting.value = value
        return True

    def add_after(self, after_key: str, key: str, value: str, comment: tuple[str, ...] = ()) -> bool:
        """A new `key = value` line (with its `# comment` lines above) right under the line of `after_key`, for a setting an older
        config.ini does not have yet. False when the file has no `after_key`. The file is read again, so find() sees the new key."""
        anchor = next((s for section in self.sections for s in section.settings if s.key == after_key), None)
        if anchor is None:
            return False
        self.lines[anchor.line + 1:anchor.line + 1] = [*(f"# {line}" for line in comment), f"{key} = {value}".rstrip()]
        self._parse(self.newline.join(self.lines))
        return True

    def add_missing(self, defaults: "GameSettings", section: str, value_of=None) -> list[str]:
        """The keys of `section` that `defaults` (the game's default config.ini) has and this file does not: each goes in at the end of
        the section here with its comment lines from `defaults`, valued `value_of(key)` (None or no value_of: the default's). An older
        config.ini lacks the settings added since it was written. Returns the keys added; nothing is saved."""
        theirs = next((s for s in defaults.sections if s.name.lower() == section.lower()), None)
        added: list[str] = []
        for setting in theirs.settings if theirs else []:
            mine = next((s for s in self.sections if s.name.lower() == section.lower()), None)
            if mine is None:
                break  # (no such section here: nothing to add it under)
            if any(s.key == setting.key for other in self.sections for s in other.settings):
                continue  # (anywhere: an older file kept skate2_data above [maps])
            comment: list[str] = []
            at = setting.line - 1
            while at >= 0 and defaults.lines[at].strip().startswith("#"):
                comment.insert(0, defaults.lines[at].strip()[1:].strip())
                at -= 1
            value = value_of(setting.key) if value_of else None
            if self.add_after(mine.settings[-1].key, setting.key, setting.value if value is None else value, tuple(comment)):
                added.append(setting.key)
        return added

    def save(self) -> None:
        """Written whole to a temporary file beside it, then put in place (the game never reads half a file).

        Windows refuses the swap now and then while something has the file open for a moment (the launcher's own file
        watchers, a reader, a virus scan): about one save in six with the Settings tabs open (2026-11-28). It is tried
        again for up to half a second before giving up."""
        temp = self.path.with_name(self.path.name + ".tmp")
        temp.write_bytes(self.newline.join(self.lines).encode("utf-8"))
        for attempt in range(25):
            try:
                os.replace(temp, self.path)
                return
            except PermissionError:
                if attempt == 24:
                    raise
                time.sleep(0.02)


def config_for(executable: str) -> Path | None:
    """The game's config.ini: gamedata\\config.ini in a Community Edition game folder (backend/game_folder.py), else beside
    skate 3.exe."""
    return game_file(Path(executable).parent, "config.ini") if executable else None


# ==== mods ==== The game keeps its Game Settings > Mods switches and each built-in mod's own saved values in its working folder's
# local\ (modding/src/builtin_mods.cpp: mods.txt, mod-data\<mod id>\storage.txt). In a Community Edition folder that is
# gamedata\cache\files\local (tools/deck_viewer/playtest_layout.hpp: skate 3.exe works in gamedata\cache\files).
def game_local_dir(config: Path) -> Path:
    """The game's own local\\ folder for the config.ini `config` (gamedata\\config.ini -> gamedata\\cache\\files\\local)."""
    return Path(config).parent / "cache" / "files" / "local"


def game_mod_choices(config: Path) -> dict[str, bool]:
    """The mods switched in the game (its local\\mods.txt: `off <id>` / `on <id>`), by mod id (`pb-leaderboard`)."""
    try:
        text = (game_local_dir(config) / "mods.txt").read_text(encoding="utf-8", errors="replace")
    except OSError:
        return {}
    choices: dict[str, bool] = {}
    for line in text.splitlines():
        word, _, mod_id = line.strip().partition(" ")
        if word in ("on", "off") and mod_id:
            choices[mod_id.strip()] = word == "on"
    return choices


def _mod_storage(config: Path, mod_id: str) -> Path:
    return game_local_dir(config) / "mod-data" / mod_id / "storage.txt"


def mod_flag(config: Path, mod_id: str, key: str, fallback: bool) -> bool:
    """One switch a built-in mod's page keeps (its storage's `key<TAB>b:0|1` line); `fallback` when it was never set."""
    try:
        text = _mod_storage(config, mod_id).read_text(encoding="utf-8", errors="replace")
    except OSError:
        return fallback
    for line in text.splitlines():
        name, tab, value = line.rstrip("\r").partition("\t")
        if tab and name == key and value.startswith("b:") and len(value) > 2:
            return value[2] != "0"
    return fallback


def set_mod_flag(config: Path, mod_id: str, key: str, on: bool) -> None:
    """Set that switch, the mod's other saved values kept (written as the game writes the file: sorted, one per line)."""
    path = _mod_storage(config, mod_id)
    values: dict[str, str] = {}
    try:
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            name, tab, value = line.rstrip("\r").partition("\t")
            if tab and len(value) >= 2:
                values[name] = value
    except FileNotFoundError:
        pass
    values[key] = "b:1" if on else "b:0"
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_name(path.name + ".tmp")
    temp.write_bytes("".join(f"{k}\t{v}\r\n" for k, v in sorted(values.items())).encode("utf-8"))
    os.replace(temp, path)
