"""Cosmetic Builder (developer mode): the pack it writes passes the launcher's checks, exports as an installable .sce, round trips
through a project file and an opened pack, previews with the game's --cosmetic-preview command, and its page only shows in
developer mode."""
from __future__ import annotations

import json
import zipfile
from pathlib import Path

import pytest

from backend import cosmetic_builder as cb
from backend.errors import ValidationError
from backend.services import Services
from conftest import PNG


def images(tmp_path: Path, *names: str) -> dict[str, str]:
    out = {}
    for name in names:
        path = tmp_path / "art" / f"{name}.png"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(PNG)
        out[name] = str(path)
    return out


def tee_pack(tmp_path: Path) -> cb.BuilderPack:
    art = images(tmp_path, "tee", "tee_n", "tee_r", "thumb", "deck")
    return cb.BuilderPack(name="My Tees!", author="me", thumb=art["thumb"], items=[
        cb.BuilderItem(name="Night Tee", model="shortsleeve_male", shading="",  # Auto: PBR from its maps
                       images={"image": art["tee"], "normal": art["tee_n"], "roughness": art["tee_r"]}),
        cb.BuilderItem(name="Deck", model="skateboard", images={"image": art["deck"]})])


def test_the_pack_it_writes_passes_the_launchers_checks(tmp_path: Path) -> None:
    pack = tee_pack(tmp_path)
    assert pack.pack_id == "my-tees"
    result, notes = cb.check(pack)
    assert [i.name for i in result.items] == ["Night Tee", "Deck"] and notes == []
    assert result.items[0].pbr and result.items[0].maps == ("normal", "roughness") and not result.items[1].pbr
    folder = cb.stage(pack, tmp_path / "staged")
    info = json.loads((folder / "info.json").read_text(encoding="utf-8"))
    tee, deck = info["cosmetic_data"]
    assert tee == {"image_file": "night_tee.png", "model": "shortsleeve_male", "name": "Night Tee", "cosmetic_category": "shirt",
                   "normal_file": "night_tee_normal.png", "roughness_file": "night_tee_roughness.png"}
    assert deck["cosmetic_category"] == "skateboard" and (folder / "thumb.png").is_file()
    assert sorted(p.name for p in (folder / "mod").iterdir()) == ["deck.png", "night_tee.png", "night_tee_normal.png", "night_tee_roughness.png"]


@pytest.mark.parametrize("change, message", [
    (lambda p: p.items[0].images.pop("image"), "base colour"),
    (lambda p: setattr(p.items[1], "name", "Night Tee"), "same name"),
    (lambda p: setattr(p, "id", "Bad Id!"), "Pack id"),
    (lambda p: setattr(p.items[0], "model", "no such model!"), "not an alias"),
    (lambda p: p.items.clear(), "Add an item"),
])
def test_problems_are_reported(tmp_path: Path, change, message: str) -> None:
    pack = tee_pack(tmp_path)
    change(pack)
    with pytest.raises(ValidationError, match=message):
        cb.check(pack)


def test_the_exported_sce_installs(services: Services, tmp_path: Path) -> None:
    sce = cb.export_sce(tee_pack(tmp_path), tmp_path / "out" / "my-tees.sce")
    with zipfile.ZipFile(sce) as archive:
        assert {"info.json", "thumb.png", "mod/night_tee.png", "mod/deck.png"} <= set(archive.namelist())
    metadata = services.mods.install(sce)
    assert metadata.id == "my-tees" and metadata.type == "cosmetics_texture"


