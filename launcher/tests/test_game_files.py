"""First launch: the game files (ISO, Title Update 3, DLC, Skate 2, Skate 1) and the setup window, on tiny synthetic files."""
from __future__ import annotations

import struct
from pathlib import Path

import pytest

from backend.game_files import GameFileError, GameFiles, valid_online_name
from backend.game_settings import GameSettings
from backend.services import Services
from gui.first_launch import FirstLaunchDialog, needs_first_launch
from gui.game_settings_panel import GameSettingsPanel

SECTOR = 2048
MAGIC = b"MICROSOFT*XBOX*MEDIA"

CONFIG = """# Skate 3 Native playtest settings.
# Online (on / off): older builds.
online = on
# Online speed (on / off): faster.
online_speed = off
# Discord status (on / off): show it.
discord_status = off
[maps]
# Your name online: up to 16 letters.
online_name =
# Skate 2 data: an ISO or a folder.
skate2_data =
"""


def entry(name: str, sector: int, size: int, directory: bool, last: bool = True) -> bytes:
    raw = name.encode("latin-1")
    body = struct.pack("<HHIIBB", 0, 0, sector, size, 0x10 if directory else 0x20, len(raw)) + raw
    return body + b"\xff" * (-len(body) % 4)


def make_iso(path: Path, *dirs_and_file: str) -> Path:
    """A fake game-only XDVDFS image with the file `a/b/c` (each directory holds only the next entry)."""
    names = list(dirs_and_file)
    image = bytearray(SECTOR * 40)
    sectors = [33 + i for i in range(len(names))]   # root at 33, then one sector per level
    volume = 32 * SECTOR
    image[volume:volume + 20] = MAGIC
    struct.pack_into("<II", image, volume + 20, sectors[0], SECTOR)
    image[volume + 0x7EC:volume + 0x7EC + 20] = MAGIC
    for number, name in enumerate(names):
        last = number == len(names) - 1
        nxt = 0 if last else sectors[number + 1]
        data = entry(name, nxt, 0 if last else SECTOR, not last)
        image[sectors[number] * SECTOR:sectors[number] * SECTOR + len(data)] = data
    path.write_bytes(bytes(image))
    return path


def skate3_iso(path: Path) -> Path:
    return make_iso(path, "data", "big", "db.big")


def skate2_iso(path: Path) -> Path:
    return make_iso(path, "data", "db", "db.big")


def skate1_iso(path: Path) -> Path:
    return make_iso(path, "data", "content", "world", "stream", "BAM.xst")


def package(path: Path, title: int = 0x454108E6, content: int = 0x2, magic: bytes = b"LIVE") -> Path:
    head = bytearray(0x1000)
    head[:4] = magic
    struct.pack_into(">I", head, 0x344, content)
    struct.pack_into(">I", head, 0x360, title)
    head[0x379] = 0x24
    path.write_bytes(bytes(head))
    return path


@pytest.fixture
def game(tmp_path: Path) -> Path:
    folder = tmp_path / "game"
    (folder / "gamedata").mkdir(parents=True)
    (folder / "gamedata" / "config.ini").write_bytes(CONFIG.replace("\n", "\r\n").encode())
    return folder


@pytest.fixture
def user_files(tmp_path: Path) -> Path:
    folder = tmp_path / "downloads"
    folder.mkdir()
    return folder


def test_every_row_button_opens_a_chooser(game: Path) -> None:
    # a row's pick with no first-launch chooser raised KeyError on its button (the Skate It row, build 609845)
    from gui.first_launch import CHOOSERS
    actions = [action for item in GameFiles(game).items() for _, action in item.picks]
    assert "skate_it_iso" in actions and all(action in CHOOSERS for action in actions)


def test_iso_found_in_gamedata(game: Path) -> None:
    skate3_iso(game / "gamedata" / "skate3.iso")
    iso, where = GameFiles(game).skate3_iso()
    assert iso == game / "gamedata" / "skate3.iso" and where == "gamedata"


def test_iso_found_through_iso_txt(game: Path, user_files: Path) -> None:
    iso = skate3_iso(user_files / "Skate 3.iso")
    (game / "gamedata" / "iso.txt").write_bytes(("# note\r\n# note\r\n" + str(iso) + "\r\n").encode())
    assert GameFiles(game).skate3_iso() == (iso, "iso.txt")


