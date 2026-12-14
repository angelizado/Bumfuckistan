"""CFSS Importer (user 2026-12-14: "have a new tab call it cfss importer it needs to be able to read cfss files, its a old format i made
for rpcs3 ages ago, make it so it reads all the textures in this, make them into custom cosmetics, and then make swap skater that is the
skater in the save file with the same name as the cfss file"; "always do player 1").

A .cfss is a zip: config.json ({"title", "date", "desc"}), skater.png, ALIAS_SKATER/SKATER.P (a PS3 profile save) and
CHARACTER_TEXTURES/0x<id>.psg (PS3 textures standing in for Create-A-Skater texture <id>). The launcher unpacks it; the game makes the
cosmetics pack and the Swap Skater setup (skate 3.exe --import-cfss FOLDER NAME PACK_OUT; assets/cfss_import.hpp), since only it reads
the game's part data and the save. The launcher then installs and enables the pack like any cosmetics mod."""
from __future__ import annotations

import json
import shutil
import uuid
import zipfile
from dataclasses import dataclass
from pathlib import Path

from backend.errors import ValidationError

TIMEOUT_MS = 180_000            # the game opens its part data, writes the pack and the setup, and exits
MAX_UNPACKED = 512 * 1024 * 1024  # a skater package is a few MB; anything near this is not one


@dataclass
class CfssRun:
    command: list[str]
    cwd: Path
    work: Path         # this import's folder (removed by finish)
    pack: Path         # the cosmetics pack the game writes
    report: Path       # the game's result line ("imported ..." / "failed: ...")
    name: str          # the Swap Skater's name: the .cfss file's
    description: str   # config.json's "desc", for the pack


def import_run(executable: Path, cfss: Path, work_root: Path) -> CfssRun:
    """Unpacks `cfss` and builds the game's command. Raises ValidationError for no game or a file that is not a .cfss."""
    if not executable.is_file():
        raise ValidationError("Set the game (skate 3.exe) on the Settings page first.")
    try:
        archive = zipfile.ZipFile(cfss)
    except (OSError, zipfile.BadZipFile) as exc:
        raise ValidationError(f"{cfss.name} is not a .cfss package: {exc}") from exc
    work = work_root / f"cfss-{uuid.uuid4().hex[:10]}"
    with archive:
        if sum(info.file_size for info in archive.infolist()) > MAX_UNPACKED:
            raise ValidationError(f"{cfss.name} unpacks to more than {MAX_UNPACKED // (1024 * 1024)} MB: not a skater package.")
        names = [n.replace("\\", "/").lower() for n in archive.namelist()]
        if not any(n.endswith("skater.p") for n in names):
            raise ValidationError(f"{cfss.name} holds no save (ALIAS_SKATER/SKATER.P).")
        archive.extractall(work / "package")  # zipfile drops absolute paths and ".." parts: nothing lands outside
    description = ""
    try:
        config = json.loads((work / "package" / "config.json").read_text(encoding="utf-8-sig"))
        description = str(config.get("desc", "")).strip() if isinstance(config, dict) else ""
    except (OSError, ValueError):
        pass
    name = cfss.stem.strip() or "CFSS Skater"
    report = work / "report.txt"
    command = [str(executable), "--hidden", "--mute-audio", "--no-controller",
               "--import-cfss", str(work / "package"), name, str(work / "pack"), "--export-report", str(report)]
    return CfssRun(command, executable.parent, work, work / "pack", report, name, description)


def read_report(run: CfssRun, exit_code: int) -> tuple[bool, str]:
    """(imported, what to show): the game's own line, or why there is none. On success the pack gets the package's description."""
    try:
        text = run.report.read_text(encoding="utf-8", errors="replace").strip()
    except OSError:
        text = ""
    if text.startswith("imported "):
        if run.description:
            info = run.pack / "info.json"
            data = json.loads(info.read_text(encoding="utf-8"))
            data["description"] = run.description
            info.write_text(json.dumps(data, indent=2), encoding="utf-8")
        return True, text[len("imported "):]
    if text.startswith("failed: "):
        return False, text[len("failed: "):]
    return False, f"The game closed (code {exit_code}) without importing. Its log is gamedata\\last_run.log beside skate 3.exe."


def finish(run: CfssRun) -> None:
    shutil.rmtree(run.work, ignore_errors=True)
