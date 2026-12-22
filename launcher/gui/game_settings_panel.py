"""Settings > Game: the game's config.ini as switches, numbers, choices and text (backend/game_settings.py).

Every change is written to the file at once (only that value's line changes). The game reads the file when it starts; the
Mods switches also from its own pause menu while it runs. The file is watched, so a change the game makes (F5, the
brightness keys, its Mods menu) shows here too.

Two of these read the same file (user, 2026-11-28, "clean up the settings"): Settings > Game has the player's settings, and
Settings > Developer the [dev] testing ones (`developer=True`). The [mods] switches are the Mods page's built-in cards, so
they are not repeated here.
"""
from __future__ import annotations

import re
import shutil
from pathlib import Path

from PyQt5.QtCore import QFileSystemWatcher, Qt, QTimer
from PyQt5.QtWidgets import (QComboBox, QDoubleSpinBox, QFileDialog, QHBoxLayout, QLabel, QLineEdit, QPushButton, QScrollArea,
                             QSizePolicy, QSpinBox, QVBoxLayout, QWidget)

from backend.game_settings import GameSettings, Setting
from .widgets import SettingsCard, ToggleSwitch, filter_setting_rows, section_title, setting_row


# Settings that hold a path: buttons beside the text pick it (user, 2026-11-24: "have a button let you pick by file ... for
# the skate 2 iso along side just the path input"). key -> (button text, "file" or "folder", file filter).
PATH_PICKERS: dict[str, list[tuple[str, str, str]]] = {
    "skate2_data": [("ISO...", "file", "Skate 2 disc image (*.iso);;All files (*)"), ("Folder...", "folder", "")],
    "skate1_data": [("ISO...", "file", "Skate 1 disc image (*.iso);;All files (*)"), ("Folder...", "folder", "")],
    "skate_it_data": [("ISO...", "file", "Decrypted Skate It disc image (*.iso);;All files (*)"), ("Folder...", "folder", "")],
    "blender": [("Browse...", "file", "Blender (blender.exe);;Programs (*.exe)")],
    # user, 2026-11-26: "in the launcher we need a way to link skater xl map folder"
    "skaterxl_maps": [("Folder...", "folder", "")],
    "ps3_files": [("Folder...", "folder", "")],
}


# ==== gpu limit toggle ==== [dev] keys an older config.ini lacks: (key, value, comment lines, the [dev] keys to put it after,
# first found). Added the first time the file is shown, so Settings > Developer has the switch.
DEV_KEYS_ADDED = [("gpu_limit_on", "on", ("GPU limit (on / off): on = the game uses at most gpu_limit percent of the graphics card (the rest stays free for",
                                          "the PC); off = no limit, whatever gpu_limit says."),
                   ("startup_sequence", "pad_poll_hz", "input_delay_ms", "debug_camera", "online_speed_percent"))]
# ==== verbose log ==== (user 2026-12-20: "add verbose logging option in the settings", "move verbose out the dev tab") the game's
# own keys an older config.ini lacks, outside [dev]: (key, value, comment lines, the keys to put it after, first found). The switch
# is on Settings > Game before the game has run once (the game writes the key itself at its first start).
GAME_KEYS_ADDED = [("verbose_log", "off", ("Verbose logging (on / off): on = more in gamedata\\last_run.log for a bug report: every shader as it compiles, the",
                                           "frame times and the memory. Turn it on, play until the problem shows, then send the log."),
                    ("fullscreen", "vsync", "fps_counter", "max_fps")),
                   ("living_world", "off", ("Living world (on / off): pedestrians, traffic and AI skaters in the open-world maps. How many of each follows",
                                            "Start > Free Play > X Settings (traffic / pedestrians / AI skaters)."),
                    ("world_dmos", "exposure_ev", "verbose_log"))]


# Keys of older builds' config.ini that have no switch any more: every game goes online when the player picks something online.
# road_camera is a config.ini-only setting (user, 2026-12-12: "expose it as a option only in the config ini"): no switch here.
HIDDEN_KEYS = {"online", "road_camera"}

# Names for keys whose comment does not start with one ("Frame-rate cap (frames per second). 0 = ..."): else the key as words.
TITLES = {"max_fps": "Frame-rate cap", "fps_counter": "FPS counter", "exposure_ev": "Brightness", "ps3_files": "PS3 game files",
          "skate_barrier_break": "S.K.A.T.E. barrier break", "skate_out_of_bounds": "Skate out of bounds",
          "no_invisible_walls": "No invisible walls", "no_board_magnetism": "No board magnetism",
          "online_free_roam": "Online free roam"}


