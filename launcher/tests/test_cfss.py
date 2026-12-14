"""CFSS Importer: a .cfss is unpacked (safely), the game is asked with --import-cfss under the file's name, its report is read back and
the pack gets the package's description; the page is in the sidebar for every player."""
from __future__ import annotations

import json
import zipfile
from pathlib import Path

import pytest

from backend import cfss
from backend.errors import ValidationError
from backend.services import Services


def game(tmp_path: Path) -> Path:
    exe = tmp_path / "game" / "skate 3.exe"
    exe.parent.mkdir(parents=True)
    exe.write_bytes(b"MZ")
    return exe


def package(path: Path, save: bool = True) -> Path:
    with zipfile.ZipFile(path, "w") as z:
        z.writestr("config.json", json.dumps({"title": "SKATE.", "date": 1680740461, "desc": "a clear griptape"}))
        if save: z.writestr("ALIAS_SKATER/SKATER.P", b"save")
        z.writestr("CHARACTER_TEXTURES/0x2c7f38180017189e.psg", b"\x89RW4ps3\x00")
        z.writestr("../outside.txt", b"no")
    return path


def test_the_package_is_unpacked_and_the_game_asked(tmp_path: Path) -> None:
    exe = game(tmp_path)
    run = cfss.import_run(exe, package(tmp_path / "SKATE.cfss"), tmp_path / "work")
    at = run.command.index("--import-cfss")
    assert run.command[at + 1:at + 4] == [str(run.work / "package"), "SKATE", str(run.pack)]
    assert "--hidden" in run.command and run.command[run.command.index("--export-report") + 1] == str(run.report)
    assert run.cwd == exe.parent and run.name == "SKATE" and run.description == "a clear griptape"
    assert (run.work / "package" / "ALIAS_SKATER" / "SKATER.P").read_bytes() == b"save"
    assert not (tmp_path / "work" / "outside.txt").exists() and not (run.work / "outside.txt").exists()
    # the game's report: the pack (written by the game) gets the description
    run.pack.mkdir()
    (run.pack / "info.json").write_text(json.dumps({"id": "cfss_skate", "name": "SKATE"}), encoding="utf-8")
    run.report.write_text("imported 2 item(s) from 2 texture(s) in pack cfss_skate; Swap Skater 'SKATE' (setup_001)\n", encoding="utf-8")
    assert cfss.read_report(run, 0) == (True, "2 item(s) from 2 texture(s) in pack cfss_skate; Swap Skater 'SKATE' (setup_001)")
    assert json.loads((run.pack / "info.json").read_text(encoding="utf-8"))["description"] == "a clear griptape"
    run.report.write_text("failed: its save holds no player 1 skater\n", encoding="utf-8")
    assert cfss.read_report(run, 1) == (False, "its save holds no player 1 skater")
    run.report.unlink()
    ok, text = cfss.read_report(run, 3)
    assert not ok and "code 3" in text
    cfss.finish(run)
    assert not run.work.exists()


def test_what_is_not_a_cfss_is_refused(tmp_path: Path) -> None:
    exe = game(tmp_path)
    with pytest.raises(ValidationError):
        cfss.import_run(tmp_path / "missing.exe", package(tmp_path / "a.cfss"), tmp_path / "work")
    with pytest.raises(ValidationError, match="no save"):
        cfss.import_run(exe, package(tmp_path / "b.cfss", save=False), tmp_path / "work")
    (tmp_path / "c.cfss").write_bytes(b"not a zip")
    with pytest.raises(ValidationError, match="not a .cfss"):
        cfss.import_run(exe, tmp_path / "c.cfss", tmp_path / "work")


def test_the_importer_page_is_in_the_sidebar(qtbot, services: Services) -> None:
    from gui.main_window import MainWindow
    window = MainWindow(services)
    qtbot.addWidget(window)
    assert window.cfss_importer_button.isVisibleTo(window)
    window.cfss_importer_button.click()
    assert window.ui.pages.currentIndex() == window.CFSS_IMPORTER_PAGE
