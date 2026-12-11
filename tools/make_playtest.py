#!/usr/bin/env python3
"""==== iso playtest ==== Make the playtest folder: skate 3.exe and gamedata (research/ISO_PLAYTEST.md).

User, 2026-11-17: "the playtest should literally be just the iso file and pack all the dlls and shi into the exe have the
root folder just have skate 3.exe", "have a gamedata folder ... with the iso in and then in that folder also have a /DLC folder".
User, 2026-11-26 (Community Edition): "build/playtest should have a launcher.exe and skate 3.exe all other shi is stored in the
exe par gamedata, that should be a folder alongside the exe": the folder's root is the two exes (launcher.exe:
tools/make_test_folder.py), everything else is in gamedata\\.

    OUT\\skate 3.exe                the playtest build (cmake --preset playtest), with the files of tools/playtest_files.txt and
                                   the controller settings window packed onto its end (tools/deck_viewer/playtest_layout.hpp)
    OUT\\gamedata\\config.ini       the game's default settings (kept when OUT already has one; an older OUT\\config.ini is moved here)
    OUT\\gamedata\\<iso>             your Skate 3 ISO (hard link when it is on the same drive, else a copy; --no-game-files: left out)
    OUT\\gamedata\\<TU3>             ==== xex reader ==== your Title Update 3 package (or its bare default.xexp): the game maps the
                                   ISO's default.xex + TU3 itself (research/XEX_READER.md)
    OUT\\gamedata\\DLC\\<pkg>         your DLC packages, as they came off the console
    OUT\\gamedata\\maps, demos, videos, cosmetics   custom maps, recorded demos, rendered videos, the launcher's cosmetics
                                   (the game makes them; an older folder's copies beside the exe are moved here)
The zip for testers: `python tools/make_playtest.py OUT --zip-only` (the old pak.bat); the controller settings: the launcher's
Controllers page, or `skate 3.exe -controller` (the old controller config.bat). Neither .bat is written any more.

Usage:
    python tools/make_playtest.py OUT [--exe PATH] [--build-id N] [--iso PATH] [--title-update PATH] [--dlc DIR]
                                      [--no-game-files] [--copy] [--zip] [--source-root CHECKOUT]
    python tools/make_playtest.py OUT --zip-only

Defaults: the exe from build/playtest, the ISO, title update and DLC from "skate 3 files" (SKATE3_FILES or the checkout's), a random 6-digit
build id. --zip also writes OUT-<build id>.zip next to OUT: the folder as it is with the default config.ini, minus this PC's saves,
controller settings, log, caches, demos, videos, cosmetics and the launcher's own state. --zip-only makes that zip of an existing OUT without touching it. Nothing is
converted: the game reads the ISO, the title update and the DLC packages in place.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]


EXTRA_ROOTS: list[Path] = []  # --source-root, else local_remote_roots()


def local_remote_roots() -> list[Path]:
    """Checkouts on this PC this one is a clone of (a git remote that is a local folder with a private/ folder): a clean clone
    (the Community Edition one) reads the converted files (research/DEV_SETUP.md Tier 3) from the checkout that has them."""
    roots: list[Path] = []
    try:
        remotes = subprocess.run(["git", "-C", str(REPO), "remote", "-v"], capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return roots
    for line in remotes.splitlines():
        name, _, rest = line.partition("\t")
        if not rest.endswith("(fetch)"):
            continue
        url = rest[: -len("(fetch)")].strip()
        if "://" in url or url.startswith("git@"):
            continue
        p = Path(url)
        if p.is_dir() and (p / "private").is_dir() and p.resolve() != REPO and p.resolve() not in roots:
            roots.append(p.resolve())
    return roots


def source_roots() -> list[Path]:
    """Where playtest_files.txt paths are looked up, in order: this checkout, the main checkout when this is a git worktree
    (its private/ and work/ are the real ones), the extra roots (--source-root, else a local checkout this one was cloned
    from: local_remote_roots), then the old playtest folder (build-dist/Skate3Native-playtest/_internal) of each, which
    still holds the default skater's profile (private/cas/profile.before-cas.txt)."""
    roots = [REPO]
    try:
        common = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--git-common-dir"], capture_output=True, text=True,
                                check=True).stdout.strip()
        main = (REPO / common).resolve().parent
        if main != REPO and main.is_dir():
            roots.append(main)
    except (OSError, subprocess.CalledProcessError):
        pass
    roots += [r for r in EXTRA_ROOTS if r not in roots]
    for root in list(roots):
        old = root / "build-dist" / "Skate3Native-playtest" / "_internal"
        if old.is_dir():
            roots.append(old)
    return roots
