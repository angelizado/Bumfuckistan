"""The "Set up Skate 3 Community Edition" window: pick the game files the game needs (backend/game_files.py) and set the few
settings most players want (online name, Discord status, online speed). Opens on the first start, whenever Skate 3's disc image
or Title Update 3 is missing, and from Settings > Game > "Game files and setup...".
"""
from __future__ import annotations

from pathlib import Path

from PyQt5.QtCore import Qt
from PyQt5.QtGui import QFontMetrics
from PyQt5.QtWidgets import (QCheckBox, QDialog, QFileDialog, QGridLayout, QGroupBox, QHBoxLayout, QLabel, QLineEdit,
                             QPushButton, QSizePolicy, QVBoxLayout, QWidget)

from backend.game_files import GameFileError, GameFiles, find_setting, set_option, valid_online_name
from backend.game_settings import GameSettings
from backend.services import Services

# action -> (dialog title, kind, file filter): how each pick opens the file chooser
CHOOSERS: dict[str, tuple[str, str, str]] = {
    "skate3_iso": ("Choose your Skate 3 disc image", "file", "Disc image (*.iso);;All files (*)"),
    "skate3_tu": ("Choose Title Update 3 (TU_12K2276_000000C000000.00000000000O3 or default.xexp)", "file", "All files (*)"),
    "skate3_dlc": ("Choose Skate 3 DLC packages", "files", "All files (*)"),
    "skate2_iso": ("Choose your Skate 2 disc image", "file", "Disc image (*.iso);;All files (*)"),
    "skate2_folder": ("Choose the folder holding Skate 2's data folder", "folder", ""),
    "skate2_dlc": ("Choose Skate 2 DLC packages", "files", "All files (*)"),
    "skate1_iso": ("Choose your Skate 1 disc image", "file", "Disc image (*.iso);;All files (*)"),
    "skate1_folder": ("Choose the folder holding Skate 1's data folder", "folder", ""),
    "skate_it_iso": ("Choose your decrypted Skate It disc image", "file", "Disc image (*.iso);;All files (*)"),
    "skate_it_folder": ("Choose the folder Dolphin's Extract Entire Disc wrote for Skate It", "folder", ""),
}
STATUS_TEXT = {"ok": "Found", "missing": "Missing", "optional": "Optional", "soon": "Coming soon"}
STATUS_COLOUR = {"ok": "#73d895", "missing": "#f08b65", "optional": "#a9b1b6", "soon": "#70787e"}
EXTRA_STYLE = """
QDialog { background: #101315; color: #f4f5f6; font-family: "Segoe UI"; font-size: 10pt; }
QDialog QLabel { color: #f4f5f6; background: transparent; }
QDialog QLabel#firstLaunchTitle { color: #ff7400; font-size: 18pt; font-weight: 800; }
QDialog QLabel#firstLaunchHint { color: #a9b1b6; }
QDialog QLabel#firstLaunchError { color: #f08b65; }
QDialog QGroupBox { border: 1px solid #343e43; border-radius: 8px; margin-top: 14px; padding: 12px; font-weight: 700; }
QDialog QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; color: #ff7400; }
QDialog QLineEdit { color: #f4f5f6; background: #181d1f; border: 1px solid #343e43; border-radius: 6px; padding: 6px 10px; }
QDialog QLineEdit:disabled { color: #70787e; }
QDialog QCheckBox { color: #f4f5f6; spacing: 8px; }
QDialog QCheckBox:disabled { color: #70787e; }
"""


