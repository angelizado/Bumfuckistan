"""Saved Skaters: the game's setup files are listed with their card photos, an export carries the setup and the cosmetics packs the game
names (as .sce), and an import installs and enables those packs and adds the setup as the next setup_NNN."""
from __future__ import annotations

import json
import zipfile
from pathlib import Path

import pytest

from backend import saved_skaters
from backend.errors import ValidationError
from backend.services import Services
from conftest import PNG


def setup_bytes(name: str, photo: bool = True) -> bytes:
    """A setup file as the game writes it (assets/skater_setups.cpp): little-endian u32s, a 2 x 1 ARGB card photo."""
    u32 = lambda v: v.to_bytes(4, "little")  # noqa: E731
    blob = lambda b: u32(len(b)) + b  # noqa: E731
    out = saved_skaters.MAGIC + u32(1) + blob(name.encode()) + blob(b"record")
    if photo:
        pixels = bytes([0xFF, 0x10, 0x20, 0x30, 0x80, 0x40, 0x50, 0x60])  # A R G B, A R G B
        out += u32(1) + u32(2) + u32(1) + u32(saved_skaters.ARGB8) + u32(1) + blob(pixels)
    else:
        out += u32(0)
    return out + blob(b"part\t13\t0xce5c000000000001\n")


def game(tmp_path: Path) -> Path:
    exe = tmp_path / "game" / "skate 3.exe"
    (exe.parent / "gamedata" / "profile").mkdir(parents=True)
    exe.write_bytes(b"MZ")
    return exe


def cosmetics_pack(mods: Path, mod_id: str) -> Path:
    folder = mods / mod_id
    (folder / "mod").mkdir(parents=True)
    (folder / "info.json").write_text(json.dumps({"id": mod_id, "name": mod_id.title(), "version": "1.0.0", "type": "cosmetics_texture",
                                                  "dependencies": [], "conflicts": [],
                                                  "cosmetic_data": [{"id": "deck", "name": "Deck", "image_file": "deck.png",
                                                                     "model": "0xa841a65d5c4dd593"}]}), encoding="utf-8")
    (folder / "mod" / "deck.png").write_bytes(PNG)
    (folder / "thumb.png").write_bytes(PNG)
    return folder


def test_setups_are_listed_in_order_with_their_photos(tmp_path: Path) -> None:
    folder = saved_skaters.setups_folder(game(tmp_path))
    assert folder == tmp_path / "game" / "gamedata" / "profile" / "Skater Setups"
    folder.mkdir()
    (folder / "setup_010.s3setup").write_bytes(setup_bytes("Ten", photo=False))
    (folder / "setup_002.s3setup").write_bytes(setup_bytes("Two"))
    (folder / "setup_003.s3setup").write_bytes(b"not a setup")
    (folder / "notes.s3setup").write_bytes(setup_bytes("Not numbered"))
    skaters = saved_skaters.list_setups(folder)
    assert [(s.id, s.name) for s in skaters] == [("setup_002", "Two"), ("setup_010", "Ten")]
    assert skaters[0].photo == (2, 1, bytes([0x10, 0x20, 0x30, 0xFF, 0x40, 0x50, 0x60, 0x80]))  # ARGB -> RGBA
    assert skaters[1].photo is None
    assert saved_skaters.next_setup_path(folder).name == "setup_011.s3setup"
    with pytest.raises(ValidationError, match="cut short"):
        saved_skaters.read_setup(setup_bytes("Short")[:20])


def test_an_export_carries_the_packs_the_game_names(tmp_path: Path) -> None:
    exe, mods = game(tmp_path), tmp_path / "mods"
    cosmetics_pack(mods, "deck_pack")
    folder = saved_skaters.setups_folder(exe); folder.mkdir()
    (folder / "setup_001.s3setup").write_bytes(setup_bytes("SKATE"))
    skater = saved_skaters.list_setups(folder)[0]
    run = saved_skaters.packs_run(exe, skater.path, mods, tmp_path / "work")
    at = run.command.index("--setup-packs")
    assert run.command[at + 1] == str(skater.path) and run.command[run.command.index("--cosmetics-dir") + 1] == str(mods)
    assert run.command[run.command.index("--export-report") + 1] == str(run.report) and run.cwd == exe.parent
    run.report.write_text("unknown ce5c0000000000ff\npack deck_pack\npack gone_pack\nok\n", encoding="utf-8")
    packs, unknown = saved_skaters.read_packs_report(run, 0)
    assert packs == ["deck_pack", "gone_pack"] and unknown == 1
    out = tmp_path / "SKATE.sceskater"
    assert saved_skaters.export(skater, packs, mods, out) == ["deck_pack"]  # gone_pack: not installed, left out
    with zipfile.ZipFile(out) as z:
        assert z.read("skater.s3setup") == setup_bytes("SKATE")
        assert json.loads(z.read("skater.json")) == {"schema_version": 1, "name": "SKATE", "packs": ["deck_pack"]}
        with zipfile.ZipFile(z.open("packs/deck_pack.sce")) as pack:
            assert sorted(pack.namelist()) == ["info.json", "mod/deck.png", "thumb.png"]
    run.report.write_text("failed: skater setup: cut short\n", encoding="utf-8")
    with pytest.raises(ValidationError, match="cut short"):
        saved_skaters.read_packs_report(run, 1)
    run.report.unlink()
    with pytest.raises(ValidationError, match="code 3"):
        saved_skaters.read_packs_report(run, 3)
    with pytest.raises(ValidationError, match="Settings"):
        saved_skaters.packs_run(tmp_path / "missing.exe", skater.path, mods, tmp_path / "work")


