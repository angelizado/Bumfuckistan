"""Trick packs: `tricks` mods (docs/MODDING.md "Trick packs", research/TRICK_MOD.md; user, 2026-12-15: "all of the imposibles / i want it
to be a s3ce mod / sce").

A plain package (no encryption): mod/tricks.json (format 1: the bank, the modifier button and per trick its tag, the stock flick it is
selected as, the stock trick it rides, its HUD word and stick pattern) and the bank it names, mod/<bank>.abin (the twin clips,
tools/trick_mod/build_impossibles.py). The game reads every pack in `gamedata\\tricks\\<mod>` (tools/deck_viewer/trick_pack.hpp; the
game's playtest layout passes the folder as --tricks-dir) at launch while its Trick Packs mod is on. At every launch the launcher makes
the packs it manages there equal to the active profile's enabled `tricks` mods, as it does for the challenge packs (backend/cosmetics.py
sync_pack_folder): a folder there without the launcher's marker is the player's own and is left alone. Disabled: the pack is taken out
of the folder, and every flick is the game's own.
"""
from __future__ import annotations

import json
import re
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
from typing import Any, Callable, Iterable

from .cosmetics import CosmeticsSync, sync_pack_folder
from .errors import ValidationError
from .game_folder import gamedata_of

TRICKS_TYPE = "tricks"
TRICKS_FOLDER = "tricks"  # in gamedata\ (tricks_folder), beside skate 3.exe in an older folder
TRICKS_FILE = "mod/tricks.json"
MAX_FILE = 1 << 20      # the game's limit (trick_pack.hpp read)
MAX_BANK = 64 << 20
MODIFIERS = {"LB", "RB", "LS", "RS", "A", "B", "X", "Y", "BACK", "LT", "RT"}  # trick_pack.hpp modifier_word
BANK_NAME = re.compile(r"[A-Za-z0-9_.-]{1,64}\.abin")


@dataclass(frozen=True)
class TricksCheck:
    tricks: tuple[str, ...]   # the tricks' names the game will add
    bank: str                 # the bank's archive name
    modifier: tuple[str, ...]
    warnings: tuple[str, ...] = ()


def _inside(name: str) -> bool:
    return ".." not in PurePosixPath(name).parts


def _pattern(value: Any) -> bool:
    return (isinstance(value, list) and 2 <= len(value) <= 15 and
            all(isinstance(p, list) and len(p) == 2 and all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in p) for p in value))


def read_tricks(doc: Any) -> tuple[list[str], str, tuple[str, ...], list[str]]:
    """What the game reads of a tricks.json (as trick_pack.hpp read does): (trick names, bank, modifier, warnings for tricks left out)."""
    if not isinstance(doc, dict) or doc.get("format") != 1:
        raise ValidationError(f"{TRICKS_FILE}: not format 1 (this launcher knows format 1)")
    bank = doc.get("bank")
    if not isinstance(bank, str) or not BANK_NAME.fullmatch(bank):
        raise ValidationError(f"{TRICKS_FILE}: its bank must be a file name ending .abin")
    modifier = doc.get("modifier")
    if not isinstance(modifier, list) or not modifier or not all(isinstance(m, str) and m in MODIFIERS for m in modifier):
        raise ValidationError(f"{TRICKS_FILE}: its modifier must be pad buttons held together ({', '.join(sorted(MODIFIERS))})")
    tricks = doc.get("tricks")
    if not isinstance(tricks, list):
        raise ValidationError(f"{TRICKS_FILE}: no tricks")
    names, warnings, tags, flicks = [], [], set(), set()
    for entry in tricks:
        if not isinstance(entry, dict):
            continue
        name = entry.get("name") or entry.get("tag") or "?"
        if not all(isinstance(entry.get(k), str) and entry[k] for k in ("tag", "flick", "route")) or not _pattern(entry.get("pattern")):
            warnings.append(f"{name}: needs a tag, flick, route and a 2 to 15 point pattern (the game leaves it out)")
        elif entry["tag"] in tags or entry["flick"] in flicks:
            warnings.append(f"{name}: its tag or flick is used twice (the game leaves it out)")
        else:
            tags.add(entry["tag"])
            flicks.add(entry["flick"])
            names.append(str(name))
    if not names:
        warnings.append(f"{TRICKS_FILE} has no trick the game can add.")
    return names, bank, tuple(modifier), warnings


def check_tricks(raw: dict[str, Any], names: Iterable[str], read: Callable[[str], bytes]) -> TricksCheck:
    """A `tricks` package: mod/tricks.json (JSON, format 1) and the bank it names (an Andale bank). Without either the game adds
    nothing, so such a pack is refused; tricks the game cannot add are warnings."""
    del raw  # (nothing in info.json is specific to the type)
    files = {n.casefold(): n for n in names if _inside(n)}
    name = files.get(TRICKS_FILE)
    if name is None:
        raise ValidationError(f"A tricks pack needs {TRICKS_FILE}.")
    data = read(name)
    if len(data) > MAX_FILE:
        raise ValidationError(f"{name}: over {MAX_FILE >> 20} MiB")
    try:
        doc = json.loads(data.decode("utf-8-sig"))
    except (UnicodeDecodeError, ValueError) as error:
        raise ValidationError(f"{name}: not JSON the game reads ({error})") from None
    tricks, bank, modifier, warnings = read_tricks(doc)
    bank_name = files.get(f"mod/{bank}".casefold())
    if bank_name is None:
        raise ValidationError(f"A tricks pack needs its bank, mod/{bank}.")
    head = read(bank_name)
    if len(head) > MAX_BANK or len(head) < 48 or int.from_bytes(head[4:8], "big") != 1 or int.from_bytes(head[0:4], "big") > len(head):
        raise ValidationError(f"{bank_name}: not an animation bank the game reads")
    return TricksCheck(tuple(tricks), bank_name, modifier, tuple(warnings))


def tricks_folder(game_dir: Path) -> Path:
    """The folder the game reads trick packs from: gamedata\\tricks in a Community Edition game folder, else `tricks` beside skate 3.exe
    (the game's own default)."""
    data = gamedata_of(game_dir)
    return (data if data is not None else game_dir) / TRICKS_FOLDER


def sync_tricks(game_dir: Path, mods_root: Path, enabled: Iterable[tuple[str, str]]) -> CosmeticsSync:
    """Makes the game's tricks folder hold exactly the launcher's enabled `tricks` mods (as sync_challenges does)."""
    return sync_pack_folder(tricks_folder(game_dir), mods_root, enabled)
