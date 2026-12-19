"""The game files a Community Edition folder needs, and how the launcher helps the player pick them.

The game (tools/deck_viewer/playtest_layout.hpp) finds them in `gamedata\\` beside `skate 3.exe`:
  Skate 3 disc image     any Xbox 360 disc image (XDVDFS) in gamedata\\, else the path written in gamedata\\iso.txt
                         (the game reads the ISO where it is, never copies it)
  Title Update 3         a bare default.xexp or an STFS title-update package, in gamedata\\ or gamedata\\DLC\\
  Skate 3 DLC            STFS packages in gamedata\\DLC\\
  Skate 2                config.ini `skate2_data` = a Skate 2 disc image or a folder holding data\\db\\db.big
  Skate 1                config.ini `skate1_data` = the Skate 1 disc image (Skate 1 has no DLC and no title update), or a folder
                         holding data\\content\\world\\stream\\BAM.xst; the game reads the image in place, nothing is extracted
  Skate It               config.ini `skate_it_data` = a DECRYPTED Skate It Wii disc image, or the folder Dolphin's "Extract Entire
                         Disc" writes (its maps only: data\\level\\DIST_Sk8it_<World>). An encrypted Wii image is refused: the game
                         holds no Wii key (research/SKATE_IT_WORLD.md)
Picked files are linked into the folder (a hard link on the same drive, else a copy); the player's own file is never moved,
changed or written to. Reading a disc image or package header here is read-only and small: the disc volume check plus a path
lookup, and the package header fields (a vendored slice of tools/setup/xdvdfs.py and tools/setup/stfs.py, because the launcher
is frozen with PyInstaller and cannot import from tools/).

A game that is not ready yet is listed with `GameEntry(..., available=False, note=...)` ("coming later"); to add one, make it
available and add its rows in `GameFiles.items` and its actions in `GameFiles.pick`.
"""
from __future__ import annotations

import mmap
import os
import re
import shutil
import struct
from dataclasses import dataclass, field
from pathlib import Path

from .game_folder import gamedata_of
from .game_settings import GameSettings, config_for

SECTOR = 2048
MAGIC = b"MICROSOFT*XBOX*MEDIA"
PARTITION_OFFSETS = (0, 0x0FD90000, 0x02080000, 0x18300000)
STFS_MAGICS = (b"LIVE", b"PIRS", b"CON ")
SKATE3_TITLE = 0x454108E6
TITLE_UPDATE_TYPE = 0xB0000
SKATE1_MARKER = "data/content/world/stream/BAM.xst"   # what only a Skate 1 disc (or its data folder) holds: San Vanelona's world stream
SKATE1_COMMENT = ("Your Skate 1: its disc image (the Xbox 360 .iso, read in place; Skate 1 had no DLC), or a folder holding",
                  "data\\content\\world\\stream\\BAM.xst. Adds San Vanelona as it was in Skate 1 to the map list. Empty = no Skate 1.")
SKATE_IT_COMMENT = ("Your Skate It (Wii): a decrypted copy of its disc image, or the folder Dolphin's \"Extract Entire Disc\" writes.",
                    "Adds Skate It's maps to the map list. An encrypted disc image cannot be read. Empty = no Skate It.")
WII_MAGIC = 0x5D1C9EA3   # a Wii disc header's magic word at +0x18; +0x61 = 1 marks its partitions unencrypted
SKATE_IT_GAME = b"RVS"   # Skate It's game id (RVSE69, RVSP69, ...)


def skate_it_folder(path: Path) -> Path | None:
    """The folder holding Skate It's level\\ (the path, data\\, files\\data\\ or DATA\\files\\data\\), or None."""
    for base in (path, path / "data", path / "files" / "data", path / "DATA" / "files" / "data"):
        level = base / "level"
        try:
            if any(d.is_dir() and d.name.lower().startswith("dist_sk8it_") and (d / f"{d.name}_Pres.wst").is_file()
                   for d in level.iterdir()):
                return base
        except OSError:
            continue
    return None