def test_a_project_and_an_opened_pack_round_trip(tmp_path: Path) -> None:
    pack = tee_pack(tmp_path)
    cb.save_project(pack, tmp_path / f"tees{cb.PROJECT_SUFFIX}")
    assert cb.load_project(tmp_path / f"tees{cb.PROJECT_SUFFIX}") == pack
    opened = cb.open_pack(cb.export_sce(pack, tmp_path / "my-tees.sce"), tmp_path / "work")
    assert opened.pack_id == "my-tees" and [i.name for i in opened.items] == ["Night Tee", "Deck"]
    assert set(opened.items[0].images) == {"image", "normal", "roughness"} and opened.thumb
    # the ids the game gave the items (no "id": the image_file in lower case) are written out: a re-export keeps them
    assert [i.key for i in opened.items] == ["night_tee.png", "deck.png"]
    again = cb.info_json(opened)
    assert [e["id"] for e in again["cosmetic_data"]] == ["night_tee.png", "deck.png"]
    assert [e["image_file"] for e in again["cosmetic_data"]] == ["night_tee.png", "deck.png"]
    assert {k: v for k, v in again.items() if k != "cosmetic_data"} == {k: v for k, v in cb.info_json(pack).items() if k != "cosmetic_data"}


def test_an_example_pack_opens_with_its_maps_found_by_name(tmp_path: Path) -> None:
    example = Path(__file__).resolve().parents[1] / "examples" / "example_pbr_cosmetics"
    opened = cb.open_pack(example, tmp_path)
    assert set(opened.items[0].images) == {"image", "normal", "roughness", "metallic", "emissive"}
    cb.check(opened)


def test_a_preview_runs_the_game_on_that_item_alone(tmp_path: Path) -> None:
    game = tmp_path / "game" / "skate 3.exe"
    game.parent.mkdir(); game.write_bytes(b"MZ")
    run = cb.preview_run(tee_pack(tmp_path), game, 1, tmp_path / "work", angles=6)
    assert run.command[0] == str(game) and run.cwd == game.parent
    for flag, value in (("--cosmetic-preview", run.out), ("--cosmetics-dir", run.work / "cosmetics"), ("--profile-dir", run.work / "profile")):
        assert run.command[run.command.index(flag) + 1] == str(value)
    assert "--hidden" in run.command and run.command[run.command.index("--cosmetic-preview-angles") + 1] == "6"
    staged = json.loads((run.work / "cosmetics" / "my-tees" / "info.json").read_text(encoding="utf-8"))
    assert [i["name"] for i in staged["cosmetic_data"]] == ["Deck"]  # only the previewed item: the game's item 0
    for k in (0, 1, 2, 10):
        (run.out / f"item0_{k}.png").write_bytes(PNG)
    assert [p.name for p in cb.preview_images(run)] == ["item0_0.png", "item0_1.png", "item0_2.png", "item0_10.png"]
    with pytest.raises(ValidationError, match="Settings"):
        cb.preview_run(tee_pack(tmp_path), tmp_path / "nope.exe", 0, tmp_path / "work")


def test_the_edit_skater_picture_is_made_by_the_game(qtbot, services: Services, tmp_path: Path) -> None:
    game = tmp_path / "game" / "skate 3.exe"
    game.parent.mkdir(); game.write_bytes(b"MZ")
    run = cb.thumbnail_run(tee_pack(tmp_path), game, 0, tmp_path / "work")
    assert run.command[-2:] == ["--cosmetic-thumbnail", str(run.out)] and "1920,1080" in run.command
    assert cb.thumbnail_image(run) is None
    (run.out / "item0_thumb.png").write_bytes(PNG)
    assert cb.thumbnail_image(run) == run.out / "item0_thumb.png"
    # the page keeps the picture, puts it in the item's slot and, with no pack picture yet, in the pack's
    from gui.cosmetic_builder_page import CosmeticBuilderPage
    page = CosmeticBuilderPage(lambda: str(game), lambda folder: "", tmp_path / "builder")
    qtbot.addWidget(page)
    page.pack = tee_pack(tmp_path); page.pack.thumb = ""; page.load_pack_into_form()
    page._thumbnail_finished(run, 0, 0)
    kept = Path(page.pack.items[0].images["thumbnail"])
    assert kept.is_file() and kept.parent == tmp_path / "builder" / "thumbnails" and page.pack.thumb == str(kept)
    assert page.slots["thumbnail"].path == str(kept) and page.pack_thumb.path == str(kept)
    assert cb.info_json(page.pack)["cosmetic_data"][0]["thumbnail"] == "night_tee_thumb.png"


