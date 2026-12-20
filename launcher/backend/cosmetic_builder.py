"""Cosmetic Builder (the launcher's developer mode): a cosmetics_texture pack made from your images and a form instead of an
info.json written by hand, checked as the launcher checks any pack, exported as an .sce or installed straight into the launcher,
and previewed by the Community Edition game itself (skate 3.exe --cosmetic-preview: Edit Skater's set, the item on a new skater
of its gender, turned in steps, each step a PNG). Pack format: docs/MODDING.md "Custom cosmetics".
"""
from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import tempfile
import uuid
import zipfile
from dataclasses import asdict, dataclass, field
from pathlib import Path, PurePosixPath
from typing import Any, Iterable

from .cosmetics import COSMETICS_TYPE, IMAGE_SUFFIXES, MAP_FIELDS, MODEL_ALIASES, CosmeticsCheck, check_cosmetics
from .errors import ValidationError
from .mod_validator import ID_RE, validate_metadata

MAP_KINDS = tuple(MAP_FIELDS)                     # normal, roughness, metallic, ao, emissive
IMAGE_KINDS = ("image", *MAP_KINDS, "thumbnail")   # an item's picture slots, in the form's order
IMAGE_LABELS = {"image": "Base colour", "normal": "Normal", "roughness": "Roughness", "metallic": "Metallic", "ao": "Ambient occlusion",
                "emissive": "Emissive", "thumbnail": "Edit Skater picture"}
PROJECT_SUFFIX = ".cosmetic.json"
PREVIEW_ANGLES = 8

# The alias's kind of item for cosmetic_category (custom_cosmetic_category_slots accepts these).
ALIAS_CATEGORY = {"skateboard": "skateboard", "deck": "skateboard", "wheels": "wheels", "trucks": "trucks", "shoes": "shoes", "hightops": "shoes"}
for _alias in MODEL_ALIASES:
    for _prefix, _category in (("socks", "socks"), ("knee_socks", "socks"), ("cap", "hat"), ("snapback", "hat"), ("trucker_hat", "hat"),
                               ("beanie", "hat"), ("bucket_hat", "hat"), ("helmet", "hat"), ("jeans", "pants"), ("skinny_jeans", "pants"),
                               ("baggy_jeans", "pants"), ("cargo_pants", "pants"), ("sweatpants", "pants"), ("shorts", "shorts"),
                               ("cargo_shorts", "shorts"), ("hoodie", "hoodie"), ("zip_hoodie", "hoodie"), ("sweater", "sweater"),
                               ("jacket", "jacket"), ("windbreaker", "jacket"), ("shortsleeve", "shirt"), ("longsleeve", "shirt"),
                               ("tanktop", "shirt"), ("polo", "shirt"), ("buttonshirt", "buttonshirt"), ("longsleeve_buttonshirt", "buttonshirt")):
        if _alias.startswith(_prefix + "_") and _alias[len(_prefix) + 1:] in ("male", "female"):
            ALIAS_CATEGORY[_alias] = _category


@dataclass
class BuilderItem:
    name: str = ""
    model: str = "shortsleeve_male"
    category: str = ""
    key: str = ""             # info.json "id": keeps the item the same when its files are renamed
    material: str = ""        # 0x variant id (optional)
    shading: str = "game"     # "" (PBR when it has a map), "pbr" or "game" (the default for a new item: user 2026-12-20)
    normal_format: str = "directx"
    images: dict[str, str] = field(default_factory=dict)  # kind (IMAGE_KINDS) -> the source file

    def stem(self, index: int) -> str:  # the item's file names in the pack (its id is `key`, so renaming files never changes it)
        return slug(self.name) or slug(self.key) or f"item{index + 1}"


@dataclass
class BuilderPack:
    id: str = ""
    name: str = ""
    version: str = "1.0.0"
    author: str = ""
    description: str = ""
    tags: list[str] = field(default_factory=lambda: ["Cosmetics"])
    thumb: str = ""           # the pack's thumb.png source: the launcher's picture (and a one-item pack's in Edit Skater)
    items: list[BuilderItem] = field(default_factory=list)

    @property
    def pack_id(self) -> str:
        return self.id.strip() or slug(self.name).replace("_", "-") or "my-cosmetics"


def slug(text: str) -> str:
    return re.sub(r"_+", "_", re.sub(r"[^a-z0-9]+", "_", text.casefold())).strip("_")[:48]


def category_for(model: str) -> str:
    return ALIAS_CATEGORY.get(model.strip().casefold(), "")


