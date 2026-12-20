"""Settings > Game: the game's config.ini read as switches / numbers / choices / text and written back in place."""
from __future__ import annotations

from pathlib import Path

from backend.game_settings import GameSettings

CONFIG = """# Skate 3 Native playtest settings. Save this file and restart the game to apply them.
# Frame-rate cap (frames per second). 0 = uncapped.
max_fps = 300
# Online speed (on / off): the game runs 3.3% faster.
online_speed = off
# Brightness (exposure) in stops, -3 to 3: 0 = the game's own picture.
exposure_ev = -1
[mods]
# Graphics Overhaul: dynamic lighting.
graphics_overhaul = off
[controls]
# Button pictures on screen: auto = the pad you used last, xbox = always Xbox, playstation = always PlayStation.
button_prompts = auto
# ----------------------------------------------------------------
# DEV - DO NOT TOUCH.
# ----------------------------------------------------------------
[dev]
# Speed wobble: 1 = the real game, 0.5 = half (0 to 5).
speed_wobble_strength = 1
# Input delay: up to 500.
input_delay_ms = 0
"""


def test_reads_kinds_and_writes_only_the_value(tmp_path: Path) -> None:
    path = tmp_path / "config.ini"
    path.write_bytes(CONFIG.replace("\n", "\r\n").encode())
    g = GameSettings(path).load()
    kinds = {s.key: (s.kind, s.choices, s.minimum, s.maximum, s.decimals) for sec in g.sections for s in sec.settings}
    assert kinds["max_fps"][0] == "number" and kinds["online_speed"][0] == "switch"
    assert kinds["exposure_ev"][:4] == ("number", [], -3.0, 3.0)
    assert kinds["graphics_overhaul"][0] == "switch"
    assert kinds["button_prompts"][:2] == ("choice", ["auto", "xbox", "playstation"])
    assert kinds["speed_wobble_strength"][2:] == (0.0, 5.0, 2) and kinds["input_delay_ms"][2:4] == (0.0, 500.0)
    assert [s.title for s in g.sections] == ["Game", "Mods", "Controllers", "Testing (dev)"] and g.sections[-1].developer
    assert g.set("mods", "graphics_overhaul", "on") and g.set("", "exposure_ev", "-0.75") and not g.set("mods", "nope", "x")
    g.save()
    written = path.read_bytes().decode()
    assert written == CONFIG.replace("graphics_overhaul = off", "graphics_overhaul = on").replace("exposure_ev = -1", "exposure_ev = -0.75").replace("\n", "\r\n")
    assert GameSettings(path).load().find("mods", "graphics_overhaul").value == "on"


def test_path_settings_have_file_and_folder_pickers(qtbot, tmp_path: Path) -> None:
    from PyQt5.QtWidgets import QPushButton
    from gui.game_settings_panel import GameSettingsPanel
    config = tmp_path / "config.ini"
    config.write_text("[online]\n# Your Skate 2: its disc image or a folder.\nskate2_data =\n# Your Skate 1: its disc image or a folder.\n"
                      "skate1_data =\n# Your name.\nonline_name =\n", encoding="utf-8")
    panel = GameSettingsPanel()
    qtbot.addWidget(panel)
    panel.set_file(config)
    names = {button.objectName() for button in panel.findChildren(QPushButton)}
    assert {"pick_skate2_data_file", "pick_skate2_data_folder"} <= names  # the Skate 2 ISO or its folder
    assert {"pick_skate1_data_file", "pick_skate1_data_folder"} <= names  # the Skate 1 ISO or its folder
    assert not any(name.startswith("pick_online_name") for name in names)  # a plain text setting has none


def _keys(panel) -> set[str]:
    from PyQt5.QtWidgets import QLabel
    return {label.toolTip() for label in panel.findChildren(QLabel) if label.objectName() == "settingName"}