def wii_image(path: Path) -> str | None:
    """"decrypted" or "encrypted" for a Skate It Wii disc image, "other" for another Wii game's, None for anything else."""
    try:
        with Path(path).open("rb") as handle:
            head = handle.read(0x64)
    except OSError:
        return None
    if len(head) < 0x64 or struct.unpack_from(">I", head, 0x18)[0] != WII_MAGIC:
        return None
    if head[:3] != SKATE_IT_GAME:
        return "other"
    return "decrypted" if head[0x61] else "encrypted"
ONLINE_NAME = re.compile(r"^[A-Za-z0-9 \-_']{0,16}$")
ISO_NOTE_LINES = ("# Your Skate 3 disc image, chosen when the game asked for it (the game reads it where it is).",
                  "# Delete this file to choose another one, or put the ISO itself in this folder.")


class GameFileError(Exception):
    """A pick that cannot be used; the message is shown to the player as it is."""


@dataclass(frozen=True)
class GameEntry:
    key: str
    title: str
    available: bool = True
    note: str = ""


GAMES = (
    GameEntry("skate3", "Skate 3"),
    GameEntry("skate2", "Skate 2"),
    GameEntry("skate1", "Skate 1"),
    GameEntry("skateit", "Skate It"),
)


@dataclass
class FileItem:
    """One row of the dialog: what it is, whether the game has it, and the buttons that pick it."""
    key: str
    game: str
    label: str
    status: str                      # "ok", "missing" (needed to play), "optional" or "soon"
    detail: str
    picks: tuple[tuple[str, str], ...] = ()   # (button text, action)


@dataclass
class PickResult:
    message: str
    added: list[Path] = field(default_factory=list)
    skipped: list[tuple[Path, str]] = field(default_factory=list)


# ---- disc image (XDVDFS) -------------------------------------------------------------------------------------------

def _partition(data: mmap.mmap) -> tuple[int, int, int] | None:
    """(partition offset, root sector, root size) of the game volume, or None."""
    for offset in PARTITION_OFFSETS:
        at = offset + 32 * SECTOR
        if at + SECTOR <= len(data) and data[at:at + 20] == MAGIC and data[at + 0x7EC:at + 0x7EC + 20] == MAGIC:
            root_sector, root_size = struct.unpack_from("<II", data, at + 20)
            return offset, root_sector, root_size
    return None


def _lookup(data: mmap.mmap, partition: int, sector: int, size: int, name: str) -> tuple[int, int, int] | None:
    """The entry called `name` (case-insensitive) in one directory: (attributes, sector, size)."""
    base = partition + sector * SECTOR
    if size == 0 or base + size > len(data):
        return None
    pending, seen = [0], set()
    while pending:
        rel = pending.pop()
        if rel in seen or rel + 14 > size:
            continue
        seen.add(rel)
        left, right, start, length, attrs, name_len = struct.unpack_from("<HHIIBB", data, base + rel)
        if left == 0xFFFF and right == 0xFFFF:
            continue
        found = bytes(data[base + rel + 14:base + rel + 14 + name_len]).decode("latin-1")
        if found.lower() == name.lower():
            return attrs, start, length
        if left:
            pending.append(left * 4)
        if right:
            pending.append(right * 4)
    return None


def disc_has(path: Path, wanted: str | None) -> bool | None:
    """None when `path` is not an Xbox 360 disc image; else whether it holds the file `wanted` ("data/big/db.big"). With
    wanted=None it only checks that the file is an image (True)."""
    try:
        with Path(path).open("rb") as handle:
            try:
                data = mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ)
            except ValueError:
                return None
            try:
                volume = _partition(data)
                if volume is None:
                    return None
                if wanted is None:
                    return True
                partition, sector, size = volume
                parts = wanted.split("/")
                for number, part in enumerate(parts):
                    entry = _lookup(data, partition, sector, size, part)
                    if entry is None:
                        return False
                    attrs, sector, size = entry
                    if (number < len(parts) - 1) != bool(attrs & 0x10):
                        return False
                return True
            finally:
                data.close()
    except (OSError, struct.error):
        return None


def is_disc_image(path: Path) -> bool:
    return disc_has(path, None) is True


# ---- STFS package header -------------------------------------------------------------------------------------------