def test_an_import_installs_its_packs_and_adds_the_setup(tmp_path: Path, services: Services) -> None:
    mods = tmp_path / "elsewhere"
    cosmetics_pack(mods, "deck_pack")
    source = tmp_path / "setup_001.s3setup"; source.write_bytes(setup_bytes("SKATE"))
    out = tmp_path / "SKATE.sceskater"
    saved_skaters.export(saved_skaters.read_setup(source.read_bytes(), source), ["deck_pack"], mods, out)
    profile = services.settings.get("active_profile")
    install = lambda sce: services.mods.install(sce).id  # noqa: E731
    enable = lambda mod_id: services.mods.set_enabled(mod_id, profile, True, confirmed=True)  # noqa: E731
    folder = tmp_path / "Skater Setups"
    first = saved_skaters.import_skater(out, folder, install, enable)
    assert first.setup == folder / "setup_001.s3setup" and first.name == "SKATE" and first.installed == ["deck_pack"] and not first.kept
    assert first.setup.read_bytes() == setup_bytes("SKATE")
    assert "deck_pack" in services.mods.list() and "deck_pack" in services.profiles.get(profile).enabled_mods
    second = saved_skaters.import_skater(out, folder, install, enable)  # the pack is installed already: kept
    assert second.setup.name == "setup_002.s3setup" and second.kept == ["deck_pack"] and not second.installed
    (tmp_path / "bad.sceskater").write_bytes(b"not a zip")
    with pytest.raises(ValidationError, match="not an exported skater"):
        saved_skaters.import_skater(tmp_path / "bad.sceskater", folder, install, enable)
    with zipfile.ZipFile(tmp_path / "empty.sceskater", "w") as z:
        z.writestr("skater.json", "{}")
    with pytest.raises(ValidationError, match="no saved skater"):
        saved_skaters.import_skater(tmp_path / "empty.sceskater", folder, install, enable)


def test_the_page_lists_the_setups(qtbot, services: Services, tmp_path: Path) -> None:
    from gui.main_window import MainWindow
    exe = game(tmp_path)
    folder = saved_skaters.setups_folder(exe); folder.mkdir()
    (folder / "setup_001.s3setup").write_bytes(setup_bytes("SKATE"))
    services.settings.set("game.executable", str(exe))
    window = MainWindow(services)
    qtbot.addWidget(window)
    assert window.saved_skaters_button.isVisibleTo(window)
    window.saved_skaters_button.click()
    assert window.ui.pages.currentIndex() == window.SAVED_SKATERS_PAGE
    window.saved_skaters.refresh()
    assert window.saved_skaters.list.count() == 1 and window.saved_skaters.list.item(0).text() == "SKATE"
    assert not window.saved_skaters.list.item(0).icon().isNull()


def test_the_page_removes_a_setup_after_asking(qtbot, tmp_path: Path, monkeypatch) -> None:
    from PyQt5.QtWidgets import QMessageBox
    from gui.saved_skaters_page import SavedSkatersPage
    exe = game(tmp_path)
    folder = saved_skaters.setups_folder(exe); folder.mkdir()
    for n, name in ((1, "One"), (2, "Two"), (3, "Three")):
        (folder / f"setup_{n:03d}.s3setup").write_bytes(setup_bytes(name))
    page = SavedSkatersPage(lambda: str(exe), tmp_path / "mods", lambda sce: "", lambda mod_id: None, tmp_path / "work")
    qtbot.addWidget(page)
    page.refresh()
    binned: list[str] = []
    page.trash = lambda path: binned.append(Path(path).name) or Path(path).unlink() is None  # (never the real Recycle Bin)
    answers = iter([QMessageBox.No])
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: next(answers))

    def remove_first(*replies) -> None:
        nonlocal answers
        answers = iter(replies)
        page.list.setCurrentRow(0)
        assert page.remove_button.isEnabled()
        page.choose_remove()

    remove_first(QMessageBox.No)  # asked, kept
    assert (folder / "setup_001.s3setup").exists() and page.list.count() == 3
    remove_first(QMessageBox.Yes)  # to the bin
    assert binned == ["setup_001.s3setup"] and page.list.count() == 2 and "Recycle Bin" in page.status.text()
    page.trash = lambda path: False  # no Recycle Bin there: a second yes deletes it for good
    remove_first(QMessageBox.Yes, QMessageBox.No)
    assert (folder / "setup_002.s3setup").exists() and "not removed" in page.status.text()
    remove_first(QMessageBox.Yes, QMessageBox.Yes)
    assert not (folder / "setup_002.s3setup").exists() and [page.list.item(i).text() for i in range(page.list.count())] == ["Three"]

