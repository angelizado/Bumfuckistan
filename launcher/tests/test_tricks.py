"""Trick packs (`tricks` mods, backend/tricks.py; docs/MODDING.md "Trick packs"): a package with its mod/tricks.json and the bank it
names installs, tricks the game cannot add are warnings, one without the file, the bank or a pad-button modifier is refused, and a
launch puts the enabled pack in the game's tricks folder (and takes it out again when it is disabled), as the challenge packs are."""
from __future__ import annotations

import json
import struct
import zipfile
from pathlib import Path

import pytest

from backend.cosmetics import MANAGED_MARKER
from backend.errors import ValidationError
from backend.mod_validator import inspect_package
from backend.services import Services
from backend.tricks import TRICKS_TYPE, check_tricks, read_tricks, sync_tricks, tricks_folder

from conftest import PNG

CIRCLE = [[0.0, 0.75], [0.822724, 0.475], [0.822724, -0.475], [0.0, -0.95], [-0.822724, -0.475]]
GOOD = {"format": 1, "bank": "Impossibles.abin", "modifier": ["LB"], "tricks": [
    {"tag": "IMPO", "name": "Impossible", "word": "Impossible", "flick": "Kickflip", "route": "Kickflip", "pattern": CIRCLE},
    {"tag": "IMPN", "name": "Nollie Impossible", "word": "Impossible", "flick": "N_Kickflip", "route": "N_Kickflip",
     "pattern": [[x, -y] for x, y in CIRCLE]}]}
BANK = struct.pack(">II", 48, 1) + bytes(40)  # an empty type-1 bank


def make_tricks_sce(path: Path, doc: object | None = GOOD, raw: bytes | None = None, bank: bytes | None = BANK) -> Path:
    info = {"id": "impossibles", "name": "Impossibles", "version": "1.0.0", "type": TRICKS_TYPE, "author": "test", "description": "tricks"}
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("info.json", json.dumps(info))
        archive.writestr("thumb.png", PNG)
        if raw is not None:
            archive.writestr("mod/tricks.json", raw)
        elif doc is not None:
            archive.writestr("mod/tricks.json", json.dumps(doc))
        if bank is not None:
            archive.writestr("mod/Impossibles.abin", bank)
    return path


def test_a_tricks_package_installs(services: Services, tmp_path: Path) -> None:
    package = make_tricks_sce(tmp_path / "Impossibles.sce")
    inspection = inspect_package(package)
    assert inspection.metadata.type == TRICKS_TYPE and inspection.warnings == []
    metadata = services.mods.install(package)
    assert metadata.id == "impossibles" and metadata.type == TRICKS_TYPE
    assert (services.paths.mods / "impossibles" / "mod" / "Impossibles.abin").read_bytes() == BANK


def test_tricks_the_game_cannot_add_are_warnings() -> None:
    doc = dict(GOOD, tricks=GOOD["tricks"] + [
        {"tag": "IMPO", "flick": "Heelflip", "route": "Kickflip", "pattern": CIRCLE},
        {"tag": "IMPF", "flick": "Heelflip", "route": "Kickflip", "pattern": [[0, 1]]},
        {"tag": "IMPB", "route": "N_Kickflip", "pattern": CIRCLE}])
    names, bank, modifier, warnings = read_tricks(doc)
    assert names == ["Impossible", "Nollie Impossible"] and bank == "Impossibles.abin" and modifier == ("LB",)
    assert len(warnings) == 3 and all("leaves it out" in w for w in warnings)
    assert any("no trick" in w for w in read_tricks(dict(GOOD, tricks=[]))[3])


@pytest.mark.parametrize("doc, raw, bank, message", [
    (None, None, BANK, "needs mod/tricks.json"),
    (None, b"this is not json", BANK, "not JSON"),
    (dict(GOOD, format=2), None, BANK, "not format 1"),
    (dict(GOOD, bank="../x.abin"), None, BANK, "file name ending .abin"),
    (dict(GOOD, modifier=[]), None, BANK, "modifier"),
    (dict(GOOD, modifier=["Z"]), None, BANK, "modifier"),
    (GOOD, None, None, "needs its bank"),
    (GOOD, None, b"not a bank", "not an animation bank"),
])
def test_a_package_the_game_cannot_read_is_refused(tmp_path: Path, doc, raw, bank, message: str) -> None:
    with pytest.raises(ValidationError, match=message):
        inspect_package(make_tricks_sce(tmp_path / "bad.sce", doc=doc, raw=raw, bank=bank))


def test_check_tricks_reads_the_files() -> None:
    files = {"mod/tricks.json": json.dumps(GOOD).encode(), "mod/Impossibles.abin": BANK}
    check = check_tricks({}, list(files), files.__getitem__)
    assert check.tricks == ("Impossible", "Nollie Impossible") and check.bank == "mod/Impossibles.abin"


def test_a_launch_puts_the_enabled_pack_in_the_games_tricks_folder(tmp_path: Path) -> None:
    game = tmp_path / "game"
    (game / "gamedata").mkdir(parents=True)
    (game / "skate 3.exe").write_bytes(b"MZ")
    mods = tmp_path / "mods"
    (mods / "impossibles" / "mod").mkdir(parents=True)
    (mods / "impossibles" / "info.json").write_text(json.dumps({"id": "impossibles", "type": TRICKS_TYPE, "version": "1.0.0"}), encoding="utf-8")
    (mods / "impossibles" / "mod" / "tricks.json").write_text(json.dumps(GOOD), encoding="utf-8")
    (mods / "impossibles" / "mod" / "Impossibles.abin").write_bytes(BANK)
    folder = tricks_folder(game)
    assert folder == game / "gamedata" / "tricks"
    (folder / "my-tricks").mkdir(parents=True)  # the player's own pack there is never touched
    (folder / "my-tricks" / "info.json").write_text("{}", encoding="utf-8")
    synced = sync_tricks(game, mods, [("impossibles", "1.0.0")])
    assert list(synced.staged) == ["impossibles"]
    assert (folder / "impossibles" / "mod" / "Impossibles.abin").read_bytes() == BANK
    assert (folder / "impossibles" / MANAGED_MARKER).is_file()
    sync_tricks(game, mods, [])  # disabled: the game's own flicks again
    assert not (folder / "impossibles").exists()
    assert (folder / "my-tricks" / "info.json").is_file()
