"""Export Assets (developer mode): the item is taken as an alias or Edit Skater's item code, the game is asked with --export-asset,
its report is read back, and the page shows only in developer mode."""
from __future__ import annotations

from pathlib import Path

import pytest

from backend import asset_export as ae
from backend.errors import ValidationError
from backend.services import Services


def game(tmp_path: Path) -> Path:
    exe = tmp_path / "game" / "skate 3.exe"
    exe.parent.mkdir(parents=True)
    exe.write_bytes(b"MZ")
    return exe


def test_items_are_aliases_or_codes() -> None:
    assert ae.normalise_item("  Cigarette ") == "cigarette"
    assert ae.normalise_item("0x534DB85E61AD51B2 : 0x000023F003E38817") == "0x534db85e61ad51b2:0x000023f003e38817"
    assert ae.normalise_item("0x534db85e61ad51b2") == "0x534db85e61ad51b2"
    assert "backpack" in ae.aliases() and "skateboard" in ae.aliases()
    for bad in ("", "   ", "0x12zz", "0x1:0x", "0x11111111111111111"):
        with pytest.raises(ValidationError):
            ae.normalise_item(bad)
    assert ae.file_name("0x534db85e61ad51b2:0x000023f003e38817", "glb") == "0x534db85e61ad51b2.glb"
    assert ae.file_name("cigarette", "obj") == "cigarette.obj"


def test_the_game_is_asked_and_its_report_read(tmp_path: Path) -> None:
    exe = game(tmp_path)
    run = ae.export_run(exe, "0x534db85e61ad51b2:0x000023f003e38817", "obj", tmp_path / "out" / "bag.glb", tmp_path / "work")
    assert run.out == tmp_path / "out" / "bag.obj" and run.cwd == exe.parent
    at = run.command.index("--export-asset")
    assert run.command[at + 1:at + 4] == ["0x534db85e61ad51b2:0x000023f003e38817", "obj", str(run.out)]
    assert "--hidden" in run.command and run.command[run.command.index("--export-report") + 1] == str(run.report)
    run.report.write_text("exported mike_prop__bag_mike (Equipment, ...): 900 vertices\n", encoding="utf-8")
    assert ae.read_report(run, 0) == (True, "mike_prop__bag_mike (Equipment, ...): 900 vertices")
    assert not run.report.exists()
    run.report.write_text("failed: the game data has no model 0x1\n", encoding="utf-8")
    assert ae.read_report(run, 1) == (False, "the game data has no model 0x1")
    ok, text = ae.read_report(run, 3)
    assert not ok and "code 3" in text
    with pytest.raises(ValidationError):
        ae.export_run(tmp_path / "missing.exe", "deck", "glb", tmp_path / "x.glb", tmp_path / "work")
    with pytest.raises(ValidationError):
        ae.export_run(exe, "deck", "fbx", tmp_path / "x.fbx", tmp_path / "work")


def test_the_export_page_is_always_there(qtbot, services: Services) -> None:
    """User, 2026-12-20: no developer mode toggle; the tools are always in the sidebar."""
    from gui.main_window import MainWindow
    window = MainWindow(services)
    qtbot.addWidget(window)
    assert window.export_assets_button.isVisibleTo(window)
    window.export_assets_button.click()
    assert window.ui.pages.currentIndex() == window.EXPORT_ASSETS_PAGE