def test_the_builder_page_is_always_there(qtbot, services: Services, tmp_path: Path) -> None:
    """User, 2026-12-20: "remove devoloper mode toggle and just have it on always like dont even put in the config"."""
    from gui.main_window import MainWindow
    window = MainWindow(services)
    qtbot.addWidget(window)
    assert window.cosmetic_builder_button.isVisibleTo(window) and "developer_mode" not in services.settings.load()["ui"]
    assert not hasattr(window, "developer_mode_box")
    window.cosmetic_builder_button.click()
    assert window.ui.pages.currentWidget() is window.cosmetic_builder
    page = window.cosmetic_builder
    page.pack = tee_pack(tmp_path); page.load_pack_into_form()
    assert page.run_check() and page.item_list.count() == 2
    page.install()
    assert "my-tees" in services.mods.list()
    assert "my-tees" in services.profiles.get(services.settings.get("active_profile")).enabled_mods


def test_a_new_item_uses_the_game_shader() -> None:
    """User, 2026-12-20: "have the default cosmetic builder be the game shader not the pbr one"; a pack made before keeps its own."""
    item = cb.BuilderItem(name="Tee")
    assert item.shading == "game"
    assert cb.info_json(cb.BuilderPack(name="P", items=[item]))["cosmetic_data"][0]["shading"] == "game"


def test_an_item_code_from_edit_skater_fills_model_and_variant(qtbot, services: Services, tmp_path: Path) -> None:
    """User, 2026-12-02: Ctrl+C in Edit Skater (developer mode) copies the highlighted item's code, "0x<model>:0x<variant>";
    pasted into the Model box it becomes the model and the variant."""
    assert cb.split_item_code("0x534D000000000001:0x0000059603E38817") == ("0x534d000000000001", "0x0000059603e38817")
    assert cb.split_item_code(" 0x5332aaaaaaaaaaaa : 0x1 ") == ("0x5332aaaaaaaaaaaa", "0x1")
    for other in ("backpack", "0x534d000000000001", "mike_prop__bag_mike", "0xzz:0x1", ""):
        assert cb.split_item_code(other) is None
    from gui.main_window import MainWindow
    window = MainWindow(services)
    qtbot.addWidget(window)
    page = window.cosmetic_builder
    page.pack = tee_pack(tmp_path); page.load_pack_into_form()
    page.item_model.setEditText("0x534d000000000001:0x0000059603e38817")
    item = page.pack.items[page.current]
    assert item.model == "0x534d000000000001" and item.material == "0x0000059603e38817"
    assert page.item_material.text() == "0x0000059603e38817"


def test_the_builder_fits_the_window_at_full_size(qtbot, services: Services, monkeypatch) -> None:
    """User, 2026-11-29: "cosmetic tools is completly broken with the smaller UI" (the page no longer scales down): its columns
    scroll instead of squashing, nothing is cut off at the side, and when narrow the item editor and the preview are two tabs
    ("make the render preview a tab when scaled small")."""
    from PyQt5.QtCore import Qt
    from backend.controllers import devices
    from gui.main_window import MainWindow
    monkeypatch.setattr(devices, "WINDOWS", False)  # never the user's pads
    window = MainWindow(services)
    qtbot.addWidget(window)
    window.setAttribute(Qt.WA_DontShowOnScreen, True)
    window.show()
    window.navigate(window.COSMETIC_BUILDER_PAGE)
    page = window.cosmetic_builder
    for size, beside in (((1600, 950), True), ((1200, 750), True), ((960, 620), False), ((1400, 900), True)):
        window.resize(*size)
        qtbot.wait(60)
        assert page.preview_beside is beside, size
        assert page.tabs.isVisible() is not beside
        if beside:
            assert page.tabs.count() == 0 and page.editor_scroll.isVisible() and page.preview_host.isVisible()
        else:
            assert [page.tabs.tabText(i) for i in range(page.tabs.count())] == ["Item", "Preview"]
            assert page.tabs.widget(0) is page.editor_scroll and page.tabs.widget(1) is page.preview_host
            page.tabs.setCurrentIndex(0)
            page.show_preview_tab()  # a finished render brings the Preview tab to the front
            assert page.tabs.currentWidget() is page.preview_host
            page.tabs.setCurrentIndex(0)
        for scroll in (page.left_scroll, page.editor_scroll):
            assert scroll.widget().minimumSizeHint().width() <= scroll.viewport().width(), size  # nothing cut off at the side
        assert page.pack_name.height() >= page.pack_name.sizeHint().height()  # fields keep their height (they were squashed)