def _without_title(text: str, title: str) -> str:
    """'Frame-rate cap (frames per second). 0 = uncapped.' under the name 'Frame-rate cap' -> '0 = uncapped.'"""
    if not text.casefold().startswith(title.casefold()):
        return text
    rest = re.sub(r"^\s*\([^)]{0,40}\)", "", text[len(title):]).lstrip(" .:,;")
    return rest or text


def _title_and_text(setting: Setting) -> tuple[str, str]:
    """'Online speed (on / off): the game runs ...' -> ('Online speed', 'The game runs ...')."""
    d = setting.description
    m = re.match(r"^((?:[^:(.]|\.(?=\S)){2,48}?)\s*(?:\([^)]{0,40}\))?\s*:\s+(.*)$", d)
    title, text = (m.group(1).strip(), m.group(2).strip()) if m else (TITLES.get(setting.key, setting.label), d)
    text = _without_title(text, title)
    return title, text[:1].upper() + text[1:]


def _set_value(bar, value: int) -> None:
    try:
        bar.setValue(value)
    except RuntimeError:  # the panel was closed in the meantime
        pass


def _shown(setting: Setting) -> bool:
    """Not the keys that have no switch any more, nor the [mods] switches (the Mods page's built-in cards)."""
    return setting.key not in HIDDEN_KEYS and not (setting.section.lower() == "mods" and setting.kind == "switch")


def _number(value: float, decimals: int) -> str:
    """0.50 -> '0.5', 1.00 -> '1' (as the game writes its numbers)."""
    text = f"{value:.{decimals}f}"
    return text.rstrip("0").rstrip(".") if "." in text else text