def _suffix(path: str) -> str:
    suffix = Path(path).suffix.casefold()
    return ".jpg" if suffix == ".jpeg" else suffix


def info_json(pack: BuilderPack) -> dict[str, Any]:
    """The pack's info.json, naming the files as stage() writes them."""
    items = []
    for index, item in enumerate(pack.items):
        stem, entry = item.stem(index), {}
        image = item.images.get("image", "")
        entry["image_file"] = f"{stem}{_suffix(image) or '.png'}"
        entry["model"] = item.model.strip().casefold()
        entry["name"] = item.name.strip() or stem
        if category := (item.category.strip().casefold() or category_for(item.model)):
            entry["cosmetic_category"] = category
        if item.key.strip():
            entry["id"] = item.key.strip()
        if item.material.strip():
            entry["material"] = item.material.strip()
        for kind, key_name in MAP_FIELDS.items():
            if source := item.images.get(kind):
                entry[key_name] = f"{stem}_{kind}{_suffix(source)}"
        if item.images.get("normal") and item.normal_format == "opengl":
            entry["normal_format"] = "opengl"
        if item.shading:
            entry["shading"] = item.shading
        if source := item.images.get("thumbnail"):
            entry["thumbnail"] = f"{stem}_thumb{_suffix(source)}"
        items.append(entry)
    return {"id": pack.pack_id, "name": pack.name.strip() or pack.pack_id, "version": pack.version.strip() or "1.0.0",
            "author": pack.author.strip(), "description": pack.description.strip(), "type": COSMETICS_TYPE, "dependencies": [],
            "conflicts": [], "min_launcher_version": "1.0.0", "tags": [t for t in pack.tags if t.strip()], "cosmetic_data": items}


def _copy_image(source: str, destination: Path, what: str) -> None:
    path = Path(source)
    if not path.is_file():
        raise ValidationError(f"{what}: {source} is not there.")
    if path.suffix.casefold() not in IMAGE_SUFFIXES:
        raise ValidationError(f"{what}: {path.name} is not a .png or .jpg image.")
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(path, destination)


def stage(pack: BuilderPack, folder: Path) -> Path:
    """Writes the pack as the launcher installs it: folder/info.json, thumb.png and mod/ (folder is emptied first)."""
    if not pack.items:
        raise ValidationError("Add an item first.")
    if not ID_RE.fullmatch(pack.pack_id):
        raise ValidationError(f"Pack id {pack.pack_id!r}: lower-case letters, digits, '.', '_' or '-' (2 to 64), starting with a letter or digit.")
    stems = [item.stem(i) for i, item in enumerate(pack.items)]
    if len(set(stems)) != len(stems):
        raise ValidationError("Two items have the same name: give one another name or an id.")
    if folder.exists():
        shutil.rmtree(folder)
    (folder / "mod").mkdir(parents=True)
    info = info_json(pack)
    for index, (item, entry) in enumerate(zip(pack.items, info["cosmetic_data"])):
        where = f"Item {index + 1} ({entry['name']})"
        if not item.images.get("image"):
            raise ValidationError(f"{where}: add its base colour image.")
        _copy_image(item.images["image"], folder / "mod" / entry["image_file"], where)
        for kind, key_name in MAP_FIELDS.items():
            if key_name in entry:
                _copy_image(item.images[kind], folder / "mod" / entry[key_name], f"{where} {IMAGE_LABELS[kind]}")
        if "thumbnail" in entry:
            _copy_image(item.images["thumbnail"], folder / "mod" / entry["thumbnail"], f"{where} picture")
    if pack.thumb:
        if Path(pack.thumb).suffix.casefold() != ".png":
            raise ValidationError("The pack picture (thumb.png) must be a .png.")
        _copy_image(pack.thumb, folder / "thumb.png", "Pack picture")
    (folder / "info.json").write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
    return folder


def check(pack: BuilderPack) -> tuple[CosmeticsCheck, list[str]]:
    """The launcher's own package checks on the staged pack: (items, warnings) or ValidationError. The page runs it after every
    change (each pick in the Model box copies the pack's images here once more): a scratch file another program still holds (an
    antivirus scanning the fresh copy) is left behind rather than failing the check (ignore_cleanup_errors)."""
    with tempfile.TemporaryDirectory(prefix="sce-cosmetic-", ignore_cleanup_errors=True) as temp:
        folder = stage(pack, Path(temp) / pack.pack_id)
        info = json.loads((folder / "info.json").read_text(encoding="utf-8"))
        validate_metadata(info)
        names = [p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file()]
        result = check_cosmetics(info, names, lambda n: (folder / n).read_bytes())
        notes = list(result.warnings)
        if not (folder / "thumb.png").is_file():
            notes.append("No pack picture: the launcher shows a blank tile (add a thumb.png).")
        return result, notes