def test_iso_pick_writes_iso_txt_exactly(game: Path, user_files: Path) -> None:
    iso = skate3_iso(user_files / "Skate 3.iso")
    files = GameFiles(game)
    assert files.skate3_iso()[0] is None
    files.pick_skate3_iso(iso)
    expected = ("# Your Skate 3 disc image, chosen when the game asked for it (the game reads it where it is).\r\n"
                "# Delete this file to choose another one, or put the ISO itself in this folder.\r\n" + str(iso) + "\r\n")
    assert (game / "gamedata" / "iso.txt").read_bytes() == expected.encode("utf-8")
    assert files.skate3_iso() == (iso, "iso.txt")
    assert not (game / "gamedata" / iso.name).exists()   # read in place, never copied


def test_wrong_disc_rejected(game: Path, user_files: Path) -> None:
    files = GameFiles(game)
    with pytest.raises(GameFileError, match="not a Skate 3 disc"):
        files.pick_skate3_iso(skate2_iso(user_files / "skate2.iso"))
    junk = user_files / "junk.iso"
    junk.write_bytes(b"nothing" * 10)
    with pytest.raises(GameFileError, match="not an Xbox 360"):
        files.pick_skate3_iso(junk)
    assert not (game / "gamedata" / "iso.txt").exists()


def test_title_update_pick_is_brought_in(game: Path, user_files: Path) -> None:
    tu = package(user_files / "TU_12K2276_000000C000000.00000000000O3", content=0xB0000)
    files = GameFiles(game)
    assert files.skate3_tu() is None and not files.skate3_ready()
    files.pick_skate3_tu(tu)
    assert (game / "gamedata" / tu.name).is_file() and tu.is_file()   # the user's file stays
    assert files.skate3_tu() == game / "gamedata" / tu.name
    skate3_iso(game / "gamedata" / "disc.iso")
    assert files.skate3_ready()
    with pytest.raises(GameFileError):
        files.pick_skate3_tu(package(user_files / "dlc.bin", content=0x2))
    bare = user_files / "default.xexp"
    bare.write_bytes(b"xexp")
    assert files.pick_skate3_tu(bare).added == [bare]


def test_dlc_count_and_other_packages_skipped(game: Path, user_files: Path) -> None:
    files = GameFiles(game)
    good = [package(user_files / f"dlc{i}.bin") for i in range(2)]
    other_game = package(user_files / "other.bin", title=0x12345678)
    update = package(user_files / "tu.bin", content=0xB0000)
    not_package = user_files / "readme.txt"
    not_package.write_text("hi")
    result = files.add_skate3_dlc([*good, other_game, update, not_package])
    assert result.added == good and len(result.skipped) == 3
    assert all(reason for _, reason in result.skipped)
    assert len(files.skate3_dlc()) == 2
    assert not (game / "gamedata" / "DLC" / "other.bin").exists()


def test_skate2_set_through_config_ini(game: Path, user_files: Path) -> None:
    files = GameFiles(game)
    assert files.skate2_state() == (False, "missing")
    with pytest.raises(GameFileError, match="not a Skate 2 disc"):
        files.pick_skate2(skate3_iso(user_files / "wrong.iso"))
    iso = skate2_iso(user_files / "skate2.iso")
    files.pick_skate2(iso)
    ok, _ = files.skate2_state()
    assert ok
    text = (game / "gamedata" / "config.ini").read_bytes().decode()
    assert f"skate2_data = {iso}\r\n" in text and "online_name =" in text  # "key =" written by the game becomes "key = value"
    folder = user_files / "s2folder"
    (folder / "data" / "db").mkdir(parents=True)
    (folder / "data" / "db" / "db.big").write_bytes(b"x")
    files.pick_skate2(folder)
    assert files.skate2_value() == str(folder)
    with pytest.raises(GameFileError):
        files.pick_skate2(user_files)


def test_skate2_dlc_kept(game: Path, user_files: Path) -> None:
    files = GameFiles(game)
    result = files.add_skate2_dlc([package(user_files / "s2.bin", title=0x45410999), package(user_files / "s3.bin")])
    assert len(result.added) == 1 and len(result.skipped) == 1
    assert len(files.skate2_dlc()) == 1 and (game / "gamedata" / "skate2" / "DLC" / "s2.bin").is_file()