class FirstLaunchDialog(QDialog):
    """Modal setup window for one game folder (the folder holding `skate 3.exe`)."""

    def __init__(self, services: Services, game_dir: Path, parent: QWidget | None = None):
        super().__init__(parent)
        self.services = services
        self.files = GameFiles(game_dir)
        self.setObjectName("firstLaunchDialog")
        self.setWindowTitle("Set up Skate 3 Community Edition")
        self.setModal(True)
        self.resize(840, 860)
        stylesheet = services.paths.resources / "assets" / "styles" / "wizard.qss"
        self.setStyleSheet((stylesheet.read_text(encoding="utf-8") if stylesheet.exists() else "") + EXTRA_STYLE)
        outer = QVBoxLayout(self)
        outer.setContentsMargins(22, 18, 22, 18)
        outer.setSpacing(10)
        title = QLabel("Set up Skate 3 Community Edition")
        title.setObjectName("firstLaunchTitle")
        outer.addWidget(title)
        hint = QLabel("Pick the game files once; the game reads your disc images where they are and links the other files into "
                      "its gamedata folder. Everything here can be changed later in Settings > Game.")
        hint.setObjectName("firstLaunchHint")
        hint.setWordWrap(True)
        outer.addWidget(hint)
        self.games_box = QGroupBox("Your games")
        self.games_grid = QGridLayout(self.games_box)
        self.games_grid.setColumnStretch(0, 1)
        self.games_grid.setContentsMargins(14, 16, 14, 12)
        self.games_grid.setHorizontalSpacing(12)
        self.games_grid.setVerticalSpacing(8)
        outer.addWidget(self.games_box, 1)  # every game's rows show (no scrolling: a few rows, the window fits them)
        self.message = QLabel("")
        self.message.setObjectName("firstLaunchHint")
        self.message.setWordWrap(True)
        outer.addWidget(self.message)
        settings_box = self._settings_box()
        settings_box.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Maximum)  # the games list takes the spare height
        outer.addWidget(settings_box)
        self.error = QLabel("")
        self.error.setObjectName("firstLaunchError")
        self.error.setWordWrap(True)
        outer.addWidget(self.error)
        buttons = QHBoxLayout()
        buttons.addStretch(1)
        self.later_button = QPushButton("Later")
        self.later_button.setObjectName("wizardSecondaryButton")
        self.later_button.clicked.connect(self.reject)
        self.done_button = QPushButton("Done")
        self.done_button.setObjectName("wizardPrimaryButton")
        self.done_button.setDefault(True)
        self.done_button.clicked.connect(self.finish)
        buttons.addWidget(self.later_button)
        buttons.addWidget(self.done_button)
        outer.addLayout(buttons)
        self.refresh_rows()
        self._load_settings()

    # -- the games --
    def refresh_rows(self) -> None:
        while self.games_grid.count():
            item = self.games_grid.takeAt(0)
            if item.widget() is not None:
                item.widget().deleteLater()
        # each item: its name over its detail (the wide column), the status, the pick buttons at their own width
        for row, item in enumerate(self.files.items()):
            text_box = QWidget()
            text_lines = QVBoxLayout(text_box)
            text_lines.setContentsMargins(0, 0, 0, 0)
            text_lines.setSpacing(1)
            name = QLabel(f"{item.game}: {item.label}")
            name.setObjectName("firstLaunchRowName")
            name.setStyleSheet("font-weight: 700;")
            # one line: a long path is shortened in the middle, the whole text on hover
            detail = QLabel()
            detail.setObjectName("firstLaunchHint")
            detail.setText(QFontMetrics(detail.font()).elidedText(item.detail, Qt.ElideMiddle, 430))
            detail.setToolTip(item.detail)
            detail.setTextInteractionFlags(Qt.TextSelectableByMouse)
            text_lines.addWidget(name)
            text_lines.addWidget(detail)
            status = QLabel(STATUS_TEXT[item.status])
            status.setStyleSheet(f"color: {STATUS_COLOUR[item.status]}; font-weight: 700;")
            self.games_grid.addWidget(text_box, row, 0)
            self.games_grid.addWidget(status, row, 1, Qt.AlignVCenter)
            holder = QWidget()
            line = QHBoxLayout(holder)
            line.setContentsMargins(0, 0, 0, 0)
            line.addStretch(1)
            for text, action in item.picks:  # none for a game that is coming ("Coming soon" is its status)
                button = QPushButton(text)
                button.setObjectName("wizardSecondaryButton")
                button.setProperty("action", action)
                button.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
                button.setMinimumWidth(96)
                button.clicked.connect(lambda _=False, action=action: self.choose(action))
                line.addWidget(button)
            self.games_grid.addWidget(holder, row, 2, Qt.AlignVCenter)

    def choose(self, action: str) -> None:
        title, kind, file_filter = CHOOSERS[action]
        start = str(self.files.data)
        if kind == "folder":
            chosen = [QFileDialog.getExistingDirectory(self, title, start)]
        elif kind == "files":
            chosen = QFileDialog.getOpenFileNames(self, title, start, file_filter)[0]
        else:
            chosen = [QFileDialog.getOpenFileName(self, title, start, file_filter)[0]]
        chosen = [Path(p) for p in chosen if p]
        if chosen:
            self.apply_pick(action, chosen)

    def apply_pick(self, action: str, paths: list[Path]) -> None:
        """Do a pick and show what happened (a rejected file says why)."""
        try:
            result = self.files.pick(action, paths)
        except (GameFileError, OSError) as exc:
            self.message.setText("")
            self.error.setText(str(exc))
            return
        self.error.setText("")
        text = result.message
        if result.skipped:
            text += " Skipped: " + "; ".join(f"{p.name} ({why})" for p, why in result.skipped)
        self.message.setText(text)
        self.refresh_rows()
        if action in ("skate2_iso", "skate2_folder", "skate1_iso", "skate1_folder", "skate_it_iso", "skate_it_folder"):
            # skate2_data / skate1_data / skate_it_data was written to config.ini: read it again (Done writes this copy back), keeping what was typed here
            typed = (self.name_edit.text(), self.discord_check.isChecked(), self.speed_check.isChecked())
            self._load_settings()
            self.name_edit.setText(typed[0]); self.discord_check.setChecked(typed[1]); self.speed_check.setChecked(typed[2])

    # -- the settings --
    def _settings_box(self) -> QGroupBox:
        box = QGroupBox("Settings")
        grid = QGridLayout(box)
        grid.setColumnStretch(1, 1)
        self.name_edit = QLineEdit()
        self.name_edit.setObjectName("onlineNameEdit")
        self.name_edit.setMaxLength(32)
        self.name_edit.setPlaceholderText("Skater")
        self.discord_check = QCheckBox("Show what I am playing on Discord")
        self.discord_check.setObjectName("discordCheck")
        self.speed_check = QCheckBox("Online speed (the game runs a little faster, as online play does)")
        self.speed_check.setObjectName("onlineSpeedCheck")
        self.settings_note = QLabel("")
        self.settings_note.setObjectName("firstLaunchHint")
        self.settings_note.setWordWrap(True)
        grid.addWidget(QLabel("Online name"), 0, 0)
        grid.addWidget(self.name_edit, 0, 1)
        grid.addWidget(QLabel("Up to 16 letters, digits, spaces, - _ ' ; empty = Skater"), 1, 1)
        grid.addWidget(self.discord_check, 2, 0, 1, 2)
        grid.addWidget(self.speed_check, 3, 0, 1, 2)
        grid.addWidget(self.settings_note, 4, 0, 1, 2)
        return box

    def _load_settings(self) -> None:
        self.settings: GameSettings | None = None
        path = self.files.config
        if path.is_file():
            try:
                self.settings = GameSettings(path).load()
            except OSError:
                self.settings = None
        have = self.settings is not None
        for widget in (self.name_edit, self.discord_check, self.speed_check):
            widget.setEnabled(have)
        self.settings_note.setText("" if have else "Start the game once to make its settings file.")
        if self.settings is None:
            return
        name = find_setting(self.settings, "online_name")
        self.name_edit.setText(name.value if name else "")
        self.name_edit.setEnabled(name is not None)
        for check, key in ((self.discord_check, "discord_status"), (self.speed_check, "online_speed")):
            setting = find_setting(self.settings, key)
            check.setEnabled(setting is not None)
            check.setChecked(bool(setting) and setting.value.lower() == "on")

    def save_settings(self) -> bool:
        """Write the three settings to config.ini; False (nothing saved) when the online name is not allowed."""
        if self.settings is None:
            return True
        name = self.name_edit.text().strip()
        if not valid_online_name(name):
            self.error.setText("The online name can have up to 16 letters, digits, spaces, - _ and '.")
            return False
        if self.name_edit.isEnabled():
            set_option(self.settings, "online_name", name)
        for check, key in ((self.discord_check, "discord_status"), (self.speed_check, "online_speed")):
            if check.isEnabled():
                set_option(self.settings, key, "on" if check.isChecked() else "off")
        try:
            self.settings.save()
        except OSError as exc:
            self.error.setText(f"Could not save {self.settings.path}: {exc}")
            return False
        return True

    def finish(self) -> None:
        """Done: save the settings, remember the setup was seen, close."""
        if not self.save_settings():
            return
        self.services.settings.set("first_launch_done", True)
        self.accept()


def needs_first_launch(services: Services) -> Path | None:
    """The game folder to set up when the window should open now (a game with a gamedata folder, setup not done or Skate 3's
    disc image / Title Update 3 missing), else None."""
    executable = services.settings.load()["game"]["executable"]
    if not executable:
        return None
    game_dir = Path(executable).parent
    try:
        files = GameFiles(game_dir)
    except GameFileError:
        return None
    return game_dir if not services.settings.load().get("first_launch_done") or not files.skate3_ready() else None