TRAILER_MAGIC = b"S3PLYPK1"


def say(text: str) -> None:
    print(text, flush=True)


def skate3_files() -> Path:
    env = os.environ.get("SKATE3_FILES")
    return Path(env) if env else REPO / "skate 3 files"


def list_entries(list_file: Path) -> list[tuple[str, Path]]:
    """(path in the pack, source file) for every line of playtest_files.txt."""
    roots = source_roots()
    out: list[tuple[str, Path]] = []
    missing: list[str] = []

    def find(rel: str) -> Path | None:
        for root in roots:
            p = root / rel
            if p.is_file():
                return p
        return None

    for raw in list_file.read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        if "<-" in line:
            dest, source = (s.strip() for s in line.split("<-", 1))
            p = find(source)
            if p is None:
                missing.append(source)
            else:
                out.append((dest, p))
        elif line.endswith("/**"):
            folder = line[:-3]
            for root in roots:
                d = root / folder
                if d.is_dir():
                    for p in sorted(d.rglob("*")):
                        if p.is_file():
                            out.append((f"{folder}/{p.relative_to(d).as_posix()}", p))
                    break
            else:
                missing.append(line)
        else:
            p = find(line)
            if p is None:
                missing.append(line)
            else:
                out.append((line, p))
    if missing:
        raise SystemExit("playtest_files.txt names files this checkout does not have:\n  " + "\n  ".join(missing))
    seen: dict[str, Path] = {}
    for dest, p in out:
        seen[dest] = p  # a later line wins
    return sorted(seen.items(), key=lambda e: e[0].lower())