def test_skate1_is_a_disc_image_only(game: Path, user_files: Path) -> None:
    """Skate 1 has no DLC and no title update: one row, the disc image, read in place through config.ini skate1_data."""
    files = GameFiles(game)
    rows = [i for i in files.items() if i.game == "Skate 1"]
    assert len(rows) == 1 and rows[0].status == "optional" and rows[0].picks == (("ISO...", "skate1_iso"),)
    assert files.skate1_state() == (False, "missing")
    with pytest.raises(GameFileError, match="not a Skate 1 disc"):
        files.pick_skate1(skate3_iso(user_files / "wrong.iso"))
    with pytest.raises(GameFileError, match="not an Xbox 360"):
        files.pick_skate1(user_files / "missing.iso")
    iso = skate1_iso(user_files / "Skate_1.iso")
    result = files.pick("skate1_iso", [iso])
    assert result.added == [iso] and "not copied" in result.message
    assert files.skate1_state() == (True, str(iso))
    assert [i.status for i in files.items() if i.game == "Skate 1"] == ["ok"]
    assert not (game / "gamedata" / iso.name).exists()   # read in place, never copied
    text = (game / "gamedata" / "config.ini").read_bytes().decode()
    assert f"skate1_data = {iso}\r\n" in text and "skate2_data =\r\n" in text   # the older file's line was added, nothing else moved
    assert text.index("skate2_data") < text.index("skate1_data") < len(text)
    assert GameSettings(game / "gamedata" / "config.ini").load().find("maps", "skate1_data").value == str(iso)


def test_skate1_data_folder_is_accepted(game: Path, user_files: Path) -> None:
    files = GameFiles(game)
    folder = user_files / "preview"
    (folder / "content" / "world" / "stream").mkdir(parents=True)
    with pytest.raises(GameFileError, match="BAM.xst"):
        files.pick_skate1(folder)
    (folder / "content" / "world" / "stream" / "BAM.xst").write_bytes(b"x")
    files.pick_skate1(folder)
    assert files.skate1_state() == (True, str(folder))
    nested = user_files / "nested"
    (nested / "data" / "content" / "world" / "stream").mkdir(parents=True)
    (nested / "data" / "content" / "world" / "stream" / "BAM.xst").write_bytes(b"x")
    files.pick_skate1(nested)
    assert files.skate1_value() == str(nested)


def wii_image(path: Path, game: bytes = b"RVSP69", decrypted: bool = True) -> Path:
    """A fake Wii disc header: the game id, the Wii magic at +0x18, +0x61 = 1 when its partitions are unencrypted."""
    head = bytearray(0x400)
    head[:len(game)] = game
    struct.pack_into(">I", head, 0x18, 0x5D1C9EA3)
    head[0x61] = 1 if decrypted else 0
    path.write_bytes(bytes(head))
    return path


def test_skate_it_takes_a_decrypted_image_or_a_dolphin_folder(game: Path, user_files: Path) -> None:
    """Skate It (Wii): its maps from a decrypted disc image or Dolphin's "Extract Entire Disc" folder; an encrypted image is refused
    (the game holds no Wii key), with what to do instead."""
    files = GameFiles(game)
    rows = [i for i in files.items() if i.game == "Skate It"]
    assert len(rows) == 1 and rows[0].status == "optional" and rows[0].picks == (("ISO...", "skate_it_iso"), ("Folder...", "skate_it_folder"))
    assert files.skate_it_state() == (False, "missing")
    with pytest.raises(GameFileError, match="Extract Entire Disc"):
        files.pick_skate_it(wii_image(user_files / "SkateIt.iso", decrypted=False))
    with pytest.raises(GameFileError, match="not Skate It"):
        files.pick_skate_it(wii_image(user_files / "other.iso", game=b"RMGE01"))
    with pytest.raises(GameFileError, match="not a Wii"):
        files.pick_skate_it(skate3_iso(user_files / "skate3.iso"))
    folder = user_files / "Skate It"
    level = folder / "DATA" / "files" / "data" / "level" / "DIST_Sk8it_Xgames"
    level.mkdir(parents=True)
    with pytest.raises(GameFileError, match="no Skate It maps"):
        files.pick_skate_it(folder)
    (level / "DIST_Sk8it_Xgames_Pres.wst").write_bytes(b"ATOC")
    result = files.pick("skate_it_folder", [folder])
    assert result.added == [folder] and "not copied" in result.message
    assert files.skate_it_state() == (True, str(folder))
    text = (game / "gamedata" / "config.ini").read_bytes().decode()
    assert f"skate_it_data = {folder}\r\n" in text and text.index("skate2_data") < text.index("skate_it_data")  # an older file: added under skate2_data
    iso = wii_image(user_files / "skate_it_decrypted.iso")
    files.pick("skate_it_iso", [iso])
    assert files.skate_it_state() == (True, str(iso)) and not (game / "gamedata" / iso.name).exists()  # read in place, never copied
    assert [i.status for i in files.items() if i.game == "Skate It"] == ["ok"]