def export_sce(pack: BuilderPack, output: Path) -> Path:
    """The pack as an .sce (a zip of info.json, thumb.png and mod/), the file the launcher's Import SCE takes."""
    check(pack)
    with tempfile.TemporaryDirectory(prefix="sce-cosmetic-", ignore_cleanup_errors=True) as temp:
        folder = stage(pack, Path(temp) / pack.pack_id)
        output.parent.mkdir(parents=True, exist_ok=True)
        partial = output.with_name(f".{output.name}.{uuid.uuid4().hex}.tmp")
        try:
            with zipfile.ZipFile(partial, "w", zipfile.ZIP_DEFLATED) as archive:
                for path in sorted(p for p in folder.rglob("*") if p.is_file()):
                    archive.write(path, path.relative_to(folder).as_posix())
            os.replace(partial, output)
        finally:
            partial.unlink(missing_ok=True)
    return output


# ------------------------------------------------------------------ projects (the form, with the images where they are on disk)
def save_project(pack: BuilderPack, path: Path) -> None:
    path.write_text(json.dumps({"schema_version": 1, "pack": asdict(pack)}, indent=2) + "\n", encoding="utf-8")


def load_project(path: Path) -> BuilderPack:
    raw = json.loads(path.read_text(encoding="utf-8"))
    data = raw.get("pack", {}) if isinstance(raw, dict) else {}
    items = [BuilderItem(**{k: v for k, v in item.items() if k in BuilderItem.__dataclass_fields__}) for item in data.get("items", [])]
    fields = {k: v for k, v in data.items() if k in BuilderPack.__dataclass_fields__ and k != "items"}
    return BuilderPack(**fields, items=items)


def open_pack(source: Path, work: Path) -> BuilderPack:
    """An existing pack (folder, .sce or .zip) as a builder project; an archive is unpacked into `work` so its images have paths."""
    if source.is_file():
        folder = work / f"{source.stem}-{uuid.uuid4().hex[:8]}"
        with zipfile.ZipFile(source) as archive:
            for info in archive.infolist():
                name = PurePosixPath(info.filename)
                if info.is_dir() or name.is_absolute() or ".." in name.parts:
                    continue
                target = folder.joinpath(*name.parts)
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(archive.read(info))
        source = folder
    info_path = source / "info.json"
    if not info_path.is_file():
        raise ValidationError(f"{source} has no info.json.")
    info = json.loads(info_path.read_text(encoding="utf-8-sig"))
    if str(info.get("type", "")).casefold() != COSMETICS_TYPE:
        raise ValidationError(f"{source.name} is not a cosmetics pack (type {info.get('type')!r}).")

    def find(name: str) -> str:
        for base in (source / "mod", source):
            if name and (base / name).is_file():
                return str(base / name)
        return ""

    items = []
    for entry in info.get("cosmetic_data", []) or []:
        if not isinstance(entry, dict):
            continue
        images = {"image": find(str(entry.get("image_file", "")))}
        for kind, key_name in MAP_FIELDS.items():
            images[kind] = find(str(entry.get(key_name, "")))
        if not any(images[k] for k in MAP_KINDS) and images["image"]:  # maps found beside the image by name, as the game finds them
            from .cosmetics import find_maps
            mod = source / "mod" if (source / "mod").is_dir() else source
            names = [p.relative_to(mod).as_posix() for p in mod.rglob("*") if p.is_file()]
            for kind, name in find_maps(Path(images["image"]).relative_to(mod).as_posix(), names).items():
                images[kind] = str(mod / name)
        images["thumbnail"] = find(str(entry.get("thumbnail", "")))
        # its id as the game makes it (custom_cosmetics.cpp: "id", else the image_file in lower case): the builder names files its
        # own way, so the id is written out and a skater saved wearing the item still finds it after a re-export
        key = str(entry.get("id") or "").strip() or str(entry.get("image_file", "")).casefold()
        items.append(BuilderItem(name=str(entry.get("name", "")), model=str(entry.get("model", "")), key=key,
                                 category=str(entry.get("cosmetic_category") or entry.get("comsetic_category") or ""),
                                 material=str(entry.get("material", "")), shading=str(entry.get("shading", "")),
                                 normal_format="opengl" if str(entry.get("normal_format", "")).casefold() in ("opengl", "gl") else "directx",
                                 images={k: v for k, v in images.items() if v}))
    tags = info.get("tags") if isinstance(info.get("tags"), list) else []
    return BuilderPack(id=str(info.get("id", "")), name=str(info.get("name", "")), version=str(info.get("version", "1.0.0")),
                       author=str(info.get("author", "")), description=str(info.get("description", "")), tags=[str(t) for t in tags],
                       thumb=str(source / "thumb.png") if (source / "thumb.png").is_file() else "", items=items)


