"""The Reel page: the game's demos (subfolders too) and saved replays are listed newest first with their map and length, a demo (or a saved
replay's ride) is exported as a .s3demo, a name is checked by the game's Rename Demo rule, and Render builds the game's hidden render
command (a saved replay's ride unpacked, with its take's or edit's trim)."""
from __future__ import annotations

import json
import os
import struct
import time
from pathlib import Path

import pytest

from backend import reel
from backend.errors import ValidationError


def game(tmp_path: Path) -> Path:
    exe = tmp_path / "game" / "skate 3.exe"
    (exe.parent / "gamedata").mkdir(parents=True)
    exe.write_bytes(b"MZ")
    return exe


def demo_text(map_name: str = "University.skate", clip: str | None = "600 3300", thumb: bytes = b"") -> bytes:
    lines = ["S3DEMO 2", "build dev", f"map {map_name}", "set record 1", "profile 2", "| select\tArm\t1\t2", "| map nope"]
    if clip: lines.append(f"clip {clip}")
    if thumb: lines.append(f"thumb {thumb.hex()}")
    return ("\n".join(lines) + "\ndata lzms 4 4\n").encode() + b"\x00\x01\x02\x03\nend 10\n"


def bundle(manifest: dict, files: dict[str, bytes]) -> bytes:
    """A saved replay as replay/studio bundle.cpp writes it."""
    body = json.dumps(manifest).encode()
    out = b"S3REPLAY 1\n" + b"manifest %d\n" % len(body) + body + b"\n"
    for name, data in files.items():
        out += f"file {name} {len(data)}\n".encode() + data + b"\n"
    return out + b"end\n"


def jpeg() -> bytes:
    """A 32 x 18 green JPEG (the game's 320 x 180 picture, smaller)."""
    from PyQt5.QtCore import QBuffer, QByteArray, QIODevice
    from PyQt5.QtGui import QColor, QImage
    image = QImage(32, 18, QImage.Format_RGB32); image.fill(QColor(0, 200, 0))
    data = QByteArray(); buffer = QBuffer(data); buffer.open(QIODevice.WriteOnly); image.save(buffer, "JPG")
    return bytes(data)


def hex_double(v: float) -> str:
    return int.from_bytes(struct.pack("<d", v), "little").to_bytes(8, "big").hex()


def write(path: Path, data: bytes, minutes_ago: int) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    stamp = time.time() - minutes_ago * 60
    os.utime(path, (stamp, stamp))
    return path


@pytest.fixture
def folder(tmp_path: Path) -> tuple[Path, Path, Path]:
    exe = game(tmp_path)
    demos, replays, _ = reel.folders(exe)
    assert demos == exe.parent / "gamedata" / "demos" and replays == exe.parent / "gamedata" / "replay-edits"
    write(demos / "University-20261219-101500.s3demo", demo_text(), 30)
    write(demos / "PBs" / "pb-run.s3demo", demo_text("DownTown.skate", "0 5400", jpeg()), 10)
    write(demos / "whole-run.s3demo", demo_text(clip=None), 50)
    write(demos / "broken.s3demo", b"not a demo\n", 5)
    (demos / "folder.s3demo").mkdir()
    take = f"take {hex_double(45.0)} {hex_double(0.0)} {hex_double(0.25)} {hex_double(0.75)}\ncamera 0\n".encode()
    write(replays / "my line.s3replay", bundle({"format": "skate3-replay-project", "name": "replay-x", "map": "Industrial.skate", "seconds": 12.5,
                                                "edit": {"format": "skate3-replay-edit", "length": 45.0, "in": 0, "out": 0, "camera": []}},
                                               {"clip.s3demo": demo_text("Industrial.skate"), "take.txt": take}), 20)
    write(replays / "junk.s3replay", b"S3REPLAY 1\nmanifest 99\n{", 1)
    return exe, demos, replays


def test_items_are_listed_newest_first_with_map_and_length(folder) -> None:
    exe, demos, replays = folder
    items = reel.list_items(demos, replays)
    assert [(i.name, i.demo, i.map, i.seconds, i.folder) for i in items] == [
        ("pb-run", True, "DownTown", 90.0, "PBs"), ("my line", False, "Industrial", 12.5, ""),
        ("University-20261219-101500", True, "University", 45.0, ""), ("whole-run", True, "University", None, "")]
    assert [reel.length_text(i.seconds) for i in items] == ["1 min 30 s", "12 s", "45 s", ""]
    assert items[0].thumb == jpeg() and items[0].thumb[:2] == b"\xff\xd8" and items[1].thumb == b"" and reel.thumb_of("zz") == b""
    assert reel.list_items(exe.parent / "none", exe.parent / "none") == []


def test_export_writes_the_demo_or_the_replays_ride(folder, tmp_path: Path) -> None:
    _, demos, replays = folder
    items = {i.name: i for i in reel.list_items(demos, replays)}
    (tmp_path / "out").mkdir()  # (the save dialog gives a folder that is there)
    out = reel.export_demo(items["pb-run"], tmp_path / "out" / "copy")
    assert out.name == "copy.s3demo" and out.read_bytes() == (demos / "PBs" / "pb-run.s3demo").read_bytes()
    ride = reel.export_demo(items["my line"], tmp_path / "out" / "ride.s3demo")
    assert ride.read_bytes() == demo_text("Industrial.skate") and reel.demo_header(ride)["map"] == "Industrial.skate"
    assert not list((tmp_path / "out").glob(".*.tmp"))