def stfs_header(path: Path) -> tuple[int, int] | None:
    """(title id, content type) of an STFS package, or None when the file is not one."""
    try:
        with Path(path).open("rb") as handle:
            head = handle.read(0x380)
    except OSError:
        return None
    if len(head) < 0x380 or head[:4] not in STFS_MAGICS or head[0x379] != 0x24:
        return None
    return struct.unpack_from(">I", head, 0x360)[0], struct.unpack_from(">I", head, 0x344)[0]


def is_title_update(path: Path) -> bool:
    if Path(path).name.lower() == "default.xexp":
        return Path(path).is_file()
    return stfs_header(path) == (SKATE3_TITLE, TITLE_UPDATE_TYPE)


def is_skate3_dlc(path: Path) -> bool:
    header = stfs_header(path)
    return header is not None and header[0] == SKATE3_TITLE and header[1] != TITLE_UPDATE_TYPE


def bring_in(source: Path, folder: Path) -> str:
    """`source` into `folder` under its own name: a hard link on the same drive, else a copy ("already there" when it is)."""
    folder.mkdir(parents=True, exist_ok=True)
    dest = folder / source.name
    try:
        if dest.exists() and os.path.samefile(dest, source):
            return "already there"
    except OSError:
        pass
    if dest.exists():
        dest.unlink()
    try:
        os.link(source, dest)
        return "linked"
    except OSError:
        shutil.copy2(source, dest)
        return "copied"


def valid_online_name(name: str) -> bool:
    """Up to 16 letters, digits, spaces, - _ ' ; empty is allowed (the game then uses "Skater")."""
    return bool(ONLINE_NAME.match(name))


def find_setting(settings: GameSettings, key: str):
    """The setting called `key` in whichever section holds it, or None."""
    for section in settings.sections:
        for setting in section.settings:
            if setting.key == key:
                return setting
    return None


def set_option(settings: GameSettings, key: str, value: str) -> bool:
    """Change `key` wherever it sits in config.ini (only its value changes); False when the file has no such key."""
    setting = find_setting(settings, key)
    return settings.set(setting.section, key, value) if setting is not None else False


# ---- the game folder -----------------------------------------------------------------------------------------------