def content_hash(path: Path) -> str:
    h = hashlib.blake2b(digest_size=8)
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(8 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def deflate_file(src: Path) -> tuple[bytes, int, str]:
    """==== smaller exe ==== (stored bytes, file size, BLAKE2b-64 of the file): a zlib stream when it is strictly smaller."""
    data = src.read_bytes()
    packed = zlib.compress(data, 9)
    return (packed if len(packed) < len(data) else data), len(data), hashlib.blake2b(data, digest_size=8).hexdigest()


def write_exe(exe: Path, files: list[tuple[str, Path]], build_id: str, out: Path) -> tuple[int, int]:
    """exe + packed files + index + trailer -> out (via a .partial file). Returns (files, bytes stored).
    ==== smaller exe ==== (user, 2026-11-19: "look into why my exe is so large"): S3PACK 2, each file deflated (zlib, level 9)
    unless that is not smaller; playtest_layout.hpp inflates them on every core at the first start of a new build."""
    partial = out.with_name(out.name + ".partial")
    total = raw = 0
    with partial.open("wb") as o:
        with exe.open("rb") as i:
            shutil.copyfileobj(i, o, 8 << 20)
        index_lines = []
        with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:  # zlib releases the GIL
            for n, ((dest, _), (stored, size, digest)) in enumerate(zip(files, pool.map(deflate_file, [src for _, src in files])), 1):
                offset = o.tell()
                o.write(stored)
                total += len(stored)
                raw += size
                index_lines.append(f"{offset} {len(stored)} {size} {digest} {dest}")
                if n % 200 == 0:
                    say(f"  packed {n} / {len(files)} files, {raw / 1e6:.0f} MB -> {total / 1e6:.0f} MB")
        pack_id = hashlib.blake2b(("\n".join(index_lines) + build_id).encode("utf-8"), digest_size=8).hexdigest()
        index = (f"S3PACK 2 {build_id} {pack_id}\n" + "\n".join(index_lines) + "\n").encode("utf-8")
        index_offset = o.tell()
        o.write(index)
        o.write(TRAILER_MAGIC + struct.pack("<QQQ", index_offset, len(index), 0))
    os.replace(partial, out)
    return len(files), total


def default_config() -> bytes:
    """tools/deck_viewer/playtest_config.hpp's default_text, as the game writes it when config.ini is missing (CRLF)."""
    source = (REPO / "tools/deck_viewer/playtest_config.hpp").read_text(encoding="utf-8")
    # The string literals up to the statement's own ';' (a ';' inside the text, as in the debug camera's comment, cut it short
    # before 2026-11-18: the config.ini written here lost debug_camera, the speed wobble keys and input_delay_ms).
    block = re.search(r'inline const char\* default_text =((?:\s*"(?:[^"\\]|\\.)*")+)\s*;', source, re.S)
    if not block:
        raise SystemExit("default_text not found in tools/deck_viewer/playtest_config.hpp")
    escapes = {"n": "\n", "t": "\t", "\\": "\\", '"': '"'}
    text = "".join(re.sub(r"\\(.)", lambda m: escapes[m.group(1)], s) for s in re.findall(r'"((?:[^"\\]|\\.)*)"', block.group(1)))
    if "living_world" not in text or "[dev]" not in text or not text.endswith("\n"):
        raise SystemExit("default_text in playtest_config.hpp did not parse")
    return text.replace("\n", "\r\n").encode("utf-8")


def add_missing_keys(config: Path, section: str, keys: list[str]) -> list[str]:
    """Give an existing config newly introduced settings without replacing its choices."""
    raw = config.read_bytes()
    bom = b"\xef\xbb\xbf" if raw.startswith(b"\xef\xbb\xbf") else b""
    text = raw[len(bom):].decode("utf-8", errors="surrogateescape")
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.splitlines()
    present = {m.group(1).lower() for line in lines if (m := re.match(r"\s*([A-Za-z_][A-Za-z0-9_]*)\s*=", line))}
    default_lines = default_config().decode("utf-8").splitlines()
    blocks, comment, in_section = {}, [], False
    heading = f"[{section}]"
    for line in default_lines:
        stripped = line.strip()
        if stripped.startswith("["):
            in_section, comment = stripped.lower() == heading, []
        elif stripped.startswith("#"):
            comment.append(line)
        elif (m := re.match(r"\s*([A-Za-z_][A-Za-z0-9_]*)\s*=", line)) and in_section:
            blocks[m.group(1).lower()] = comment + [line]
            comment = []
        else:
            comment = []
    missing = [k for k in keys if k.lower() not in present and k.lower() in blocks]
    if not missing:
        return []
    add = [l for k in missing for l in blocks[k.lower()]]
    start = next((i for i, l in enumerate(lines) if l.strip().lower() == heading), None)
    if start is None:
        lines += [heading] + add
    else:
        end = next((i for i in range(start + 1, len(lines)) if lines[i].strip().startswith("[")), len(lines))
        if end < len(lines):
            while end > start + 1 and lines[end - 1].lstrip().startswith(("#", ";")):
                end -= 1  # keep the next heading's description attached to it
        while end > start + 1 and not lines[end - 1].strip():
            end -= 1
        lines[end:end] = add
    config.write_bytes(bom + (newline.join(lines) + newline).encode("utf-8", errors="surrogateescape"))
    return missing


def link_or_copy(src: Path, dest: Path, copy: bool) -> str:
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists():
        if os.path.samefile(src, dest):
            return "kept"
        dest.unlink()
    if not copy:
        try:
            os.link(src, dest)
            return "linked"
        except OSError:
            pass
    shutil.copy2(src, dest)
    return "copied"


def looks_like_package(p: Path) -> bool:
    try:
        with p.open("rb") as f:
            head = f.read(0x380)
    except OSError:
        return False
    return len(head) >= 0x380 and head[:4] in (b"LIVE", b"PIRS", b"CON ") and head[0x379] == 0x24


# ==== two-exe folder ==== (user, 2026-11-26: "build/playtest should have a launcher.exe and skate 3.exe all other shi is stored
# in the exe par gamedata"). What an older folder kept beside the exe moves into gamedata\ (merged: nothing there is replaced):
MOVED_INTO_GAMEDATA = ("config.ini", "sce-build.json", "maps", "demos", "videos", "cosmetics")
OLD_ROOT_FILES = ("pak.bat", "controller config.bat")  # this script wrote them; the zip command and the launcher replace them
# Caches a run made beside the exe when its working directory was not gamedata\cache\files (they are made again there):
ROOT_CACHES = (("local", "cache"), ("private", "cas", "marquee"))


def merge_move(source: Path, target: Path) -> None:
    """`source` into `target`: moved whole when `target` is not there, else its entries one by one (an entry already in
    `target` is kept and the source's copy stays where it is)."""
    if not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        os.replace(source, target)
        return
    if source.is_dir() and target.is_dir():
        for child in sorted(source.iterdir()):
            merge_move(child, target / child.name)
        try:
            source.rmdir()
        except OSError:
            pass  # something in it was already in the target: left beside the exe for the player to look at


def migrate_layout(out: Path) -> list[str]:
    """An older folder (config.ini, maps, demos ... beside skate 3.exe) into the two-exe layout. Returns what it did."""
    done = []
    gamedata = out / "gamedata"
    gamedata.mkdir(parents=True, exist_ok=True)
    for name in MOVED_INTO_GAMEDATA:
        if (out / name).exists():
            merge_move(out / name, gamedata / name)
            done.append(f"{name} -> gamedata\\{name}")
    for name in OLD_ROOT_FILES:
        if (out / name).is_file():
            (out / name).unlink()
            done.append(f"{name} removed")
    for parts in ROOT_CACHES:
        cache = out.joinpath(*parts)
        if cache.is_dir():
            shutil.rmtree(cache, ignore_errors=True)
            done.append("\\".join(parts) + " (a run's cache beside the exe) removed")
    for name in ("local", "private"):  # what is left of those two: next to the game's own copies in its working directory
        if (out / name).is_dir():
            merge_move(out / name, gamedata / "cache" / "files" / name)
            if not (out / name).exists():
                done.append(f"{name} -> gamedata\\cache\\files\\{name}")
    return done


def read_build_id(exe: Path) -> str | None:
    """The build id in the pack index on the end of skate 3.exe (write_exe's trailer), or None."""
    try:
        with exe.open("rb") as f:
            f.seek(-32, os.SEEK_END)
            trailer = f.read(32)
            if trailer[:8] != TRAILER_MAGIC:
                return None
            index_offset, index_size, _ = struct.unpack("<QQQ", trailer[8:])
            f.seek(index_offset)
            head = f.read(min(index_size, 256)).split(b"\n", 1)[0].decode("utf-8", "replace").split()
    except OSError:
        return None
    return head[2] if len(head) >= 3 and head[0] == "S3PACK" else None


# Graphics Overhaul's shipped Glow Painter paint (Drifty 3dfb9fc8) is packed into skate 3.exe (tools/playtest_files.txt
# modding/data/glow-paint/**), so the two exes alone carry it. Build 279052 had it as loose files in gamedata\mods\...; a refresh
# removes that copy (only the .s3glow files this tool put there, then the folders if empty).
OLD_GLOW_PAINT = Path("mods") / "graphics-overhaul" / "glow-paint"


def remove_old_glow_paint(gamedata: Path) -> int:
    folder = gamedata / OLD_GLOW_PAINT
    removed = 0
    for old in folder.glob("*.s3glow"):
        old.unlink()
        removed += 1
    for empty in (folder, folder.parent, folder.parent.parent):
        if empty.is_dir() and not any(empty.iterdir()):
            empty.rmdir()
    return removed


def make_zip(folder: Path) -> Path:
    build_id = read_build_id(folder / "skate 3.exe")
    zip_path = folder.parent / (folder.name + (f"-{build_id}" if build_id else "") + ".zip")
    partial = zip_path.with_name(zip_path.name + ".partial")
    top = Path(folder.name)
    skip_dirs = {("gamedata", "profile"), ("gamedata", "cache"), ("gamedata", "input_configs"),
                 ("gamedata", "launcher"),  # the launcher's own state on this PC (settings, profiles, logs, installed mods)
                 ("gamedata", "demos"), ("gamedata", "videos"),  # this PC's own recordings and renders (docs/DEMOS.md)
                 ("gamedata", "cosmetics"),  # the launcher's copies of this PC's enabled cosmetics mods
                 ("launcher", "data"), ("launcher", "mods")}  # (an older folder's launcher\)
    count = 0
    with zipfile.ZipFile(partial, "w", zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=True) as z:
        z.writestr(str(top / "gamedata" / "config.ini"), default_config())  # the testers get the defaults, not this PC's settings
        count += 1
        for p in sorted(folder.rglob("*")):
            rel = p.relative_to(folder)
            if not p.is_file() or rel.parts[:2] in skip_dirs or rel.name in ("last_run.log",) or rel.suffix in (".partial", ".zip") \
                    or rel.parts[:1] in (("demos",), ("videos",)) \
                    or rel.as_posix().lower() in ("config.ini", "gamedata/config.ini", "pak.bat"):
                continue
            z.write(p, top / rel)
            count += 1
    os.replace(partial, zip_path)
    say(f"{zip_path}: {count} files, {zip_path.stat().st_size / 1e9:.2f} GB")
    return zip_path


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", type=Path)
    ap.add_argument("--exe", type=Path, default=REPO / "build/playtest/tools/deck_viewer/Release/skate 3.exe")
    ap.add_argument("--controller-config", type=Path, default=REPO / "build/playtest/Release/skate3_controller_config.exe")
    ap.add_argument("--list", type=Path, default=REPO / "tools/playtest_files.txt")
    ap.add_argument("--build-id", default=None)
    ap.add_argument("--iso", type=Path, default=None)
    ap.add_argument("--title-update", type=Path, default=None, help="the TU3 package or default.xexp (default: skate 3 files/Title Update)")
    ap.add_argument("--dlc", type=Path, default=None)
    ap.add_argument("--no-game-files", action="store_true", help="leave the ISO, title update and DLC out (the tester adds their own)")
    ap.add_argument("--copy", action="store_true", help="copy the ISO, title update and DLC instead of hard-linking them")
    ap.add_argument("--zip", action="store_true")
    ap.add_argument("--zip-only", action="store_true", help="only zip an existing OUT (what the old OUT\\pak.bat ran)")
    ap.add_argument("--source-root", type=Path, action="append", default=[],
                    help="another checkout to take the playtest's converted files (private/, work/) from when this one lacks "
                         "them (default: a local checkout this one is cloned from, found by its git remote)")
    a = ap.parse_args()
    EXTRA_ROOTS.extend(p.resolve() for p in a.source_root)
    if not EXTRA_ROOTS:
        EXTRA_ROOTS.extend(local_remote_roots())

    if a.zip_only:
        out = a.out.resolve()
        if not (out / "skate 3.exe").is_file():
            raise SystemExit(f"no playtest at {out} (no skate 3.exe)")
        say(f"zipping {out} (build {read_build_id(out / 'skate 3.exe') or 'unknown'}) ...")
        make_zip(out)
        return 0
    if not a.exe.is_file():
        raise SystemExit(f"no playtest exe at {a.exe}: build it first (cmake --preset playtest, then cmake --build --preset playtest)")
    build_id = a.build_id or str(random.randint(100000, 999999))
    out: Path = a.out.resolve()
    out.mkdir(parents=True, exist_ok=True)

    if EXTRA_ROOTS:
        say("converted files also read from: " + ", ".join(str(r) for r in EXTRA_ROOTS))
    files = list_entries(a.list)
    if a.controller_config.is_file():
        files.append(("skate3_controller_config.exe", a.controller_config))
    else:
        say(f"warning: no controller settings window at {a.controller_config} (F8 in the game will do nothing)")
    say(f"packing {len(files)} files into skate 3.exe (build {build_id}) ...")
    n, total = write_exe(a.exe, files, build_id, out / "skate 3.exe")
    say(f"  skate 3.exe: {a.exe.stat().st_size / 1e6:.1f} MB program + {total / 1e6:.0f} MB packed ({n} files)")

    for line in migrate_layout(out):
        say(f"  {line}")
    config = out / "gamedata" / "config.ini"
    if not config.exists():
        config.write_bytes(default_config())
        say("  gamedata\\config.ini: the defaults")
    else:
        added = add_missing_keys(config, "dev", ["startup_sequence"])
        added += add_missing_keys(config, "mods", ["clean_replays", "media_controls", "weather", "christmas", "movable_hud", "custom_font", "hud_style", "custom_challenges", "pb_leaderboard"])
        added += add_missing_keys(config, "maps", ["skaterxl_maps"])
        say("  config.ini: kept" + (f", added {', '.join(added)}" if added else ""))

    gamedata = out / "gamedata"
    (gamedata / "DLC").mkdir(parents=True, exist_ok=True)
    if not a.no_game_files:
        files_root = skate3_files()
        iso = a.iso
        if iso is None:
            isos = sorted((files_root / "ISO").glob("*.iso"))
            if len(isos) != 1:
                raise SystemExit(f"want exactly one .iso in {files_root / 'ISO'} (or --iso PATH / --no-game-files), found {len(isos)}")
            iso = isos[0]
        say(f"  gamedata\\{iso.name}: {link_or_copy(iso, gamedata / iso.name, a.copy)}")
        # ==== xex reader ==== the title update next to the ISO (playtest_layout.hpp finds a TU package or default.xexp there)
        tu = a.title_update
        if tu is None:
            folder = files_root / "Title Update"
            found = [p for p in sorted(folder.iterdir()) if p.is_file() and (p.name.lower() == "default.xexp" or looks_like_package(p))] \
                if folder.is_dir() else []
            if len(found) != 1:
                raise SystemExit(f"want exactly one title update package or default.xexp in {folder} (or --title-update PATH), found {len(found)}")
            tu = found[0]
        for old in gamedata.iterdir():  # a title update from an earlier run under another name
            if old.is_file() and old.name != tu.name and (old.name.lower() == "default.xexp" or old.name.upper().startswith("TU_")):
                old.unlink()
        say(f"  gamedata\\{tu.name}: {link_or_copy(tu, gamedata / tu.name, a.copy)}")
        dlc = a.dlc or files_root / "DLC"
        packs = [p for p in sorted(dlc.iterdir()) if p.is_file() and looks_like_package(p)] if dlc.is_dir() else []
        for p in packs:
            link_or_copy(p, gamedata / "DLC" / p.name, a.copy)
        say(f"  gamedata\\DLC: {len(packs)} package(s) from {dlc}")

    if removed := remove_old_glow_paint(gamedata):
        say(f"  gamedata\\{OLD_GLOW_PAINT}: {removed} loose paint file(s) removed (now packed in skate 3.exe)")
    if a.zip:
        make_zip(out)
    say(f"done: {out} (build {build_id})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