def test_rename_follows_the_games_rule(folder) -> None:
    _, demos, replays = folder
    items = {i.name: i for i in reel.list_items(demos, replays)}
    for bad in ("", "  ..", "a/b", "what?", "CON", "com1.txt"):
        with pytest.raises(ValidationError):
            reel.rename(items["whole-run"], bad)
    with pytest.raises(ValidationError, match="already called"):
        reel.rename(items["whole-run"], "University-20261219-101500")
    target = reel.rename(items["whole-run"], "  my best line. ")
    assert target == demos / "my best line.s3demo" and target.exists() and not (demos / "whole-run.s3demo").exists()
    assert reel.rename(items["my line"], "kept").suffix == ".s3replay"


def test_render_runs_the_game_hidden_into_the_videos_folder(folder, tmp_path: Path) -> None:
    exe, demos, replays = folder
    items = {i.name: i for i in reel.list_items(demos, replays)}
    (exe.parent / "gamedata" / "videos").mkdir()
    (exe.parent / "gamedata" / "videos" / "pb-run.mp4").write_bytes(b"taken")
    run = reel.render_run(exe, items["pb-run"], tmp_path / "work")
    assert run.video == exe.parent / "gamedata" / "videos" / "pb-run (2).mp4" and run.work is None and run.cwd == exe.parent
    assert run.command == [str(exe), "--hidden", "--audio-out", "null", "--demo-child", "--demo-play", str(demos / "PBs" / "pb-run.s3demo"),
                           "--render", "1920x1080", "--fps", "60", "--output", str(run.video)]
    # a saved replay: its ride unpacked, its take with the take's trim (a quarter to three quarters of the clip's ticks 600..3300)
    run = reel.render_run(exe, items["my line"], tmp_path / "work")
    assert run.work is not None and (run.work / "clip.s3demo").read_bytes() == demo_text("Industrial.skate")
    assert run.command[6] == str(run.work / "clip.s3demo")
    assert run.command[-4:] == ["--render-trim", "1275,2625", "--render-take", str(run.work / "take.txt")]
    reel.finish(run)
    assert not run.work.exists()
    with pytest.raises(ValidationError):
        reel.render_run(exe.parent / "missing.exe", items["pb-run"], tmp_path / "work")


def test_render_uses_an_advanced_edit_with_its_trim_and_packs(folder, tmp_path: Path) -> None:
    exe, _, replays = folder
    edit = {"format": "skate3-replay-edit", "length": 45.0, "in": 5.0, "out": 20.0, "camera": [{"t": 1.0}], "fx": []}
    path = write(replays / "edited.s3replay", bundle({"format": "skate3-replay-project", "map": "University.skate", "seconds": 45.0, "edit": edit},
                                                     {"clip.s3demo": demo_text(), "fx/pack/info.json": b"{}"}), 0)
    item = next(i for i in reel.list_items(*reel.folders(exe)[:2]) if i.path == path)
    run = reel.render_run(exe, item, tmp_path / "work")
    assert "--render-edit" in run.command and json.loads((run.work / "edit.json").read_text())["in"] == 5.0
    assert run.command[run.command.index("--render-fx-dir") + 1] == str(run.work / "fx") and (run.work / "fx" / "pack" / "info.json").exists()
    assert run.command[run.command.index("--render-trim") + 1] == "900,1800"  # 600 + 5 s, 600 + 20 s
    reel.finish(run)


def test_progress_lines() -> None:
    assert reel.progress("DEMO rendering 42 % (frame 10 of 24, 3 a second)") == 42
    assert reel.progress("DEMO render done: x.mp4") is None


def test_the_page_lists_marks_demos_and_deletes_after_asking(qtbot, folder, tmp_path: Path, monkeypatch) -> None:
    from PyQt5.QtWidgets import QMessageBox
    from gui.reel_page import ReelPage
    exe, demos, _ = folder
    page = ReelPage(lambda: str(exe), tmp_path / "work"); qtbot.addWidget(page)
    page.refresh()
    rows = [page.list.topLevelItem(i) for i in range(page.list.topLevelItemCount())]
    assert [r.text(0) for r in rows] == ["pb-run", "my line", "University-20261219-101500", "whole-run"]
    assert [r.text(1) for r in rows][:2] == ["DownTown", "Industrial"] and rows[0].text(2) == "1 min 30 s" and rows[3].text(2) == "-"
    # each row's picture (a dark tile without one) with the red dot in its corner for a demo; a saved replay has no dot
    first = rows[0].icon(0).pixmap(96, 54).toImage()
    dot, picture = first.pixelColor(11, 11), first.pixelColor(60, 30)
    assert (dot.red(), dot.green() < 100) == (224, True) and picture.green() > 150 and picture.red() < 60  # the green JPEG
    tile = rows[1].icon(0).pixmap(96, 54).toImage().pixelColor(11, 11)
    assert (tile.red(), tile.green(), tile.blue()) == (29, 32, 38)
    assert not page.delete_button.isEnabled()
    binned: list[str] = []
    page.trash = lambda path: binned.append(Path(path).name) or Path(path).unlink() is None  # (never the real Recycle Bin)
    answers = iter([QMessageBox.No])
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: next(answers))
    rows[0].setSelected(True)
    assert page.delete_button.isEnabled() and page.render_button.text() == "Render"
    page.choose_delete()  # asked, kept
    assert (demos / "PBs" / "pb-run.s3demo").exists()
    answers = iter([QMessageBox.Yes])
    page.choose_delete()
    assert binned == ["pb-run.s3demo"] and page.list.topLevelItemCount() == 3 and "Recycle Bin" in page.status.text()
    page.list.topLevelItem(0).setSelected(True)
    page.rename_to(page._selected(), "bad/name")
    assert "Not renamed" in page.status.text()
    page.rename_to(page._selected(), "Best Line")
    assert page._selected().name == "Best Line" and (tmp_path / "game" / "gamedata" / "replay-edits" / "Best Line.s3replay").exists()