class GameFiles:
    """The files of one game folder (the folder holding `skate 3.exe`), which has a `gamedata\\` folder."""

    def __init__(self, game_dir: Path):
        self.game_dir = Path(game_dir)
        data = gamedata_of(self.game_dir)
        if data is None:
            raise GameFileError("This game folder has no gamedata folder.")
        self.data = data

    # -- Skate 3 --
    @property
    def iso_note(self) -> Path:
        return self.data / "iso.txt"

    def skate3_iso(self) -> tuple[Path | None, str]:
        """(the disc image, "gamedata" or "iso.txt"), or (None, "")."""
        try:
            files = sorted((p for p in self.data.iterdir() if p.is_file()), key=lambda p: (p.suffix.lower() != ".iso", p.name.lower()))
        except OSError:
            files = []
        for path in files:
            if is_disc_image(path):
                return path, "gamedata"
        try:
            lines = self.iso_note.read_bytes().decode("utf-8-sig", errors="replace").splitlines()
        except OSError:
            return None, ""
        for line in lines:
            if line.strip() and not line.startswith("#"):
                path = Path(line.strip())
                return (path, "iso.txt") if path.is_file() and is_disc_image(path) else (None, "")
        return None, ""

    def skate3_tu(self) -> Path | None:
        for folder in (self.data, self.data / "DLC"):
            try:
                for path in sorted(folder.iterdir()):
                    if path.is_file() and is_title_update(path):
                        return path
            except OSError:
                continue
        return None

    def skate3_dlc(self) -> list[Path]:
        try:
            return [p for p in sorted((self.data / "DLC").iterdir()) if p.is_file() and is_skate3_dlc(p)]
        except OSError:
            return []

    def skate3_ready(self) -> bool:
        """The game can start: the disc image and Title Update 3 are both there."""
        return self.skate3_iso()[0] is not None and self.skate3_tu() is not None

    def pick_skate3_iso(self, path: Path) -> PickResult:
        path = Path(path)
        has = disc_has(path, "data/big/db.big")
        if has is None:
            raise GameFileError(f"{path.name} is not an Xbox 360 game disc image.")
        if not has:
            raise GameFileError(f"{path.name} is a disc image, but not a Skate 3 disc (it has no data/big/db.big).")
        if path.resolve().parent != self.data.resolve():
            self.iso_note.write_bytes(("\r\n".join((*ISO_NOTE_LINES, str(path))) + "\r\n").encode("utf-8"))
        return PickResult(f"Skate 3 disc image: {path} (read where it is, not copied).", [path])

    def pick_skate3_tu(self, path: Path) -> PickResult:
        path = Path(path)
        if not is_title_update(path):
            raise GameFileError(f"{path.name} is not the Skate 3 Title Update 3 (a default.xexp, or the "
                                "TU_12K2276_000000C000000.00000000000O3 package).")
        how = bring_in(path, self.data)
        return PickResult(f"Title Update 3: {path.name} ({how}).", [path])

    def _add_dlc(self, paths: list[Path], folder: Path, game: str) -> PickResult:
        result = PickResult("")
        for path in map(Path, paths):
            header = stfs_header(path)
            if header is None:
                result.skipped.append((path, "not an Xbox 360 package"))
            elif (header[0] == SKATE3_TITLE) != (game == "Skate 3"):
                result.skipped.append((path, "a Skate 3 package: add it under Skate 3" if game == "Skate 2"
                                       else "a package for another game, not Skate 3"))
            elif header[1] == TITLE_UPDATE_TYPE:
                result.skipped.append((path, "a title update, not DLC"))
            else:
                bring_in(path, folder)
                result.added.append(path)
        result.message = f"Added {len(result.added)} {game} DLC package(s)" + (f", skipped {len(result.skipped)}." if result.skipped else ".")
        return result

    def add_skate3_dlc(self, paths: list[Path]) -> PickResult:
        return self._add_dlc(paths, self.data / "DLC", "Skate 3")

    # -- Skate 2 --
    @property
    def config(self) -> Path:
        return config_for(str(self.game_dir / "skate 3.exe"))

    def skate2_value(self) -> str:
        if not self.config.is_file():
            return ""
        setting = find_setting(GameSettings(self.config).load(), "skate2_data")
        return setting.value.strip() if setting else ""

    def skate2_state(self) -> tuple[bool, str]:
        """(usable, text): the chosen Skate 2 disc image or folder and whether it holds data/db/db.big."""
        value = self.skate2_value()
        if not value:
            return False, "missing"
        path = Path(value)
        if path.is_dir():
            ok = (path / "data" / "db" / "db.big").is_file()
        elif path.is_file():
            ok = disc_has(path, "data/db/db.big") is True
        else:
            return False, f"{value} (not found)"
        return ok, value if ok else f"{value} (no Skate 2 data in it)"

    def pick_skate2(self, path: Path) -> PickResult:
        path = Path(path)
        if path.is_dir():
            if not (path / "data" / "db" / "db.big").is_file():
                raise GameFileError(f"{path.name} has no data\\db\\db.big: choose the folder that holds Skate 2's data folder.")
        else:
            has = disc_has(path, "data/db/db.big")
            if has is None:
                raise GameFileError(f"{path.name} is not an Xbox 360 game disc image.")
            if not has:
                raise GameFileError(f"{path.name} is a disc image, but not a Skate 2 disc (it has no data/db/db.big).")
        if not self.config.is_file():
            raise GameFileError("Start the game once to make its settings file (config.ini), then pick Skate 2.")
        settings = GameSettings(self.config).load()
        if not set_option(settings, "skate2_data", str(path)):
            raise GameFileError("This config.ini has no skate2_data setting (an older build).")
        settings.save()
        return PickResult(f"Skate 2: {path}", [path])

    @property
    def skate2_dlc_folder(self) -> Path:
        return self.data / "skate2" / "DLC"

    def skate2_dlc(self) -> list[Path]:
        try:
            return [p for p in sorted(self.skate2_dlc_folder.iterdir()) if p.is_file()]
        except OSError:
            return []

    def add_skate2_dlc(self, paths: list[Path]) -> PickResult:
        return self._add_dlc(paths, self.skate2_dlc_folder, "Skate 2")

    # -- Skate 1 (no DLC, no title update: the disc image is all there is) --
    def skate1_value(self) -> str:
        if not self.config.is_file():
            return ""
        setting = find_setting(GameSettings(self.config).load(), "skate1_data")
        return setting.value.strip() if setting else ""

    @staticmethod
    def _skate1_folder_ok(path: Path) -> bool:
        """A data folder with San Vanelona's world stream: the folder holding content\\, or the one holding data\\content\\."""
        return any((base / "content" / "world" / "stream" / "BAM.xst").is_file() for base in (path, path / "data"))

    def skate1_state(self) -> tuple[bool, str]:
        """(usable, text): the chosen Skate 1 disc image or data folder and whether it holds San Vanelona's world stream."""
        value = self.skate1_value()
        if not value:
            return False, "missing"
        path = Path(value)
        if path.is_dir():
            ok = self._skate1_folder_ok(path)
        elif path.is_file():
            ok = disc_has(path, SKATE1_MARKER) is True
        else:
            return False, f"{value} (not found)"
        return ok, value if ok else f"{value} (no Skate 1 data in it)"

    def pick_skate1(self, path: Path) -> PickResult:
        path = Path(path)
        if path.is_dir():
            if not self._skate1_folder_ok(path):
                raise GameFileError(f"{path.name} has no content\\world\\stream\\BAM.xst: choose the folder that holds Skate 1's "
                                    "data folder.")
        else:
            has = disc_has(path, SKATE1_MARKER)
            if has is None:
                raise GameFileError(f"{path.name} is not an Xbox 360 game disc image.")
            if not has:
                raise GameFileError(f"{path.name} is a disc image, but not a Skate 1 disc (it has no {SKATE1_MARKER}).")
        if not self.config.is_file():
            raise GameFileError("Start the game once to make its settings file (config.ini), then pick Skate 1.")
        settings = GameSettings(self.config).load()
        if not set_option(settings, "skate1_data", str(path)):
            # a config.ini of an older build has no such line yet: put it under skate2_data's
            if not settings.add_after("skate2_data", "skate1_data", str(path), SKATE1_COMMENT):
                raise GameFileError("This config.ini has no skate1_data setting (an older build).")
        settings.save()
        return PickResult(f"Skate 1: {path} (read where it is, not copied).", [path])

    # -- Skate It (Wii; its maps only): a decrypted disc image or a Dolphin extract --
    def skate_it_value(self) -> str:
        if not self.config.is_file():
            return ""
        setting = find_setting(GameSettings(self.config).load(), "skate_it_data")
        return setting.value.strip() if setting else ""

    def skate_it_state(self) -> tuple[bool, str]:
        """(usable, text): the chosen Skate It disc image or folder and whether the game can read its maps."""
        value = self.skate_it_value()
        if not value:
            return False, "missing"
        path = Path(value)
        if path.is_dir():
            ok = skate_it_folder(path) is not None
            return ok, value if ok else f"{value} (no Skate It maps in it)"
        if path.is_file():
            kind = wii_image(path)
            if kind == "decrypted":
                return True, value
            return False, f"{value} (" + ("encrypted: extract it with Dolphin" if kind == "encrypted" else "not a Skate It disc image") + ")"
        return False, f"{value} (not found)"

    def pick_skate_it(self, path: Path) -> PickResult:
        path = Path(path)
        if path.is_dir():
            if skate_it_folder(path) is None:
                raise GameFileError(f"{path.name} has no Skate It maps (data\\level\\DIST_Sk8it_...): choose the folder Dolphin's "
                                    "\"Extract Entire Disc\" made.")
        else:
            kind = wii_image(path)
            if kind is None:
                raise GameFileError(f"{path.name} is not a Wii disc image.")
            if kind == "other":
                raise GameFileError(f"{path.name} is a Wii disc image, but not Skate It.")
            if kind == "encrypted":
                raise GameFileError(f"{path.name} is encrypted, and the game holds no Wii key. In Dolphin, right-click Skate It > "
                                    "Extract Entire Disc, then choose that folder here.")
        if not self.config.is_file():
            raise GameFileError("Start the game once to make its settings file (config.ini), then pick Skate It.")
        settings = GameSettings(self.config).load()
        if not set_option(settings, "skate_it_data", str(path)):
            # a config.ini of an older build has no such line yet: put it under skate1_data's (else skate2_data's)
            if not (settings.add_after("skate1_data", "skate_it_data", str(path), SKATE_IT_COMMENT)
                    or settings.add_after("skate2_data", "skate_it_data", str(path), SKATE_IT_COMMENT)):
                raise GameFileError("This config.ini has no skate_it_data setting (an older build).")
        settings.save()
        return PickResult(f"Skate It: {path} (read where it is, not copied).", [path])

    # -- the rows --
    def items(self) -> list[FileItem]:
        iso, where = self.skate3_iso()
        tu = self.skate3_tu()
        dlc = self.skate3_dlc()
        s2_ok, s2_text = self.skate2_state()
        s2_dlc = self.skate2_dlc()
        s1_ok, s1_text = self.skate1_state()
        rows = [
            FileItem("skate3_iso", "Skate 3", "Disc image", "ok" if iso else "missing",
                     (f"{iso}" + (" (from iso.txt)" if where == "iso.txt" else "")) if iso
                     else "Your Skate 3 Xbox 360 .iso (needed to play)",
                     (("ISO...", "skate3_iso"),)),
            FileItem("skate3_tu", "Skate 3", "Title Update 3", "ok" if tu else "missing",
                     tu.name if tu else "TU_12K2276 package or default.xexp (needed to play)",
                     (("File...", "skate3_tu"),)),
            FileItem("skate3_dlc", "Skate 3", "DLC", "ok" if dlc else "optional",
                     f"{len(dlc)} package(s) in gamedata\\DLC" if dlc else "Optional: the DLC maps, clothes and boards",
                     (("Add DLC...", "skate3_dlc"),)),
            FileItem("skate2_data", "Skate 2", "Disc image or folder", "ok" if s2_ok else "optional",
                     s2_text if s2_text != "missing" else "Optional: Skate 2's challenges online and San Vanelona",
                     (("ISO...", "skate2_iso"), ("Folder...", "skate2_folder"))),
            FileItem("skate2_dlc", "Skate 2", "DLC", "ok" if s2_dlc else "optional",
                     (f"{len(s2_dlc)} package(s) in gamedata\\skate2\\DLC" if s2_dlc else "Optional")
                     + ", kept for later (not read by the game yet)", (("Add DLC...", "skate2_dlc"),)),
        ]
        # Skate 1: the disc image only (the game had no DLC)
        rows.append(FileItem("skate1_data", "Skate 1", "Disc image", "ok" if s1_ok else "optional",
                             s1_text if s1_text != "missing" else "Optional: San Vanelona as it was in Skate 1 (the game had no DLC)",
                             (("ISO...", "skate1_iso"),)))
        # Skate It: its maps, from a decrypted disc image or a Dolphin extract
        si_ok, si_text = self.skate_it_state()
        rows.append(FileItem("skate_it_data", "Skate It", "Decrypted disc image or folder", "ok" if si_ok else "optional",
                             si_text if si_text != "missing" else "Optional: Skate It's maps (Wii: a decrypted copy or a Dolphin extract)",
                             (("ISO...", "skate_it_iso"), ("Folder...", "skate_it_folder"))))
        for entry in GAMES:
            if not entry.available:
                rows.append(FileItem(entry.key, entry.title, "Disc image and DLC", "soon", entry.note))
        return rows

    def pick(self, action: str, paths: list[Path]) -> PickResult:
        """Do one pick: `action` is the second part of a FileItem button."""
        if action == "skate3_iso":
            return self.pick_skate3_iso(paths[0])
        if action == "skate3_tu":
            return self.pick_skate3_tu(paths[0])
        if action == "skate3_dlc":
            return self.add_skate3_dlc(paths)
        if action in ("skate2_iso", "skate2_folder"):
            return self.pick_skate2(paths[0])
        if action == "skate2_dlc":
            return self.add_skate2_dlc(paths)
        if action in ("skate1_iso", "skate1_folder"):
            return self.pick_skate1(paths[0])
        if action in ("skate_it_iso", "skate_it_folder"):
            return self.pick_skate_it(paths[0])
        raise GameFileError(f"Unknown pick: {action}")
