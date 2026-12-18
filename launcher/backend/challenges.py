"""Challenge packs: `challenges` mods (docs/MODDING.md "Custom Challenges", research/modding/CUSTOM_CHALLENGES.md; user, 2026-12-09: "smokey
made a mod where custom session mods were a thing ... add them as a optional mod thats packed a sce file, build the logic for custom
challenges into the game").

A plain package (no encryption) with its challenges in mod/challenges.json (format 1: groups of challenges, each a type, a world, a turn
time, a start and a waiting spot; the Smokey's Challenges pack holds the comp menu's sessions as Session Spots). The game reads every pack in
`gamedata\\challenges\\<mod>` (tools/deck_viewer/challenge_packs.hpp; the game's playtest layout passes the folder as --challenges-dir)
and lists their games in Party Play while its Custom Challenges mod is on. At every launch the launcher makes the packs it manages
there equal to the active profile's enabled `challenges` mods, as it does for the Weather and Christmas packs (backend/cosmetics.py
sync_pack_folder): a folder there without the launcher's marker is the player's own (an in-game editor's, or one put there by hand) and
is left alone.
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

CHALLENGES_TYPE = "challenges"
CHALLENGES_FOLDER = "challenges"  # in gamedata\ (challenges_folder), beside skate 3.exe in an older folder
CHALLENGES_FILE = "mod/challenges.json"
MAX_FILE = 16 << 20  # the game's limit (challenge_packs.hpp read)
TYPES = {"1up", "one_up", "spot_battle", "own_the_spot", "session_spot", "manual_spot", "skate", "hall_of_meat"}  # challenge_packs.hpp type_of
ID = re.compile(r"[a-z0-9_-]{1,64}")


@dataclass(frozen=True)
class ChallengesCheck:
    challenges: int             # the challenges the game will list
    groups: int
    worlds: tuple[str, ...]     # the worlds they are in (sorted)
    warnings: tuple[str, ...] = ()


def _inside(name: str) -> bool:
    return ".." not in PurePosixPath(name).parts


def _spot(value: Any) -> bool:
    position = value.get("position") if isinstance(value, dict) else None
    return isinstance(position, list) and len(position) == 3 and all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in position)


def count_challenges(doc: Any) -> ChallengesCheck:
    """What the game reads of a challenges.json (as challenge_packs.hpp parse does): entries it would leave out are warnings."""
    if not isinstance(doc, dict) or doc.get("format") != 1:
        raise ValidationError(f"{CHALLENGES_FILE}: not format 1 (this launcher knows format 1)")
    groups = doc.get("groups")
    if not isinstance(groups, list):
        raise ValidationError(f"{CHALLENGES_FILE}: no groups")
    count, worlds, warnings, ids = 0, set(), [], set()
    for group in groups:
        for entry in (group.get("challenges") if isinstance(group, dict) else None) or []:
            if not isinstance(entry, dict):
                continue
            name = entry.get("title") or entry.get("id") or "?"
            why = None
            if not isinstance(entry.get("id"), str) or not ID.fullmatch(entry["id"]):
                why = "its id must be lower-case letters, digits, '_' or '-' (at most 64)"
            elif entry["id"] in ids:
                why = "its id is used twice"
            elif entry.get("type", "1up") not in TYPES:
                why = f"type {entry.get('type')} is not a Party Play game"
            elif not entry.get("world"):
                why = "no world"
            elif not _spot(entry.get("start")):
                why = "no start position"
            if why:
                warnings.append(f"{name}: {why} (the game leaves it out)")
                continue
            ids.add(entry["id"])
            worlds.add(str(entry["world"]))
            count += 1
    if not count:
        warnings.append(f"{CHALLENGES_FILE} has no challenge the game can play.")
    return ChallengesCheck(count, len(groups), tuple(sorted(worlds)), tuple(warnings))


def check_challenges(raw: dict[str, Any], names: Iterable[str], read: Callable[[str], bytes]) -> ChallengesCheck:
    """A `challenges` package: mod/challenges.json, JSON of format 1. Without it (or with a file that is not JSON) the game lists nothing,
    so such a pack is refused; entries the game cannot play are warnings."""
    del raw  # (nothing in info.json is specific to the type)
    files = {n.casefold(): n for n in names if _inside(n)}
    name = files.get(CHALLENGES_FILE)
    if name is None:
        raise ValidationError(f"A challenges pack needs {CHALLENGES_FILE}.")
    data = read(name)
    if len(data) > MAX_FILE:
        raise ValidationError(f"{name}: over {MAX_FILE >> 20} MiB")
    try:
        doc = json.loads(data.decode("utf-8-sig"))
    except (UnicodeDecodeError, ValueError) as error:
        raise ValidationError(f"{name}: not JSON the game reads ({error})") from None
    return count_challenges(doc)


def challenges_folder(game_dir: Path) -> Path:
    """The folder the game reads challenge packs from: gamedata\\challenges in a Community Edition game folder, else `challenges` beside
    skate 3.exe (the game's own default)."""
    data = gamedata_of(game_dir)
    return (data if data is not None else game_dir) / CHALLENGES_FOLDER


def sync_challenges(game_dir: Path, mods_root: Path, enabled: Iterable[tuple[str, str]]) -> CosmeticsSync:
    """Makes the game's challenges folder hold exactly the launcher's enabled `challenges` mods (as sync_christmas does)."""
    return sync_pack_folder(challenges_folder(game_dir), mods_root, enabled)