# ------------------------------------------------------------------ previews by the game
@dataclass(frozen=True)
class PreviewRun:
    command: list[str]
    cwd: Path
    out: Path            # the PNGs: item<i>_<angle>.png
    work: Path           # the run's scratch folder (the staged pack, a copy of the profile): remove when done


def _game_run(pack: BuilderPack, executable: Path, item: int, work_root: Path, size: tuple[int, int], mode: list[str]) -> PreviewRun:
    """`item` of `pack` alone staged as a pack in a scratch cosmetics folder, an empty scratch profile (a new skater; the player's
    own save is never opened), and the hidden game command with `mode` (its flag taking the out folder last)."""
    if not executable.is_file():
        raise ValidationError("Set the game (skate 3.exe) on the Settings page first.")
    if not 0 <= item < len(pack.items):
        raise ValidationError("Pick an item first.")
    single = BuilderPack(id=pack.id, name=pack.name, version=pack.version, author=pack.author, thumb=pack.thumb, items=[pack.items[item]])
    check(single)
    work = work_root / f"preview-{uuid.uuid4().hex[:10]}"
    cosmetics = work / "cosmetics"
    stage(single, cosmetics / single.pack_id)
    profile = work / "profile"
    profile.mkdir(parents=True)
    out = work / "out"
    out.mkdir()
    command = [str(executable), "--hidden", "--mute-audio", "--no-controller", "--window-size", f"{size[0]},{size[1]}",
               "--cosmetics-dir", str(cosmetics), "--profile-dir", str(profile), *mode, str(out)]
    return PreviewRun(command, executable.parent, out, work)


def preview_run(pack: BuilderPack, executable: Path, item: int, work_root: Path, angles: int = PREVIEW_ANGLES,
                size: tuple[int, int] = (1280, 720)) -> PreviewRun:
    """The game renders `item` on a new skater in Edit Skater's set, turned in `angles` steps: out/item0_<k>.png, out/preview.log."""
    return _game_run(pack, executable, item, work_root, size, ["--cosmetic-preview-angles", str(angles), "--cosmetic-preview"])


def thumbnail_run(pack: BuilderPack, executable: Path, item: int, work_root: Path, size: tuple[int, int] = (1920, 1080)) -> PreviewRun:
    """The game makes `item`'s Edit Skater picture as the retail ones are made (the item worn, cut out on a transparent background,
    close on the item; a deck turned diagonal): out/item0_thumb.png, 256 x 256 RGBA."""
    return _game_run(pack, executable, item, work_root, size, ["--cosmetic-thumbnail"])


def thumbnail_image(run: PreviewRun) -> Path | None:
    path = run.out / "item0_thumb.png"
    return path if path.is_file() else None


def preview_images(run: PreviewRun) -> list[Path]:
    return sorted(run.out.glob("item0_*.png"), key=lambda p: int(p.stem.rsplit("_", 1)[1]))


def start_preview(run: PreviewRun) -> subprocess.Popen[bytes]:
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    return subprocess.Popen(run.command, cwd=run.cwd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=flags)


def model_choices() -> Iterable[tuple[str, str]]:
    return MODEL_ALIASES.items()


ITEM_CODE_RE = re.compile(r"^\s*(0x[0-9a-fA-F]{1,16})\s*:\s*(0x[0-9a-fA-F]{1,16})\s*$")


def split_item_code(text: str) -> tuple[str, str] | None:
    """An item code copied in Edit Skater (developer mode, Ctrl+C on the highlighted item): "0x<model>:0x<variant>" -> (model,
    variant), lower case; None for anything else (an alias, a model name, a bare id)."""
    match = ITEM_CODE_RE.match(text or "")
    return (match.group(1).lower(), match.group(2).lower()) if match else None