class GameSettingsPanel(QWidget):
    def __init__(self, parent: QWidget | None = None, developer: bool = False):
        super().__init__(parent)
        self.settings: GameSettings | None = None
        self.path: Path | None = None
        self.developer = developer  # True: only the [dev] testing settings (Settings > Developer); False: all the others
        self.search = ""  # ==== settings search ==== the Settings page's query, applied again to each rebuild
        outer = QVBoxLayout(self)
        outer.setContentsMargins(0, 0, 0, 0)
        outer.setSpacing(10)
        header = QHBoxLayout()
        header.setSpacing(12)
        self.note = QLabel()
        self.note.setObjectName("gameSettingsNote")
        self.note.setWordWrap(True)
        self.note.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        header.addWidget(self.note, 1)
        self.setup_button = QPushButton("Game files and setup...")
        self.setup_button.setObjectName("gameFilesButton")
        self.setup_button.setToolTip("Pick the Skate 3 / Skate 2 disc images, Title Update 3 and DLC, and set your online name.")
        self.setup_button.clicked.connect(self.open_setup)
        self.setup_button.setVisible(not developer)
        header.addWidget(self.setup_button, 0, Qt.AlignRight | Qt.AlignVCenter)
        outer.addLayout(header)
        self.scroll = QScrollArea()
        self.scroll.setObjectName("settingsScroll")
        self.scroll.setWidgetResizable(True)
        self.scroll.setFrameShape(QScrollArea.NoFrame)
        outer.addWidget(self.scroll, 1)
        self.watcher = QFileSystemWatcher(self)
        self._reload_timer = QTimer(self)  # the panel's own: it goes with the panel (no reload of a closed one)
        self._reload_timer.setSingleShot(True)
        self._reload_timer.setInterval(150)
        self._reload_timer.timeout.connect(self._reload_if_changed)
        self.watcher.fileChanged.connect(lambda _: self._reload_timer.start())
        self._own_write = False

    def open_setup(self) -> None:
        """The Game files and setup window for this config.ini's game folder; the panel reloads when it closes."""
        if self.path is None:
            return
        from backend.game_files import GameFileError
        from gui.first_launch import FirstLaunchDialog
        window = self.window()
        services = getattr(window, "services", None)
        if services is None:
            return
        try:
            FirstLaunchDialog(services, self.path.parent.parent if self.path.parent.name.lower() == "gamedata" else self.path.parent,
                              self).exec_()
        except GameFileError as exc:
            self.note.setText(str(exc))
            return
        self._reload()

    def set_file(self, path: Path | None) -> None:
        path = Path(path) if path else None
        if path == self.path and self.settings is not None:
            return
        if self.watcher.files():
            self.watcher.removePaths(self.watcher.files())
        self.path = path
        self._reload()

    def _reload(self) -> None:
        self.settings = None
        if self.path is not None and self.path.is_file():
            try:
                self.settings = GameSettings(self.path).load()
                self._add_missing_dev_keys()
                self.watcher.addPath(str(self.path))
            except OSError as exc:
                self.note.setText(f"Cannot read {self.path}: {exc}")
        self._build()

    def _add_missing_dev_keys(self) -> None:
        """An older config.ini: the [dev] keys this build added (DEV_KEYS_ADDED), under their [dev] neighbour, and the game's own
        (GAME_KEYS_ADDED), under a neighbour above the first section; saved at once."""
        if self.settings is None:
            return
        added = False
        for key, value, comment, anchors in DEV_KEYS_ADDED:
            if self.settings.find("dev", key) is not None:
                continue
            for anchor in anchors:
                if self.settings.find("dev", anchor) is not None and self.settings.add_after(anchor, key, value, comment):
                    added = True
                    break
        top = self.settings.sections[0].name  # (the file's keys above its first [section])
        for key, value, comment, anchors in GAME_KEYS_ADDED:
            if any(s.key == key for section in self.settings.sections for s in section.settings):
                continue  # (anywhere in the file: never a second line of it)
            for anchor in anchors:
                if self.settings.find(top, anchor) is not None and self.settings.add_after(anchor, key, value, comment):
                    added = True
                    break
        if added:
            try:
                self._own_write = True
                self.settings.save()
            except OSError as exc:
                self._own_write = False
                self.note.setText(f"Cannot write {self.path}: {exc}")

    def _reload_if_changed(self) -> None:
        if self._own_write:
            self._own_write = False
            if self.path and str(self.path) not in self.watcher.files() and self.path.is_file():
                self.watcher.addPath(str(self.path))  # replaced on save: watch the new file
            return
        self._reload()

    def _sections(self) -> list:
        """The sections this panel shows, each with the settings it shows."""
        if self.settings is None:
            return []
        shown = []
        for section in self.settings.sections:
            if section.developer != self.developer:
                continue
            settings = [s for s in section.settings if _shown(s)]
            if settings:
                shown.append((section, settings))
        return shown

    def _build(self) -> None:
        scrolled = self.scroll.verticalScrollBar().value()
        body = QWidget()
        body.setObjectName("settingsBody")
        layout = QVBoxLayout(body)
        layout.setContentsMargins(0, 0, 10, 8)
        layout.setSpacing(8)
        if self.settings is None:
            self.note.setText("Choose the game in Settings > Launch first: its settings are the config.ini beside skate 3.exe."
                              if self.path is None else f"No config.ini at {self.path} yet: start the game once to make it.")
        else:
            self.note.setText("Testing settings: they can change or go away between builds." if self.developer else
                              "Changes are saved as you make them. The game reads them when it starts.")
            self.note.setToolTip(str(self.path))
            for number, (section, settings) in enumerate(self._sections()):
                if number:
                    layout.addSpacing(10)
                layout.addWidget(section_title(section.title))
                if section.description and section.name and not section.developer:
                    intro = QLabel(_without_title(section.description, section.title))
                    intro.setObjectName("settingDescription")
                    intro.setWordWrap(True)
                    layout.addWidget(intro)
                card = SettingsCard()
                for setting in settings:
                    title, text = _title_and_text(setting)
                    editor = self._editor(setting)
                    card.add_row(setting_row(title, text, editor, below=setting.kind == "text", tooltip=setting.key))
                layout.addWidget(card)
            # ==== CE billboards ==== custom art PNGs in gamedata/ (the game loads them at startup, falling back to the built-in
            # pictures). Not config.ini keys: files the launcher copies into gamedata/ beside config.ini.
            if not self.developer and self.path is not None:
                layout.addSpacing(10)
                layout.addWidget(section_title("Billboards"))
                card = SettingsCard()
                gamedata = self.path.parent
                for label, fname, hint in (("Wide billboard", "ce_billboard_wide.png", "Shown on wide ad billboards (2:1)"),
                                            ("Tall billboard", "ce_billboard_tall.png", "Shown on tall ad billboards (1:2)")):
                    row = QWidget()
                    line = QHBoxLayout(row)
                    line.setContentsMargins(0, 0, 0, 0)
                    current = gamedata / fname
                    status = QLabel("Custom art set" if current.is_file() else "Built-in art")
                    status.setObjectName("settingDescription")
                    line.addWidget(status, 1)
                    pick = QPushButton("Pick PNG...")
                    pick.clicked.connect(lambda _=False, f=fname, s=status: self._pick_billboard(f, s))
                    line.addWidget(pick)
                    if current.is_file():
                        clear = QPushButton("Clear")
                        clear.clicked.connect(lambda _=False, f=fname, s=status: self._clear_billboard(f, s))
                        line.addWidget(clear)
                    card.add_row(setting_row(label, hint, row, below=False, tooltip=fname))
                layout.addWidget(card)
        self.setup_button.setVisible(not self.developer and self.path is not None)
        layout.addStretch(1)
        self.scroll.setWidget(body)
        if self.search:
            filter_setting_rows(body, self.search)
        bar = self.scroll.verticalScrollBar()
        QTimer.singleShot(0, lambda: _set_value(bar, scrolled))  # a reload keeps the place (once the new body is laid out)

    def _editor(self, s: Setting) -> QWidget:
        if s.kind == "switch":
            w = ToggleSwitch(s.value.lower() == "on")
            w.setObjectName(f"switch_{s.key}")
            w.toggled.connect(lambda on, s=s: self._write(s, "on" if on else "off"))
            return w
        if s.kind == "choice":
            w = QComboBox()
            w.addItems(s.choices)
            w.setCurrentIndex(max(0, w.findText(s.value)))
            w.setMinimumWidth(160)
            w.currentTextChanged.connect(lambda t, s=s: self._write(s, t))
            return w
        if s.kind == "number":
            negative = s.value.startswith("-")
            lo = s.minimum if s.minimum is not None else (-1000000.0 if negative else 0.0)
            hi = s.maximum if s.maximum is not None else 1000000.0
            if s.decimals:
                w = QDoubleSpinBox()
                w.setDecimals(s.decimals)
                w.setSingleStep(0.25 if s.decimals >= 2 else 0.1)
            else:
                w = QSpinBox()
                lo, hi = int(lo), int(hi)
            w.setRange(lo, hi)
            w.setValue(float(s.value) if s.decimals else int(float(s.value)))
            w.setMinimumWidth(110)
            w.setKeyboardTracking(False)
            if s.decimals:
                w.valueChanged.connect(lambda v, s=s: self._write(s, _number(v, s.decimals)))
            else:
                w.valueChanged.connect(lambda v, s=s: self._write(s, str(v)))
            return w
        w = QLineEdit(s.value)
        w.setPlaceholderText("Empty")
        w.editingFinished.connect(lambda w=w, s=s: self._write(s, w.text().strip()))
        row = QWidget()
        row.setMaximumWidth(760)
        line = QHBoxLayout(row)
        line.setContentsMargins(0, 0, 0, 0)
        line.setSpacing(6)
        line.addWidget(w, 1)
        for text, kind, file_filter in PATH_PICKERS.get(s.key, []):
            button = QPushButton(text)
            button.setObjectName(f"pick_{s.key}_{kind}")
            button.clicked.connect(lambda _=False, w=w, s=s, kind=kind, file_filter=file_filter: self._pick(w, s, kind, file_filter))
            line.addWidget(button)
        return row

    def _pick(self, edit: QLineEdit, setting: Setting, kind: str, file_filter: str) -> None:
        start = edit.text().strip() or str(self.path.parent if self.path else Path.home())
        if kind == "folder":
            chosen = QFileDialog.getExistingDirectory(self, setting.key, start)
        else:
            chosen, _ = QFileDialog.getOpenFileName(self, setting.key, start, file_filter)
        if chosen:
            chosen = str(Path(chosen))
            edit.setText(chosen)
            self._write(setting, chosen)

    def _pick_billboard(self, fname: str, status: QLabel) -> None:
        """Copy a custom billboard PNG into gamedata/ (the game loads it at startup, falling back to the built-in art)."""
        if self.path is None:
            return
        start = str(self.path.parent)
        chosen, _ = QFileDialog.getOpenFileName(self, f"Pick the {fname} art", start, "PNG images (*.png);;All files (*)")
        if not chosen:
            return
        try:
            shutil.copy2(chosen, self.path.parent / fname)
            status.setText("Custom art set")
            self._build()
        except OSError as exc:
            status.setText(f"Copy failed: {exc}")

    def _clear_billboard(self, fname: str, status: QLabel) -> None:
        """Remove the custom billboard PNG from gamedata/ (the game falls back to the built-in art)."""
        if self.path is None:
            return
        try:
            (self.path.parent / fname).unlink(missing_ok=True)
            status.setText("Built-in art")
            self._build()
        except OSError as exc:
            status.setText(f"Clear failed: {exc}")

    def _write(self, setting: Setting, value: str) -> None:
        if self.settings is None or setting.value == value:
            return
        try:
            # the file as it is now: the other panel (Game / Developer), the Mods page or the game may have changed it since
            fresh = GameSettings(self.settings.path).load()
            fresh.set(setting.section, setting.key, value)
            setting.value = value
            self.settings = fresh
            self._own_write = True
            fresh.save()
            self.note.setText(f"Saved {_title_and_text(setting)[0]}: {value or 'empty'}. The game reads it when it starts.")
        except OSError as exc:
            self._own_write = False
            self.note.setText(f"Could not save {self.path}: {exc}")