def test_a_check_that_cannot_run_is_said_and_the_launcher_goes_on(qtbot, tmp_path: Path, monkeypatch) -> None:
    """User, 2026-12-08: after making a cosmetic, installing it and making a new one, "when selecting the model the launcher always
    crashes for certain people". Each pick in the Model box runs the check again, which copies the pack's images into a scratch
    folder: an error there that was not a check failure (an image another program holds, OneDrive's online-only files) left the
    timer's slot and PyQt ended the launcher. Now it is said on the check line."""
    from gui.cosmetic_builder_page import CosmeticBuilderPage
    page = CosmeticBuilderPage(lambda: "", lambda folder: "", tmp_path / "builder")
    qtbot.addWidget(page)
    page.pack = tee_pack(tmp_path); page.load_pack_into_form()
    assert page.run_check()

    def held(*_args, **_kwargs):
        raise PermissionError(13, "The process cannot access the file because it is being used by another process")
    monkeypatch.setattr(cb.shutil, "copy2", held)
    page.item_model.setCurrentIndex(page.item_model.findData("hoodie_male"))  # a pick in the Model box: the check runs on its timer
    qtbot.waitUntil(lambda: "could not run" in page.check_label.text(), timeout=2000)
    assert "being used by another process" in page.check_label.text()
    assert page.run_check() is False


def test_a_scratch_file_still_held_does_not_fail_the_check(tmp_path: Path, monkeypatch) -> None:
    """The check's scratch folder is removed with whatever another program still holds left behind (an antivirus scanning the
    fresh copy holds it open on some PCs; Windows will not delete an open file): the check's answer stands."""
    held = []
    real_stage = cb.stage

    def stage_and_hold(pack, folder):
        staged = real_stage(pack, folder)
        held.append(open(staged / "info.json", "rb"))
        return staged
    monkeypatch.setattr(cb, "stage", stage_and_hold)
    try:
        result, _notes = cb.check(tee_pack(tmp_path))
        assert len(result.items) == 2 and held
    finally:
        for f in held: f.close()


def test_an_unexpected_error_is_logged_and_shown_once(qtbot, tmp_path: Path, monkeypatch, caplog) -> None:
    """gui/error_report.py: an error no code catches goes into launcher.log and a message, not the end of the launcher; the same
    error again within 10 s (a timer's) does not pile up messages."""
    from PyQt5.QtWidgets import QMessageBox
    from gui import error_report
    shown = []
    monkeypatch.setattr(QMessageBox, "warning", staticmethod(lambda parent, title, text, *a: shown.append((title, text))))
    monkeypatch.setattr(error_report, "_last_shown", ("", 0.0))
    monkeypatch.setattr(error_report, "_logs", tmp_path / "logs")
    try:
        raise PermissionError(13, "held")
    except PermissionError as exc:
        error = (type(exc), exc, exc.__traceback__)
    with caplog.at_level("ERROR", logger="launcher.errors"):
        error_report.report(*error)
        error_report.report(*error)
    assert len(shown) == 1 and shown[0][0] == "Something went wrong" and "held" in shown[0][1] and "launcher.log" in shown[0][1]
    assert sum("Unexpected error" in r.message for r in caplog.records) == 2 and caplog.records[0].exc_info
