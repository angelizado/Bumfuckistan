"""Saved Skaters (user 2026-12-15: "make it so you can see swap/saved skaters in the launcher and export and import those saved skaters,
if exported pack has custom shi pack the sce file into it too so the cosmetics transport").

The game keeps each Swap Skater setup as <profile>\\Skater Setups\\setup_NNN.s3setup (assets/skater_setups.cpp, research/SKATER_SETUPS.md):
"S3SETUP\\0", u32 version 1, u32-length name, u32-length Create-A-Skater record, u32 card photo present (then u32 width, height, format,
mips and the u32-length pixels: 128 x 256 big-endian ARGB) and, in newer files, the u32-length host text (all little-endian u32s).

An export (.sceskater) is a zip: skater.s3setup (the setup file as it is), skater.json ({"schema_version": 1, "name", "packs"}) and
packs/<id>.sce for each cosmetics pack of an item the skater wears (bought-only items are left out), packed from the installed mod as the launcher installs folders. Which
packs: the game says (skate 3.exe --setup-packs FILE --cosmetics-dir <the launcher's mods>), since only it resolves an item's id. An
import installs and enables the packs not installed here yet (an installed one stays as it is, and is enabled) and adds the setup
as the next setup_NNN."""
from __future__ import annotations

import io
import json
import os
import re
import tempfile
import uuid
import zipfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable

from backend.errors import ConfirmationRequired, ValidationError
from backend.game_folder import game_file

MAGIC = b"S3SETUP\0"
EXTENSION = ".sceskater"
TIMEOUT_MS = 180_000                   # the game opens its part data and the packs, answers and exits
MAX_UNPACKED = 2 * 1024 * 1024 * 1024  # packs with meshes run to tens of MB; nothing real comes near this
ARGB8 = 0x18280086                     # the card photo's format (research/CAS_SKATER_PHOTO.md)
_SETUP = re.compile(r"setup_(\d+)\.s3setup", re.IGNORECASE)


@dataclass
class SavedSkater:
    id: str                                    # setup_001 ...
    name: str
    path: Path
    photo: tuple[int, int, bytes] | None = None  # (width, height, RGBA bytes, top-down) of the card photo


def setups_folder(executable: Path) -> Path:
    """Where the game keeps the setups: beside the profile save (gamedata\\profile in a Community Edition folder)."""
    return game_file(executable.parent, "profile") / "Skater Setups"


def read_setup(data: bytes, path: Path = Path()) -> SavedSkater:
    """A setup file's name and card photo. Raises ValidationError for a file that is not one or is cut short."""
    if not data.startswith(MAGIC):
        raise ValidationError(f"{path.name or 'The file'} is not a saved skater.")
    at = len(MAGIC)

    def u32() -> int:
        nonlocal at
        if at + 4 > len(data):
            raise ValidationError(f"{path.name or 'The saved skater'} is cut short.")
        at += 4
        return int.from_bytes(data[at - 4:at], "little")

    def blob() -> bytes:
        nonlocal at
        n = u32()
        if at + n > len(data):
            raise ValidationError(f"{path.name or 'The saved skater'} is cut short.")
        at += n
        return data[at - n:at]

    if (version := u32()) != 1:
        raise ValidationError(f"{path.name or 'The saved skater'} is version {version}, which this launcher does not read.")
    name = blob().decode("utf-8", "replace")
    blob()  # the record
    photo = None
    if u32():
        width, height, fmt, _mips = u32(), u32(), u32(), u32()
        pixels = blob()
        if fmt == ARGB8 and 0 < width <= 4096 and 0 < height <= 4096 and len(pixels) >= width * height * 4:
            argb, rgba = pixels[:width * height * 4], bytearray(width * height * 4)
            rgba[0::4], rgba[1::4], rgba[2::4], rgba[3::4] = argb[1::4], argb[2::4], argb[3::4], argb[0::4]
            photo = (width, height, bytes(rgba))
    match = _SETUP.fullmatch(path.name)
    return SavedSkater(path.stem if match else "", name, path, photo)


def list_setups(folder: Path) -> list[SavedSkater]:
    """The setups in the game's order (setup_001, setup_002, ...); files that do not read are left out."""
    found = []
    for path in folder.glob("setup_*.s3setup") if folder.is_dir() else ():
        match = _SETUP.fullmatch(path.name)
        if not match:
            continue
        try:
            found.append((int(match.group(1)), read_setup(path.read_bytes(), path)))
        except (OSError, ValidationError):
            continue
    return [setup for _, setup in sorted(found, key=lambda pair: pair[0])]


def next_setup_path(folder: Path) -> Path:
    """The next setup's file, as the game numbers them (SkaterSetups::add: the highest number + 1)."""
    numbers = [int(m.group(1)) for p in folder.glob("setup_*.s3setup") if (m := _SETUP.fullmatch(p.name))] if folder.is_dir() else []
    return folder / f"setup_{max(numbers, default=0) + 1:03d}.s3setup"


# ---- export

@dataclass
class PacksRun:
    command: list[str]
    cwd: Path
    work: Path
    report: Path