def test_no_gamedata_means_no_files(tmp_path: Path) -> None:
    with pytest.raises(GameFileError):
        GameFiles(tmp_path)


def test_online_name_rules() -> None:
    assert valid_online_name("") and valid_online_name("Tony Hawk_-'1")
    assert not valid_online_name("x" * 17) and not valid_online_name("bad!")


def test_online_key_hidden_in_panel(qtbot, game: Path) -> None:
    panel = GameSettingsPanel()
    qtbot.addWidget(panel)
    panel.set_file(game / "gamedata" / "config.ini")
    names = {label.toolTip() for label in panel.findChildren(type(panel.note)) if label.toolTip()}
    assert "online_speed" in names and "online" not in names
    assert panel.setup_button.text() == "Game files and setup..."


def make_services(tmp_path: Path, game: Path) -> Services:
    services = Services.create(tmp_path / "launcher-data")
    settings = services.settings.load()
    settings["game"]["executable"] = str(game / "skate 3.exe")
    services.settings.save(settings)
    return services


def test_dialog_done_saves_settings_and_flag(qtbot, tmp_path: Path, game: Path) -> None:
    services = make_services(tmp_path, game)
    assert needs_first_launch(services) == game
    dialog = FirstLaunchDialog(services, game)
    qtbot.addWidget(dialog)
    dialog.name_edit.setText("Skater 1")
    dialog.discord_check.setChecked(True)
    dialog.speed_check.setChecked(True)
    dialog.name_edit.setText("bad!")
    dialog.done_button.click()
    assert not services.settings.load()["first_launch_done"] and dialog.error.text()
    assert GameSettings(game / "gamedata" / "config.ini").load().find("maps", "online_name").value == ""
    dialog.name_edit.setText("Skater 1")
    dialog.done_button.click()
    assert services.settings.load()["first_launch_done"] is True
    loaded = GameSettings(game / "gamedata" / "config.ini").load()
    assert loaded.find("maps", "online_name").value == "Skater 1"
    assert loaded.find("", "discord_status").value == "on" and loaded.find("", "online_speed").value == "on"
    assert loaded.find("", "online").value == "on"   # untouched
    assert needs_first_launch(services) == game       # the disc image and TU3 are still missing


def test_dialog_later_does_not_record(qtbot, tmp_path: Path, game: Path) -> None:
    services = make_services(tmp_path, game)
    dialog = FirstLaunchDialog(services, game)
    qtbot.addWidget(dialog)
    dialog.later_button.click()
    assert not services.settings.load()["first_launch_done"]


def test_dialog_without_config_disables_settings_and_not_needed_when_ready(qtbot, tmp_path: Path, game: Path, user_files: Path) -> None:
    (game / "gamedata" / "config.ini").unlink()
    services = make_services(tmp_path, game)
    dialog = FirstLaunchDialog(services, game)
    qtbot.addWidget(dialog)
    assert not dialog.name_edit.isEnabled() and "Start the game once" in dialog.settings_note.text()
    dialog.apply_pick("skate3_iso", [user_files / "missing.iso"])
    assert dialog.error.text()
    skate3_iso(game / "gamedata" / "d.iso")
    package(game / "gamedata" / "tu", content=0xB0000)
    dialog.done_button.click()
    assert needs_first_launch(services) is None


def test_no_dialog_without_gamedata(tmp_path: Path) -> None:
    folder = tmp_path / "recomp"
    folder.mkdir()
    services = make_services(tmp_path, folder)
    assert needs_first_launch(services) is None