def test_game_tab_and_developer_tab_split_the_file(qtbot, tmp_path: Path) -> None:
    """Settings > Game: the player's settings, without the [mods] switches (the Mods page's cards) or [dev]; Settings >
    Developer: only [dev]. A change in one keeps a change the other made (both write the same file)."""
    from gui.game_settings_panel import GameSettingsPanel
    from gui.widgets import ToggleSwitch
    path = tmp_path / "config.ini"
    path.write_text(CONFIG, encoding="utf-8")
    game, dev = GameSettingsPanel(), GameSettingsPanel(developer=True)
    for panel in (game, dev):
        qtbot.addWidget(panel); panel.set_file(path)
    # verbose_log: an older file gets the Verbose logging switch among the game's own settings (GAME_KEYS_ADDED): Settings > Game
    assert _keys(game) == {"max_fps", "online_speed", "exposure_ev", "button_prompts", "verbose_log"}
    # gpu_limit_on: an older [dev] section gets the GPU limit switch added (game_settings_panel.DEV_KEYS_ADDED)
    assert _keys(dev) == {"speed_wobble_strength", "input_delay_ms", "gpu_limit_on"}
    assert "max_fps = 300\n# Verbose logging" in path.read_text(encoding="utf-8") and path.read_text(encoding="utf-8").count("verbose_log") == 1
    assert not dev.setup_button.isVisibleTo(dev)
    switch = game.findChild(ToggleSwitch, "switch_online_speed")
    switch.setChecked(True)
    dev._write(dev.settings.find("dev", "input_delay_ms"), "40")  # the developer tab's model still says online_speed = off
    written = GameSettings(path).load()
    assert written.find("", "online_speed").value == "on" and written.find("dev", "input_delay_ms").value == "40"


def test_config_only_keys_have_no_switch(qtbot, tmp_path: Path) -> None:
    """road_camera is a config.ini-only setting (user, 2026-12-12): the file keeps it, Settings > Game shows no row for it."""
    from gui.game_settings_panel import GameSettingsPanel
    path = tmp_path / "config.ini"
    path.write_text(CONFIG.replace("exposure_ev = -1\n", "exposure_ev = -1\n# Road camera (on / off): the real game's road camera.\n"
                                   "road_camera = off\n"), encoding="utf-8")
    assert GameSettings(path).load().find("", "road_camera").value == "off"
    game = GameSettingsPanel()
    qtbot.addWidget(game); game.set_file(path)
    assert _keys(game) == {"max_fps", "online_speed", "exposure_ev", "button_prompts", "verbose_log"}  # (verbose_log: added to an older file, GAME_KEYS_ADDED)


def test_names_and_lines_do_not_repeat_themselves() -> None:
    from backend.game_settings import Setting
    from gui.game_settings_panel import _title_and_text
    fps = Setting("", "max_fps", "300", "Frame-rate cap (frames per second). 0 = uncapped.", "number")
    assert _title_and_text(fps) == ("Frame-rate cap", "0 = uncapped.")
    speed = Setting("", "online_speed", "on", "Online speed (on / off): the game runs 3.3% faster.", "switch")
    assert _title_and_text(speed) == ("Online speed", "The game runs 3.3% faster.")
    trail = Setting("", "skate_barrier_break", "off", "S.K.A.T.E. barrier break (on / off): Skate 2's rule.", "switch")
    assert _title_and_text(trail) == ("S.K.A.T.E. barrier break", "Skate 2's rule.")


def test_settings_search_hides_what_does_not_match(qtbot, tmp_path: Path) -> None:
    """User, 2026-12-20: "in settings in the launcher add a search make it index everything": a row's name, description, config
    key and choices are searched, any case; a rebuild (config.ini changed) keeps the search; an empty search shows every row."""
    from PyQt5.QtWidgets import QLabel
    from gui.game_settings_panel import GameSettingsPanel
    from gui.widgets import filter_setting_rows
    path = tmp_path / "config.ini"
    path.write_text(CONFIG, encoding="utf-8")
    panel = GameSettingsPanel()
    qtbot.addWidget(panel)
    panel.set_file(path)
    def shown() -> set[str]:
        return {label.toolTip() for label in panel.findChildren(QLabel) if label.objectName() == "settingName" and label.isVisibleTo(panel)}
    everything = shown()
    assert {"max_fps", "exposure_ev", "online_speed"} <= everything
    assert filter_setting_rows(panel, "uncapped") == 1 and shown() == {"max_fps"}        # its description
    assert filter_setting_rows(panel, "ONLINE_SPEED") == 1 and shown() == {"online_speed"}  # its config key
    assert filter_setting_rows(panel, "no such setting") == 0 and not shown()
    panel.search = "brightness"
    panel._reload()
    assert shown() == {"exposure_ev"}
    assert filter_setting_rows(panel, "") == len(everything) and shown() == everything


def test_settings_search_box_picks_the_tab(qtbot, services) -> None:
    """The box over the Settings tabs: tabs without a match are hidden and the first with one is shown; cleared, all come back."""
    from gui.main_window import MainWindow
    window = MainWindow(services)
    qtbot.addWidget(window)
    tabs = window.ui.settingsTabs
    names = [tabs.tabText(i) for i in range(tabs.count())]
    launch = names.index("Launch")
    window.settings_search.setText("log files")
    assert tabs.currentIndex() == launch and [tabs.isTabVisible(i) for i in range(tabs.count())].count(True) == 1
    window.settings_search.setText("")
    assert all(tabs.isTabVisible(i) for i in range(tabs.count()))