def packs_run(executable: Path, setup: Path, mods: Path, work_root: Path) -> PacksRun:
    """The game's command that names the packs of the items `setup`'s skater wears, read from the installed mods (`mods`)."""
    if not executable.is_file():
        raise ValidationError("Set the game (skate 3.exe) on the Settings page first.")
    work = work_root / f"export-{uuid.uuid4().hex[:10]}"
    work.mkdir(parents=True, exist_ok=True)
    report = work / "packs.txt"
    command = [str(executable), "--hidden", "--mute-audio", "--no-controller", "--setup-packs", str(setup),
               "--cosmetics-dir", str(mods), "--export-report", str(report)]
    return PacksRun(command, executable.parent, work, report)


def read_packs_report(run: PacksRun, exit_code: int) -> tuple[list[str], int]:
    """(the pack ids, how many custom ids no installed pack has). Raises ValidationError when the game gave no answer."""
    try:
        lines = run.report.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        lines = []
    if "ok" not in lines:
        failed = next((line[len("failed: "):] for line in lines if line.startswith("failed: ")), "")
        raise ValidationError(failed or f"The game closed (code {exit_code}) without naming the skater's packs. "
                                        "Its log is gamedata\\last_run.log beside skate 3.exe.")
    packs = [line[5:].strip() for line in lines if line.startswith("pack ")]
    return packs, sum(1 for line in lines if line.startswith("unknown "))


def pack_folder(folder: Path) -> bytes:
    """An installed mod as an .sce (zip), as the launcher packs a mod folder (ModManager.install_folder)."""
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(folder.rglob("*")):
            if path.is_file() and not path.name.startswith(".sce-"):
                archive.write(path, path.relative_to(folder).as_posix())
    return buffer.getvalue()


def export(skater: SavedSkater, packs: list[str], mods: Path, out: Path) -> list[str]:
    """Writes the .sceskater `out` (through a temporary file beside it). Returns the packs it holds (an id with no installed folder is
    left out)."""
    held = [pack for pack in packs if (mods / pack / "info.json").is_file()]
    temp = out.with_name(f".{out.name}.{uuid.uuid4().hex[:8]}.tmp")
    try:
        with zipfile.ZipFile(temp, "w", zipfile.ZIP_DEFLATED) as archive:
            archive.write(skater.path, "skater.s3setup")
            archive.writestr("skater.json", json.dumps({"schema_version": 1, "name": skater.name, "packs": held}, indent=2) + "\n")
            for pack in held:  # (already compressed: stored as they are)
                archive.writestr(zipfile.ZipInfo(f"packs/{pack}.sce"), pack_folder(mods / pack), compress_type=zipfile.ZIP_STORED)
        os.replace(temp, out)
    finally:
        temp.unlink(missing_ok=True)
    return held


# ---- import

@dataclass
class Imported:
    setup: Path
    name: str
    installed: list[str] = field(default_factory=list)  # packs installed now
    kept: list[str] = field(default_factory=list)       # packs already installed here (enabled, not replaced)


def import_skater(path: Path, folder: Path, install: Callable[[Path], str], enable: Callable[[str], None]) -> Imported:
    """Adds the .sceskater `path` to the setups `folder`: its packs first (`install(sce)` returns the mod id and raises
    ConfirmationRequired for one already installed, which is kept; `enable(id)` turns each on), then the setup file."""
    try:
        archive = zipfile.ZipFile(path)
    except (OSError, zipfile.BadZipFile) as exc:
        raise ValidationError(f"{path.name} is not an exported skater: {exc}") from exc
    with archive:
        if sum(info.file_size for info in archive.infolist()) > MAX_UNPACKED:
            raise ValidationError(f"{path.name} unpacks to more than {MAX_UNPACKED // (1024 ** 3)} GB: not an exported skater.")
        try:
            setup = archive.read("skater.s3setup")
        except KeyError as exc:
            raise ValidationError(f"{path.name} holds no saved skater (skater.s3setup).") from exc
        skater = read_setup(setup, Path("skater.s3setup"))
        result = Imported(Path(), skater.name)
        packs = [n for n in archive.namelist() if n.startswith("packs/") and n.lower().endswith(".sce") and "/" not in n[6:]]
        with tempfile.TemporaryDirectory(prefix="sce-skater-") as temp:
            for name in packs:
                sce = Path(temp) / Path(name).name
                sce.write_bytes(archive.read(name))
                try:
                    mod_id = install(sce)
                    result.installed.append(mod_id)
                except ConfirmationRequired:
                    with zipfile.ZipFile(sce) as pack:
                        mod_id = str(json.loads(pack.read("info.json")).get("id", ""))
                    result.kept.append(mod_id)
                if mod_id:
                    enable(mod_id)
    folder.mkdir(parents=True, exist_ok=True)
    target = next_setup_path(folder)
    temp_file = target.with_name(target.name + ".tmp")
    temp_file.write_bytes(setup)
    os.replace(temp_file, target)
    result.setup = target
    return result
