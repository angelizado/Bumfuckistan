from __future__ import annotations

from pathlib import Path

import html

from PyQt5.QtCore import QByteArray, QDir, QEasingCurve, QEvent, QFileSystemWatcher, QObject, QPropertyAnimation, QRunnable, QSize, QThreadPool, QTimer, Qt, QUrl, pyqtSignal
from PyQt5.QtGui import QCloseEvent, QDesktopServices, QIcon, QMouseEvent, QPixmap, QResizeEvent
from PyQt5.QtWidgets import (QApplication, QButtonGroup, QFileDialog, QHBoxLayout, QInputDialog, QLabel, QLineEdit, QListView,
                             QListWidgetItem, QMainWindow, QMessageBox, QPushButton, QSizePolicy, QStyle, QVBoxLayout, QWidget)

from backend import cosmetics
from backend.cosmetics import COSMETICS_TYPE
from backend.replay_fx import REPLAY_FX_TYPE, summary_of as replay_fx_summary
from backend.tas import TAS_TYPE
from backend.weather import WEATHER_TYPE, weather_folder
from backend.christmas import CHRISTMAS_TYPE, christmas_folder
from backend.challenges import CHALLENGES_TYPE
from backend.tricks import TRICKS_TYPE
from backend.plugins import PLUGIN_TYPE
from backend.errors import ConfirmationRequired, LauncherError, ValidationError
from backend.play_time import PlayTime, format_duration, format_last_played
from backend.services import Services
from generated.mainui import Ui_MainWindowForm
from . import ui_scale
from .controllers_page import ControllersPage, input_configs_for
from .cosmetic_builder_page import CosmeticBuilderPage
from .export_assets_page import ExportAssetsPage
from .cfss_importer_page import CfssImporterPage
from .saved_skaters_page import SavedSkatersPage
from .reel_page import ReelPage
from .game_settings_panel import GameSettingsPanel
from backend.game_settings import GameSettings, config_for, mod_flag, set_mod_flag
from .mod_cards import (CARD_MIN_WIDTH, LIST_HEIGHT, ROLE_BADGE, ROLE_GROUP, ROLE_PICTURE, ROLE_SUBTITLE, ROLE_SUMMARY, TEXT_HEIGHT, ModCardDelegate,
                        badge_for, picture_for, tile)
from .titlebar import TitleBar
from .tray import TrayController
from .widgets import SettingsCard, ToggleSwitch, section_title, setting_row

MOD_FILTERS = ("all", "enabled", "builtin", "installed")  # the Mods page's All / Enabled / Built in / Installed buttons
# ==== support ==== the launch page's orange Support us button (user, 2026-12-09) opens this in the browser
SUPPORT_URL = "https://ko-fi.com/skate3community"
# ==== mods list ==== [mods] switches the game's own Mods list does not show (modding/src/builtin_mods.cpp), so no card here either:
# Clean Replays still runs but is unlisted (user, 2026-12-08); Regular Board Catch and Skater Trail were taken out (the game drops
# their keys at its next start, playtest_config::retired_mod_keys; a config.ini read before that still has them).
UNLISTED_BUILTIN_MODS = {"clean_replays", "regular_board_catch", "skater_trail"}
# the game's mods that draw nothing without a pack: [mods] key -> (the pack's mod type, the game's folder for it, its name)
PACK_MODS = {"weather": (WEATHER_TYPE, weather_folder, "Weather Pack"), "christmas": (CHRISTMAS_TYPE, christmas_folder, "Christmas Pack")}
# ==== mods list ==== HUD Options: the game lists HUD Colours, HUD Style and Movable HUD as one card whose page opens each (user,
# 2026-12-08 / 09); so does this page (user, 2026-12-09: "Group them"): one card with an arrow, its details a switch for each.
HUD_OPTIONS_ID = "builtin-group:hud_options"
HUD_OPTIONS_MODS = ("hud_colours", "hud_style", "movable_hud")
HUD_OPTIONS_SUMMARY = ("HUD Colours, HUD Style and Movable HUD: recolour the HUD and the menus, Skate 3's, 2's or 1's HUD, move and size "
                       "every part of the HUD.")
# ==== PB Leaderboard ==== a built-in mod's own switches (its page in the game, Game Settings > Mods > <mod>) on its card's details too
# (user, 2026-12-11: "where is the toggle to turn on and off auto demo pbs"): config key -> (mod id, [(storage key, name, line)]). The
# game reads them from the mod's storage at each run (viewer/examples/pb_book.hpp pb::setting); both start on.
MOD_PAGE_SWITCHES = {"pb_leaderboard": ("pb-leaderboard", (
    ("ghost", "PB Ghost", "Your best run with a demo skates beside you, see-through and wearing that run's skater, in Party Play and on "
                          "your online turns (only you see it)."),
    ("auto_demo", "Auto Save PB Demos", "A new PB saves its run as a demo in the demos' PBs folder (Replay Editor > Load Demo > PBs folder)."),
))}


class WorkerSignals(QObject):
    result = pyqtSignal(object)
    error = pyqtSignal(object)


class Worker(QRunnable):
    def __init__(self, function: object):
        super().__init__(); self.function = function; self.signals = WorkerSignals()

    def run(self) -> None:
        try: self.signals.result.emit(self.function())
        except Exception as exc: self.signals.error.emit(exc)


class MainWindow(QMainWindow):
    game_exited = pyqtSignal(int)
    EDGE = 7
    SETTINGS_PAGE, CONTROLLERS_PAGE = 3, 4  # main.ui's pages: home, mods, profiles, settings, controllers

    def __init__(self, services: Services):
        super().__init__()
        self.services = services; self.selected_mod = ""; self.force_exit = False; self.details_animation = None
        self.pool = QThreadPool.globalInstance(); self.last_verification = None
        self.discord = None  # ==== discord ==== the launcher's Discord status (start_discord_status: main.py, never the tests)
        self.setWindowFlags(Qt.FramelessWindowHint | Qt.Window)
        self.setAttribute(Qt.WA_TranslucentBackground, True)
        self.setWindowTitle("Skate 3 Community Edition")
        self.setWindowIcon(QIcon(str(services.paths.resources / "assets" / "branding" / "logo_orange.png")))
        self.setMouseTracking(True); self.resize(1200, 750)
        self.content = QWidget(self)
        self.ui = Ui_MainWindowForm(); self.ui.setupUi(self.content)
        self.setCentralWidget(self.content)
        self.titlebar = TitleBar(self, services.paths.resources); layout = self.ui.titleHost.layout()
        if layout is None:
            from PyQt5.QtWidgets import QVBoxLayout
            layout = QVBoxLayout(self.ui.titleHost); layout.setContentsMargins(0, 0, 0, 0)
        layout.addWidget(self.titlebar)
        self._style()
        self._configure_home_layout()
        self.controllers = ControllersPage(); self.ui.controllersHostLayout.addWidget(self.controllers); self.controllers_override = None
        self.controllers.contents_changed.connect(lambda: self._fit_timer.start())  # other boxes (a keyboard's): fit again
        self._build_settings_tabs()
        self._add_cosmetic_builder()
        self._mod_view = "grid"; self._mod_filter = "all"; self._pictures = {}; self._configure_mods_page()
        # only the Controllers page scales itself to fit (gui/ui_scale.py); every other page and the sidebar stay full size
        self.ui_scale = 1.0; self._ui_needs = {}; self.scaler = ui_scale.WindowScaler(self.ui.controllersPage, self._base_qss)
        self._fit_timer = QTimer(self); self._fit_timer.setSingleShot(True); self._fit_timer.setInterval(40); self._fit_timer.timeout.connect(self._fit_ui_scale)
        # the user's own screenshot (2026-11-28); cut to fit from a little above the middle, so the skater's head stays in
        self.ui.heroImage.set_source(str(services.paths.resources / "assets" / "images" / "community_header.png"), focus=(0.5, 0.3))
        self._connect(); self.clear_mod_details(); self.tray = TrayController(self, self.launch_game, services.paths.resources)
        self.watcher = QFileSystemWatcher([str(services.paths.data), str(services.paths.profiles), str(services.paths.mods)], self)
        self._refresh_timer = QTimer(self); self._refresh_timer.setSingleShot(True); self._refresh_timer.setInterval(100); self._refresh_timer.timeout.connect(self.refresh)
        self.watcher.directoryChanged.connect(lambda _: self._refresh_timer.start())  # the window's own timer: none left once it closes
        self.game_exited.connect(self._on_game_exit)
        self._restore_geometry(); self.refresh(); QTimer.singleShot(0, self.verify_async)

    def _configure_home_layout(self) -> None:
        self.ui.brandLabel.setPixmap(QPixmap(str(self.services.paths.resources / "assets" / "branding" / "logo_orange.png")).scaled(116, 116, Qt.KeepAspectRatio, Qt.SmoothTransformation))
        self.ui.brandLabel.setFixedHeight(116)
        self.ui.editionLabel.setText("COMMUNITY EDITION")
        self.ui.sideLayout.setContentsMargins(14, 40, 14, 18)  # the sidebar runs from the window's top (the title strip is beside it)
        self._drag_widgets = (self.ui.sidebar, self.ui.brandLabel, self.ui.editionLabel)
        for widget in self._drag_widgets: widget.installEventFilter(self)
        self.ui.sideLayout.setSpacing(6)
        self.ui.sideLayout.itemAt(2).spacerItem().changeSize(20, 108, QSizePolicy.Minimum, QSizePolicy.Fixed)
        for widget in (self.ui.statusLabel, self.ui.profileStatusLabel):
            widget.hide()
        self.ui.homeLayout.setContentsMargins(32, 13, 32, 28)
        self.ui.heroLayout.setContentsMargins(28, 12, 12, 12)
        self.ui.heroLayout.setStretch(0, 1)
        self.ui.heroLayout.setStretch(1, 1)
        self.ui.heroCopy.setMinimumWidth(0)
        self.ui.heroCopy.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.heroImage.setMinimumWidth(0)
        self.ui.heroImage.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Expanding)
        self.ui.verificationLabel.setMinimumWidth(0)
        self.ui.verificationLabel.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.verificationLabel.setTextFormat(Qt.PlainText)
        # four cards of one width under the header (Play Time added 2026-11-29); the game's path is one line cut short in the middle
        # (the whole path in its tooltip) instead of widening or lengthening its card
        for i in range(self.ui.summaryLayout.count()): self.ui.summaryLayout.setStretch(i, 1)
        for frame in (self.ui.modsSummary, self.ui.profileSummary, self.ui.installSummary, self.ui.playTimeSummary):
            frame.setMinimumWidth(0); frame.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.exePathLabel.setTextFormat(Qt.PlainText); self.ui.exePathLabel.setWordWrap(False)
        self.ui.exePathLabel.setMinimumWidth(0); self.ui.exePathLabel.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.exePathLabel.installEventFilter(self)

    def _style(self) -> None:
        QDir.addSearchPath("assets", str(self.services.paths.resources / "assets"))
        qss = self.services.paths.resources / "assets" / "styles" / "main.qss"
        self._base_qss = qss.read_text(encoding="utf-8") if qss.exists() else ""
        if self._base_qss: self.setStyleSheet(self._base_qss)

    def _update_window_shape(self) -> None:
        """Rounded corners with a thin outline (main.qss MainWindowForm / sidebar), square and edge to edge when maximised
        (user, 2026-11-28: "round the corners"). The window is see-through outside the rounded content, so the corners are
        drawn smooth; the old window mask cut them with a jagged edge."""
        square = self.isMaximized() or self.isFullScreen()
        self.clearMask()
        if self.content.property("square") != square:
            self.content.setProperty("square", square)
            for w in (self.content, self.ui.sidebar):
                w.style().unpolish(w); w.style().polish(w); w.update()
        edge = 0 if square else 1  # room for the outline
        self.ui.rootLayout.setContentsMargins(edge, edge, edge, edge)
        self.titlebar.maximise.update()

    def begin_edge_resize(self, global_pos) -> bool:
        """A press within EDGE of the window's border (on the window or on the title strip / sidebar over it) resizes it."""
        if self.isMaximized() or not hasattr(self.windowHandle(), "startSystemResize"):
            return False
        pos = self.mapFromGlobal(global_pos); x, y, w, h = pos.x(), pos.y(), self.width(), self.height(); edges = Qt.Edges()
        if x <= self.EDGE: edges |= Qt.LeftEdge
        elif x >= w - self.EDGE: edges |= Qt.RightEdge
        if y <= self.EDGE: edges |= Qt.TopEdge
        elif y >= h - self.EDGE: edges |= Qt.BottomEdge
        return bool(edges) and bool(self.windowHandle().startSystemResize(edges))

    def _sidebar_drag(self, event: QEvent) -> bool:
        """The sidebar's empty space and logo move the window like the title strip (the strip is only above the page now)."""
        if event.type() == QEvent.MouseButtonDblClick and event.button() == Qt.LeftButton:
            self.titlebar.toggle_maximise(); return True
        if event.type() != QEvent.MouseButtonPress or event.button() != Qt.LeftButton:
            return False
        if self.begin_edge_resize(event.globalPos()):
            return True
        handle = self.windowHandle()
        return bool(handle is not None and hasattr(handle, "startSystemMove") and handle.startSystemMove())

    def _connect(self) -> None:
        self.nav = [(self.ui.homeButton, 0), (self.ui.modsButton, 1), (self.ui.profilesButton, 2), (self.ui.settingsButton, self.SETTINGS_PAGE), (self.ui.controllersButton, self.CONTROLLERS_PAGE),
                    (self.cosmetic_builder_button, self.COSMETIC_BUILDER_PAGE), (self.export_assets_button, self.EXPORT_ASSETS_PAGE),
                    (self.cfss_importer_button, self.CFSS_IMPORTER_PAGE), (self.saved_skaters_button, self.SAVED_SKATERS_PAGE),
                    (self.reel_button, self.REEL_PAGE)]
        for button, page in self.nav:
            button.setCheckable(True); button.clicked.connect(lambda _=False, i=page: self.navigate(i))
        self.ui.manageProfilesButton.clicked.connect(lambda: self.navigate(2)); self.ui.playButton.clicked.connect(self.launch_game)
        self.ui.supportButton.setCursor(Qt.PointingHandCursor); self.ui.supportButton.clicked.connect(lambda: QDesktopServices.openUrl(QUrl(SUPPORT_URL)))
        self.ui.changeExeButton.clicked.connect(self.choose_executable); self.browse_exe_button.clicked.connect(self.choose_executable); self.verify_exe_button.clicked.connect(self.verify)
        self.exe_edit.editingFinished.connect(self.save_launch_settings); self.args_edit.editingFinished.connect(self.save_launch_settings)
        self.ui.profileCombo.currentIndexChanged.connect(self.select_profile); self.ui.importModButton.clicked.connect(self.import_mod)
        self.ui.gridButton.clicked.connect(lambda: self.set_mod_view("grid")); self.ui.listButton.clicked.connect(lambda: self.set_mod_view("list"))
        self.open_logs_button.clicked.connect(lambda: QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.services.paths.logs))))
        self.ui.modSearch.textChanged.connect(self.refresh_mods); self.ui.modList.currentItemChanged.connect(self.show_mod)
        self.ui.modList.itemChanged.connect(self.mod_checkbox_changed)
        self.ui.toggleModButton.clicked.connect(self.toggle_mod); self.ui.removeModButton.clicked.connect(self.remove_mod)
        self.ui.closeDetailsButton.clicked.connect(self.close_mod_details)
        self.ui.createProfileButton.clicked.connect(self.create_profile); self.ui.renameProfileButton.clicked.connect(self.rename_profile); self.ui.duplicateProfileButton.clicked.connect(self.duplicate_profile); self.ui.deleteProfileButton.clicked.connect(self.delete_profile)
        self.ui.importProfileButton.clicked.connect(self.import_profile); self.ui.exportProfileButton.clicked.connect(self.export_profile)
        self.ui.profilesList.itemDoubleClicked.connect(lambda item: self.services.profiles.select(item.data(Qt.UserRole)) or self.refresh())
        self._install_queue: list[Path] = []
        self.drop_overlay = QLabel("Drop files here to install", self); self.drop_overlay.setObjectName("dropOverlay"); self.drop_overlay.setAlignment(Qt.AlignCenter); self.drop_overlay.hide()
        self.drop_overlay.setStyleSheet("#dropOverlay { background: rgba(12, 14, 15, 225); color: #f2f2f2; font-size: 24px; font-weight: 600;"
                                        " border: 2px dashed #e87722; border-radius: 12px; }")
        self.setAcceptDrops(True); self.navigate(0)

    def navigate(self, index: int) -> None:
        self.ui.pages.setCurrentIndex(index)
        for button, page in self.nav: button.setChecked(page == index)
        if index == self.CONTROLLERS_PAGE and hasattr(self, "_fit_timer"): self._fit_ui_scale()  # sized before its first frame

    # ==== Settings ==== (user, 2026-11-28: "clean up the settings"): Game = the game's config.ini (gui/game_settings_panel.py),
    # Launch = which skate 3.exe and how it starts, Developer = the mod-making tools and the [dev] testing settings
    def _build_settings_tabs(self) -> None:
        tabs = self.ui.settingsTabs
        self.game_settings = GameSettingsPanel(); tabs.addTab(self.game_settings, "Game")
        launch = QWidget(); layout = QVBoxLayout(launch); layout.setContentsMargins(0, 0, 10, 0); layout.setSpacing(8)
        self.exe_edit = QLineEdit(); self.exe_edit.setPlaceholderText("skate 3.exe")
        self.browse_exe_button = QPushButton("Browse..."); self.verify_exe_button = QPushButton("Verify")
        exe = QWidget(); exe.setMaximumWidth(760); row = QHBoxLayout(exe); row.setContentsMargins(0, 0, 0, 0); row.setSpacing(6)
        row.addWidget(self.exe_edit, 1); row.addWidget(self.browse_exe_button); row.addWidget(self.verify_exe_button)
        self.args_edit = QLineEdit(); self.args_edit.setPlaceholderText("None"); self.args_edit.setMaximumWidth(760)
        self.open_logs_button = QPushButton("Open folder")
        layout.addWidget(section_title("Game"))
        card = SettingsCard()
        card.add_row(setting_row("Game executable", "The Community Edition's skate 3.exe. Verify checks that it is a build this launcher supports.", exe, below=True))
        card.add_row(setting_row("Launch options", "Extra command-line options for the game. Most players leave this empty.", self.args_edit, below=True))
        layout.addWidget(card); layout.addSpacing(10)
        layout.addWidget(section_title("Launcher"))
        card = SettingsCard(); card.add_row(setting_row("Logs", "The launcher's log files, for bug reports.", self.open_logs_button))
        self._add_update_rows(card)
        layout.addWidget(card); layout.addStretch(1)
        tabs.addTab(launch, "Launch"); tabs.setCurrentIndex(0)

    # ==== updates ==== (user, 2026-12-07: "checks for updates on launch and then asks the user to download the new version",
    # "make auto updating disablable and all test builds have that off", "keep the last build for rollback"; backend/updater.py)
    def _add_update_rows(self, card: SettingsCard) -> None:
        from backend.updater import Updater
        self.updater = Updater.for_services(self.services); self._pending_update = None
        self.auto_update_box = ToggleSwitch(bool(self.services.settings.load()["updates"].get("check_on_launch", True)))
        self.auto_update_box.toggled.connect(lambda on: self.services.settings.set("updates.check_on_launch", bool(on)))
        card.add_row(setting_row("Automatic updates", "Check GitHub for a new build when the launcher starts, and ask before installing it.",
                                 self.auto_update_box))
        self.update_status = QLabel(""); self.update_status.setWordWrap(True)
        self.check_updates_button = QPushButton("Check now"); self.check_updates_button.clicked.connect(lambda: self.check_updates(manual=True))
        box = QWidget(); row = QHBoxLayout(box); row.setContentsMargins(0, 0, 0, 0); row.addWidget(self.update_status, 1); row.addWidget(self.check_updates_button)
        card.add_row(setting_row("Updates", "The launcher and the game from the Community Edition's GitHub releases.", box, below=True))
        self.rollback_button = QPushButton("Roll back"); self.rollback_button.clicked.connect(self.roll_back_update)
        self.rollback_row = card.add_row(setting_row("Roll back", "Put back the build from before the last update.", self.rollback_button))
        self._refresh_update_rows()

    def _refresh_update_rows(self) -> None:
        previous = self.updater.previous()
        self.rollback_row.setVisible(previous is not None)
        if previous is not None:
            self.rollback_button.setText(f"Roll back to build {previous['build_id']}" if previous.get("build_id") else "Roll back")

    def start_update_check(self, after_update: bool = False) -> None:
        """main.py, once the window is up: the check on launch (when on), and "updated" after an update restarted the launcher."""
        if after_update:
            from backend.verification import read_pack_build
            build = read_pack_build(self.services.paths.root / "skate 3.exe") or ""
            QTimer.singleShot(400, lambda: QMessageBox.information(self, "Updated", "Skate 3 Community Edition is updated" + (f": build {build}." if build else ".")))
        if self.updater.check_on_launch():
            QTimer.singleShot(1500, lambda: self.check_updates(manual=False))

    def check_updates(self, manual: bool = True) -> None:
        self.check_updates_button.setEnabled(False); self.update_status.setText("Checking GitHub ...")
        def done(result: object) -> None:
            self.check_updates_button.setEnabled(True)
            latest = result.latest.label() if result.latest else ""
            self.update_status.setText({"update": f"Update available: {latest}", "current": f"Up to date: {latest}",
                                        "unknown": f"This folder's build is not a GitHub release. Latest: {latest}",
                                        "skipped": f"Skipped: {latest}", "none": "No releases on GitHub yet",
                                        "unsigned": f"{latest} is on GitHub but not signed yet"}[result.status])
            if result.status == "update" or (manual and result.status in ("unknown", "skipped")):
                if self.services.launcher.running: self._pending_update = result  # asked when the game closes
                else: self.offer_update(result)
            elif manual and result.status == "current":
                QMessageBox.information(self, "Updates", f"You have the latest build: {latest}.")
            elif manual and result.status == "unsigned":
                QMessageBox.information(self, "Updates", f"{latest} is on GitHub but its signature (the sce-release .sig file) is not, "
                                        "so it cannot be installed yet. Check again later.")
        def failed(exc: Exception) -> None:
            self.check_updates_button.setEnabled(True); self.update_status.setText(f"Could not check: {exc}")
            if manual: QMessageBox.warning(self, "Updates", str(exc))
        self._work(lambda: self.updater.check(force=manual), done, failed)

    def offer_update(self, result: object) -> None:
        from .update_dialog import UpdatePromptDialog
        dialog = UpdatePromptDialog(result, self); dialog.exec_()
        if dialog.choice == "skip": self.updater.skip(result.latest); self.update_status.setText(f"Skipped: {result.latest.label()}")
        elif dialog.choice == "update": self.run_update(result)

    def update_and_play(self, game_pid: int = 0) -> None:
        """==== update check ==== The game's Options > Check for Updates > Yes (main.py --update-and-play PID; the game closes itself): once
        it has ended, the update with no second question (the player said yes in the game), then the game again, which starts where the
        player was (its last-position.txt). Nothing newer: the game again as it is."""
        self.show_and_raise(); self.update_status.setText("Waiting for Skate 3 to close ...")
        def work() -> object:
            from backend.updater import wait_for_process
            if game_pid > 0: wait_for_process(game_pid, timeout=60.0)
            return self.updater.check(force=True)
        def done(result: object) -> None:
            if result.status in ("update", "unknown", "skipped"): self.run_update(result, play=True); return
            self.update_status.setText(f"Up to date: {result.latest.label()}" if result.latest else "No releases on GitHub yet"); self.launch_game()
        def failed(exc: Exception) -> None:
            self.update_status.setText(f"Could not update: {exc}"); QMessageBox.warning(self, "Updates", str(exc)); self.launch_game()
        self._work(work, done, failed)

    def run_update(self, result: object, play: bool = False) -> None:
        from backend.updater import UpdateCancelled
        from .update_dialog import UpdateProgressDialog, UpdateSignals
        if self.services.launcher.running:
            QMessageBox.warning(self, "Updates", "Close Skate 3 to update it."); return
        progress = UpdateProgressDialog(result, self); signals = UpdateSignals(progress); signals.progress.connect(progress.set_progress)
        def work() -> bool:
            staged = self.updater.download(result, signals.progress.emit, progress.is_cancelled)
            signals.progress.emit("", 0, 0)
            return self.updater.install(result, staged, self.services.launcher.running)
        def done(restart: object) -> None:
            progress.done(0)
            if restart: self._restart_launcher(play); return
            if play: self.verify_async(); self._refresh_update_rows(); self.launch_game(); return  # ==== update check ==== back into the game
            QMessageBox.information(self, "Updated", f"Skate 3 is now {result.latest.label()}.")
            self.verify_async(); self._refresh_update_rows(); self.update_status.setText(f"Up to date: {result.latest.label()}")
        def failed(exc: Exception) -> None:
            progress.done(0)
            if not isinstance(exc, UpdateCancelled): self._update_failed(str(exc), result.latest.page)
        progress.show(); self._work(work, done, failed)

    def _update_failed(self, text: str, page: str) -> None:
        box = QMessageBox(QMessageBox.Warning, "Update failed", text, QMessageBox.Close, self)
        open_page = box.addButton("Open release page", QMessageBox.ActionRole); box.exec_()
        if box.clickedButton() is open_page: QDesktopServices.openUrl(QUrl(page))

    def _restart_launcher(self, play: bool = False) -> None:
        """The new launcher.exe is in place: start it (it waits for this one to end; `play`: it starts the game) and quit."""
        try: self.updater.relaunch(("--play",) if play else ())
        except OSError as exc:
            QMessageBox.warning(self, "Updated", f"The launcher was updated but could not restart itself ({exc}). Start launcher.exe again."); return
        # The normal close first (settings saved, the controllers page stopped), then end the process at once: Qt's teardown after
        # QApplication.quit ended this launcher with an access violation (0xC0000005) in the end-to-end test, after all the work.
        self.force_exit = True; self.close(); QTimer.singleShot(0, self._exit_for_update)

    def _exit_for_update(self) -> None:
        import logging, os
        self.stop_discord_status(); logging.shutdown()
        os._exit(0)  # the new launcher waits for this process; its lock file is stale once this pid is gone (QLockFile)

    def roll_back_update(self) -> None:
        previous = self.updater.previous()
        if previous is None: return
        build = f"build {previous['build_id']}" if previous.get("build_id") else "the earlier build"
        if QMessageBox.question(self, "Roll back", f"Put back {build}? The current build is kept, so you can update again later.") != QMessageBox.Yes: return
        def done(restart: object) -> None:
            if restart: self._restart_launcher(); return
            QMessageBox.information(self, "Roll back", f"Skate 3 is back to {build}."); self.verify_async(); self._refresh_update_rows()
        self._work(lambda: self.updater.roll_back(self.services.launcher.running), done, lambda exc: QMessageBox.warning(self, "Roll back", str(exc)))

    # ==== Cosmetic Builder ==== developer mode (Settings > Developer, settings.json ui.developer_mode): the builder's sidebar button
    # and page (gui/cosmetic_builder_page.py, backend/cosmetic_builder.py)
    def _add_cosmetic_builder(self) -> None:
        work = self.services.paths.data / "cosmetic_builder"; work.mkdir(parents=True, exist_ok=True)
        self.cosmetic_builder = CosmeticBuilderPage(lambda: str(self.services.settings.get("game.executable") or ""), self._install_built_pack, work)
        self.COSMETIC_BUILDER_PAGE = self.ui.pages.addWidget(self.cosmetic_builder)
        self.cosmetic_builder_button = QPushButton("✎  Cosmetic Builder")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.ui.controllersButton) + 1, self.cosmetic_builder_button)
        # ==== Export Assets ==== (developer mode too) an Edit Skater item's model as a .glb / .obj (gui/export_assets_page.py)
        self.export_assets = ExportAssetsPage(lambda: str(self.services.settings.get("game.executable") or ""), work / "exports")
        self.EXPORT_ASSETS_PAGE = self.ui.pages.addWidget(self.export_assets)
        self.export_assets_button = QPushButton("⇩  Export Assets")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.cosmetic_builder_button) + 1, self.export_assets_button)
        # ==== CFSS Importer ==== (every player, not developer mode) an RPCS3 .cfss skater package as a cosmetics pack + a Swap Skater
        self.cfss_importer = CfssImporterPage(lambda: str(self.services.settings.get("game.executable") or ""), self._install_built_pack,
                                              self.services.paths.data / "cfss_import")
        self.CFSS_IMPORTER_PAGE = self.ui.pages.addWidget(self.cfss_importer)
        self.cfss_importer_button = QPushButton("⇪  CFSS Importer")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.export_assets_button) + 1, self.cfss_importer_button)
        # ==== Saved Skaters ==== (every player) the Swap Skater setups: seen, exported with their cosmetics packs, imported
        self.saved_skaters = SavedSkatersPage(lambda: str(self.services.settings.get("game.executable") or ""), self.services.paths.mods,
                                              lambda sce: self.services.mods.install(sce).id, self._enable_imported_pack,
                                              self.services.paths.data / "saved_skaters")
        self.SAVED_SKATERS_PAGE = self.ui.pages.addWidget(self.saved_skaters)
        self.saved_skaters_button = QPushButton("☺  Saved Skaters")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.cfss_importer_button) + 1, self.saved_skaters_button)
        # ==== Reel ==== (every player) the demos and saved replays: exported, renamed, deleted, rendered (gui/reel_page.py)
        self.reel = ReelPage(lambda: str(self.services.settings.get("game.executable") or ""), self.services.paths.data / "reel")
        self.REEL_PAGE = self.ui.pages.addWidget(self.reel)
        self.reel_button = QPushButton("●  Reel")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.saved_skaters_button) + 1, self.reel_button)
        developer = QWidget(); layout = QVBoxLayout(developer); layout.setContentsMargins(0, 0, 0, 0); layout.setSpacing(8)
        self.developer_mode_box = ToggleSwitch(bool(self.services.settings.load()["ui"].get("developer_mode", False)))
        layout.addWidget(section_title("Tools"))
        card = SettingsCard()
        card.add_row(setting_row("Developer mode", "Shows the Cosmetic Builder in the sidebar: it makes a cosmetics pack from your images and a "
                                 "form, previews each item on the game's own skater and installs the pack here or exports it as an .sce; and Export Assets: "
                                 "an Edit Skater item's model (by its alias or item code) as a .glb or an .obj.",
                                 self.developer_mode_box))
        layout.addWidget(card); layout.addSpacing(10)
        self.testing_settings = GameSettingsPanel(developer=True)  # config.ini's [dev] keys
        layout.addWidget(self.testing_settings, 1)
        self.ui.settingsTabs.addTab(developer, "Developer")
        self.developer_mode_box.toggled.connect(self.set_developer_mode)
        self.cosmetic_builder_button.setVisible(self.developer_mode_box.isChecked())
        self.export_assets_button.setVisible(self.developer_mode_box.isChecked())

    def set_developer_mode(self, on: bool) -> None:
        settings = self.services.settings.load(); settings["ui"]["developer_mode"] = bool(on); self.services.settings.save(settings)
        self.cosmetic_builder_button.setVisible(bool(on)); self.export_assets_button.setVisible(bool(on))
        if not on and self.ui.pages.currentIndex() in (self.COSMETIC_BUILDER_PAGE, self.EXPORT_ASSETS_PAGE): self.navigate(self.SETTINGS_PAGE)

    def _enable_imported_pack(self, mod_id: str) -> None: # ==== Saved Skaters ==== an imported skater's pack, on in the active profile
        self.services.mods.set_enabled(mod_id, self.services.settings.get("active_profile"), True, confirmed=True)
        self.refresh()

    def _install_built_pack(self, folder: Path) -> str:
        metadata = self.services.mods.install_folder(folder, replace=True)
        self.services.mods.set_enabled(metadata.id, self.services.settings.get("active_profile"), True, confirmed=True)
        self.refresh()
        return f"Installed and enabled {metadata.name} ({metadata.id}): its items are in Edit Skater from the next launch."

    def show_controllers(self, input_configs: str | None = None) -> None:
        """The Controllers page in front (the game's F8 / `skate 3.exe -controller`), on `input_configs` when given."""
        if input_configs: self.controllers_override = Path(input_configs)
        self.refresh(); self.navigate(self.CONTROLLERS_PAGE); self.show_and_raise()

    def refresh(self) -> None:
        settings = self.services.settings.load(); mods = self.services.mods.list(); profiles = self.services.profiles.list(); active = settings["active_profile"]
        profile = self.services.profiles.get(active)
        valid = bool(self.last_verification and self.last_verification.path == settings["game"]["executable"] and self.last_verification.valid)
        self.ui.statusLabel.setText("●  READY" if valid else "●  NOT READY"); self.ui.statusLabel.setStyleSheet("color:#73d895" if valid else "color:#f08b65")
        builtin = self._builtin_mods(); builtin_on = sum(1 for m in builtin if m.value.lower() == "on")
        self.ui.profileStatusLabel.setText(f"Profile: {profile.name}"); self.ui.modsCountLabel.setText(f"{len(profile.enabled_mods) + builtin_on} enabled / {len(mods) + len(builtin)} installed")
        self.ui.exePathLabel.setToolTip(settings["game"]["executable"]); self._show_exe_path(); self.exe_edit.setText(settings["game"]["executable"]); self.args_edit.setText(settings["game"]["launch_arguments"])
        self.ui.profileCombo.blockSignals(True); self.ui.profileCombo.clear()
        self.ui.profilesList.clear(); played = self._show_play_time(profile)
        for p in profiles:
            hours = f"   ·   {format_duration(played.for_profile(p.id))} played" if played and played.for_profile(p.id) >= 60 else ""
            self.ui.profileCombo.addItem(p.name, p.id); item = QListWidgetItem(f"{p.name}   ·   {len(p.enabled_mods)} enabled{hours}"); item.setData(Qt.UserRole, p.id); self.ui.profilesList.addItem(item)
        self.ui.profileCombo.setCurrentIndex(max(0, self.ui.profileCombo.findData(active))); self.ui.profileCombo.blockSignals(False)
        self.set_mod_view(settings["ui"].get("mod_view", "grid"), save=False)
        self.controllers.set_input_configs(self.controllers_override or input_configs_for(settings["game"]["executable"]))
        self.game_settings.set_file(config_for(settings["game"]["executable"])); self.testing_settings.set_file(config_for(settings["game"]["executable"]))
        self.ui.activityList.clear()
        for event in self.services.activity.list(10): self.ui.activityList.addItem(f"{event['message']}   ·   {event['timestamp'][:16].replace('T', ' ')}")
        self.refresh_mods()

    def _show_exe_path(self) -> None:
        """Home's Installation card: the game's path on one line, cut short in the middle to the card's width (all of it in the tooltip)."""
        label = self.ui.exePathLabel; exe = label.toolTip()
        label.setText(label.fontMetrics().elidedText(exe, Qt.ElideMiddle, max(label.width(), 40)) if exe else "No executable selected")

    def _show_play_time(self, profile) -> PlayTime | None:
        """Home's Play Time card (user, 2026-11-29: "make the launcher track hours"; backend/play_time.py): the total, the last
        session and, once more than one profile has been played, this profile's share. The data folder's watcher refreshes it
        each minute the game runs."""
        try:
            played = self.services.play_time.load()
        except (ValidationError, OSError, TypeError, ValueError):
            self.ui.playTimeLabel.setText("Not available"); self.ui.playTimeDetail.setText("play_time.json could not be read"); return None
        self.ui.playTimeLabel.setText(format_duration(played.total_seconds))
        lines = []
        if self.services.launcher.running:
            lines.append(f"Playing now, {format_duration(played.last_session_seconds)}" if played.last_session_seconds >= 60 else "Playing now")
        elif played.last_played:
            session = f" for {format_duration(played.last_session_seconds)}" if played.last_session_seconds >= 60 else ""
            lines.append(f"Last played {format_last_played(played.last_played)}{session}")
        mine = played.for_profile(profile.id)
        if played.total_seconds >= 60 and format_duration(mine) != format_duration(played.total_seconds):
            lines.append(f"{format_duration(mine)} on {profile.name}" if mine >= 60 else f"Not played on {profile.name} yet")
        self.ui.playTimeDetail.setText("\n".join(lines) if lines else "Counted while the game runs from here")
        return played

    # ==== Mods page ==== (user, 2026-11-28: "the mod cards do with some work"): cards drawn by gui/mod_cards.py, All / Enabled /
    # Built in / Installed buttons, a details panel with the mod's picture
    def _configure_mods_page(self) -> None:
        view = self.ui.modList
        self.mod_delegate = ModCardDelegate(view); view.setItemDelegate(self.mod_delegate)
        view.setMouseTracking(True); view.viewport().setAttribute(Qt.WA_Hover, True)
        view.setSpacing(0); view.setUniformItemSizes(True); view.setSelectionMode(QListView.SingleSelection); view.setEditTriggers(QListView.NoEditTriggers)
        view.setVerticalScrollMode(QListView.ScrollPerPixel); view.verticalScrollBar().setSingleStep(24); view.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        view.installEventFilter(self)
        self.mod_filter_group = QButtonGroup(self)
        for key, button in zip(MOD_FILTERS, (self.ui.modFilterAll, self.ui.modFilterEnabled, self.ui.modFilterBuiltin, self.ui.modFilterInstalled)):
            self.mod_filter_group.addButton(button); button.setProperty("segment", True)
            button.clicked.connect(lambda _=False, k=key: self.set_mod_filter(k))
        self.ui.modFilterAll.setChecked(True)
        self.mod_view_group = QButtonGroup(self)
        for button in (self.ui.gridButton, self.ui.listButton):
            self.mod_view_group.addButton(button); button.setProperty("segment", True)
        self.ui.importModButton.setToolTip("Install a mod from an .sce or .zip package. You can also drop packages or mod folders on the window.")
        self.ui.detailBody.setTextFormat(Qt.PlainText); self.ui.detailMeta.setTextFormat(Qt.PlainText); self.ui.detailTitle.setTextFormat(Qt.PlainText)
        self.ui.detailInfo.setTextFormat(Qt.RichText); self.ui.detailInfo.setOpenExternalLinks(True); self.ui.detailInfo.setTextInteractionFlags(Qt.TextBrowserInteraction)
        for label in (self.ui.detailTitle, self.ui.detailMeta, self.ui.detailBody, self.ui.detailInfo):
            label.setMinimumWidth(1); label.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.detailBody.setTextInteractionFlags(Qt.TextSelectableByMouse)
        self.hud_options_box = SettingsCard(); self.hud_options_box.setVisible(False)  # HUD Options' switches (show_mod)
        self.ui.detailInnerLayout.insertWidget(self.ui.detailInnerLayout.indexOf(self.ui.detailInfo) + 1, self.hud_options_box)

    def eventFilter(self, obj: QObject, event: QEvent) -> bool:  # noqa: N802 (Qt)
        if obj is self.ui.modList and event.type() == QEvent.Resize:
            self._layout_mod_cards()
        elif obj is self.ui.exePathLabel and event.type() == QEvent.Resize:
            self._show_exe_path()
        elif obj in getattr(self, "_drag_widgets", ()) and self._sidebar_drag(event):
            return True
        return super().eventFilter(obj, event)

    def _layout_mod_cards(self) -> None:
        """Cards as wide as the row shares out (at least CARD_MIN_WIDTH), or list rows as wide as the list."""
        view = self.ui.modList  # the width QListView lays out in: it keeps the style's scroll bar width free (prepareItemsLayout)
        width = view.maximumViewportSize().width() - view.style().pixelMetric(QStyle.PM_ScrollBarExtent, None, view.verticalScrollBar()) - 2
        if width <= 0: return
        if self._mod_view == "grid":
            columns = max(1, width // CARD_MIN_WIDTH); cell_width = width // columns
            cell = QSize(cell_width, round((cell_width - 12) * 9 / 16) + TEXT_HEIGHT + 12)
        else:
            cell = QSize(width, LIST_HEIGHT)
        if self.mod_delegate.set_layout(self._mod_view, cell): view.setGridSize(cell)

    def set_mod_filter(self, key: str) -> None:
        self._mod_filter = key if key in MOD_FILTERS else "all"; self.refresh_mods()

    def _mod_picture(self, name: str, thumbnail: Path | None, builtin: bool) -> QPixmap:
        """The mod's thumb.png, or the tile with its initials (cached: refresh runs often)."""
        stamp = None
        if thumbnail is not None:
            try: stamp = thumbnail.stat().st_mtime_ns
            except OSError: thumbnail = None
        key = (str(thumbnail) if thumbnail else "", name, stamp, builtin)
        picture = self._pictures.get(key)
        if picture is None:
            picture = tile(name, True) if builtin else picture_for(str(thumbnail) if thumbnail else "", name)
            self._pictures[key] = picture
        return picture

    def _mod_entries(self) -> list[dict]:
        """Every mod the page can show: the game's own ([mods] in config.ini) first, then the installed ones."""
        enabled = set(self.services.profiles.get(self.services.settings.get("active_profile")).enabled_mods)
        entries = []
        builtin = self._builtin_mods()
        grouped = [m for m in builtin if m.key in HUD_OPTIONS_MODS]
        for mod in builtin:  # the Community Edition's mods: part of the game, switched in its config.ini [mods]
            if mod.key in HUD_OPTIONS_MODS:  # HUD Options: one card where the first of its mods is
                if mod is grouped[0]:
                    on = sum(1 for m in grouped if m.value.lower() == "on")
                    entries.append(dict(id=HUD_OPTIONS_ID, name="HUD Options", subtitle=f"Part of the game  ·  {on} of {len(grouped)} on",
                                        badge="BUILT IN", summary=HUD_OPTIONS_SUMMARY, picture=self._mod_picture("HUD Options", None, True),
                                        on=on > 0, builtin=True, group=True,
                                        search="HUD Options built in " + " ".join(f"{self._builtin_name(m)} {m.key} {m.description}" for m in grouped)))
                continue
            name = self._builtin_name(mod)
            subtitle = self._builtin_blocked(mod) or "Part of the game"
            entries.append(dict(id="builtin:" + mod.key, name=name, subtitle=subtitle, badge="BUILT IN", summary=self._builtin_summary(mod),
                                picture=self._mod_picture(name, None, True), on=mod.value.lower() == "on", builtin=True,
                                search=f"{name} {mod.key} built in {mod.description}"))
        for mod in self.services.mods.list().values():
            author = mod.author if mod.author and mod.author != "Unknown" else ""
            thumbnail = self.services.paths.mods / mod.id / "thumb.png"
            entries.append(dict(id=mod.id, name=mod.name, subtitle="  ·  ".join(x for x in (f"v{mod.version}" if mod.version else "", author) if x),
                                badge=badge_for(mod.type), summary=((mod.description or "").strip().splitlines() or [""])[0],
                                picture=self._mod_picture(mod.name, thumbnail if thumbnail.is_file() else None, False), on=mod.id in enabled,
                                builtin=False, search=" ".join([mod.name, mod.author, mod.type, *mod.tags])))
        return entries

    def refresh_mods(self) -> None:
        query = self.ui.modSearch.text().casefold(); entries = self._mod_entries()
        on = sum(1 for e in entries if e["on"])
        self.ui.modsPageCount.setText(f"{on} of {len(entries)} on" if entries else "")
        wanted = {"all": lambda e: True, "enabled": lambda e: e["on"], "builtin": lambda e: e["builtin"], "installed": lambda e: not e["builtin"]}[self._mod_filter]
        selected_item = None
        self.ui.modList.blockSignals(True)
        try:
            self.ui.modList.clear()
            for entry in entries:
                if not wanted(entry) or (query and query not in entry["search"].casefold()): continue
                item = QListWidgetItem(entry["name"])
                if entry.get("group"):  # no switch of its own: its mods' switches are in its details
                    item.setData(ROLE_GROUP, True); item.setFlags(item.flags() & ~Qt.ItemIsUserCheckable)
                else: item.setFlags(item.flags() | Qt.ItemIsUserCheckable)
                item.setCheckState(Qt.Checked if entry["on"] else Qt.Unchecked)
                item.setData(Qt.UserRole, entry["id"]); item.setData(ROLE_SUBTITLE, entry["subtitle"]); item.setData(ROLE_BADGE, entry["badge"])
                item.setData(ROLE_SUMMARY, entry["summary"]); item.setData(ROLE_PICTURE, entry["picture"])
                item.setToolTip(entry["name"] if not entry["summary"] else f"{entry['name']}\n{entry['summary']}")
                self.ui.modList.addItem(item)
                if entry["id"] == self.selected_mod: selected_item = item
            if selected_item is not None:
                self.ui.modList.setCurrentItem(selected_item)
        finally:
            self.ui.modList.blockSignals(False)
        if selected_item is not None:
            self.show_mod(selected_item)
        elif self.selected_mod:
            self.clear_mod_details()

    def set_mod_view(self, mode: str, save: bool = True) -> None:
        grid = mode == "grid"; self._mod_view = "grid" if grid else "list"; view = self.ui.modList
        view.setViewMode(QListView.IconMode if grid else QListView.ListMode)  # (IconMode also makes the cards draggable: not here)
        view.setFlow(QListView.LeftToRight if grid else QListView.TopToBottom); view.setWrapping(grid)
        view.setMovement(QListView.Static); view.setDragEnabled(False); view.setResizeMode(QListView.Adjust)
        self.ui.gridButton.setChecked(grid); self.ui.listButton.setChecked(not grid)
        self._layout_mod_cards()
        if save:
            settings = self.services.settings.load(); settings["ui"]["mod_view"] = self._mod_view; self.services.settings.save(settings)

    def _open_mod_details(self) -> None:
        if self.ui.modDetails.maximumWidth() < 340:
            self.details_animation = QPropertyAnimation(self.ui.modDetails, b"maximumWidth", self); self.details_animation.setDuration(180)
            self.details_animation.setStartValue(self.ui.modDetails.maximumWidth()); self.details_animation.setEndValue(380)
            self.details_animation.setEasingCurve(QEasingCurve.OutCubic); self.details_animation.start()

    @staticmethod
    def _info_table(rows: list[tuple[str, str]]) -> str:
        """Rows of (name, html) as a small two-column table (the details panel)."""
        if not rows: return ""
        cells = "".join(f'<tr><td style="color:#98a2aa; padding:3px 14px 3px 0; white-space:nowrap">{html.escape(name)}</td>'
                        f'<td style="padding:3px 0">{value}</td></tr>' for name, value in rows)
        return f'<table cellspacing="0" cellpadding="0">{cells}</table>'

    def show_mod(self, current: QListWidgetItem | None, _: object = None) -> None:
        if not current:
            self.clear_mod_details(); return
        self.selected_mod = current.data(Qt.UserRole)
        self.ui.detailThumb.set_picture(current.data(ROLE_PICTURE) or QPixmap())
        self.hud_options_box.setVisible(False); self.ui.toggleModButton.setVisible(True)
        if self.selected_mod == HUD_OPTIONS_ID:
            grouped = [m for m in self._builtin_mods() if m.key in HUD_OPTIONS_MODS]
            if not grouped:
                self.clear_mod_details(); return
            self.ui.detailTitle.setText("HUD Options")
            self.ui.detailMeta.setText(f"Built into the game  ·  {len(grouped)} mods")
            self.ui.detailBody.setText(HUD_OPTIONS_SUMMARY)
            keys = ", ".join(f"<span style='color:#ff8a32'>{html.escape(m.key)}</span>" for m in grouped)
            self.ui.detailInfo.setText(self._info_table([("Saved in", f"config.ini [mods] {keys}"),
                                                         ("In game", "Pause > Game Settings > Mods > HUD Options switches them too")]))
            self._show_hud_options(grouped)
            self.ui.toggleModButton.setVisible(False); self.ui.removeModButton.setVisible(False)
            self._open_mod_details(); return
        if self.selected_mod.startswith("builtin:"):
            mod = self._builtin_mod(self.selected_mod)
            if mod is None:
                self.clear_mod_details(); return
            on = mod.value.lower() == "on"; blocked = self._builtin_blocked(mod)
            self.ui.detailTitle.setText(self._builtin_name(mod))
            self.ui.detailMeta.setText(f"{blocked} (greyed out in the game too)" if blocked else "Built into the game")
            self.ui.detailBody.setText(self._builtin_summary(mod))
            self.ui.detailInfo.setText(self._info_table([("Saved in", f"config.ini [mods] <span style='color:#ff8a32'>{html.escape(mod.key)}</span>"),
                                                         ("In game", "Pause > Game Settings > Mods switches it too")]))
            self.ui.toggleModButton.setText("Disable" if on else "Enable"); self._set_primary(self.ui.toggleModButton, not on)
            self.ui.toggleModButton.setEnabled(not blocked); self.ui.removeModButton.setEnabled(False); self.ui.removeModButton.setVisible(False)
            if mod.key in MOD_PAGE_SWITCHES: self._show_mod_page_switches(mod.key, *MOD_PAGE_SWITCHES[mod.key])
            self._open_mod_details(); return
        mod = self.services.mods.get(self.selected_mod)
        author = mod.author if mod.author and mod.author != "Unknown" else ""
        self.ui.detailTitle.setText(mod.name)
        self.ui.detailMeta.setText("  ·  ".join(x for x in (f"v{mod.version}" if mod.version else "", f"by {author}" if author else "", badge_for(mod.type).capitalize()) if x))
        self.ui.detailBody.setText(mod.description or "No description.")
        runtime = ("Edit Skater items in the Community Edition game" if mod.type == COSMETICS_TYPE else
                   "Presets and cameras in the Community Edition Replay Editor" if mod.type == REPLAY_FX_TYPE else
                   "The TAS tools in the Community Edition game (F7 in Free Skate or Party Play)" if mod.type == TAS_TYPE else
                   "Rain, snow, lightning and thunder in the Community Edition game (its Weather mod: Game Settings > Mods > Weather)"
                   if mod.type == WEATHER_TYPE else
                   "Christmas trees and hanging lights in the Community Edition game (its Christmas mod: Game Settings > Mods > Christmas)"
                   if mod.type == CHRISTMAS_TYPE else
                   "Challenges in the Community Edition game's Party Play (its Custom Challenges mod: Game Settings > Mods > Custom Challenges)"
                   if mod.type == CHALLENGES_TYPE else
                   "New flick tricks in the Community Edition game (its Trick Packs mod: Game Settings > Mods > Trick Packs)"
                   if mod.type == TRICKS_TYPE else
                   "Code in the Community Edition game: its own entry on Game Settings > Mods (signed by the Community Edition)"
                   if mod.type == PLUGIN_TYPE else "Not supported by this launcher yet")
        rows = [("Runs as", html.escape(runtime))]
        if mod.tags: rows.append(("Tags", html.escape(", ".join(mod.tags))))
        if mod.dependencies: rows.append(("Needs", html.escape(", ".join(mod.dependencies))))
        if mod.conflicts: rows.append(("Conflicts with", html.escape(", ".join(mod.conflicts))))
        if mod.website: rows.append(("Website", f'<a href="{html.escape(mod.website, quote=True)}" style="color:#ff8a32">{html.escape(mod.website)}</a>'))
        info = self._info_table(rows)
        if mod.type == COSMETICS_TYPE:  # each item: its name and the model it goes on (backend/cosmetics.py)
            listed = cosmetics.items_of(mod.extra, self.services.paths.mods / mod.id)
            lines = "".join(f"<li>{html.escape(i.name)} <span style='color:#98a2aa'>· {html.escape(i.model_label)}, {html.escape(i.shading_label)}</span></li>" for i in listed[:12])
            more = f"<li style='color:#98a2aa'>… and {len(listed) - 12} more</li>" if len(listed) > 12 else ""
            info += (f"<p style='margin-top:10px; margin-bottom:2px; color:#98a2aa'>{len(listed)} item{'s' if len(listed) != 1 else ''}: in Edit Skater "
                     f"(Merchandise) from the next launch</p><ul style='margin-left:-24px'>{lines}{more}</ul>")
        if mod.type == REPLAY_FX_TYPE:  # its presets and cameras (backend/replay_fx.py)
            presets, cameras = replay_fx_summary(mod.extra)
            for title, names in (("preset", presets), ("camera", cameras)):
                if not names: continue
                shown = "".join(f"<li>{html.escape(n)}</li>" for n in names[:12])
                more = f"<li style='color:#98a2aa'>… and {len(names) - 12} more</li>" if len(names) > 12 else ""
                info += (f"<p style='margin-top:10px; margin-bottom:2px; color:#98a2aa'>{len(names)} {title}{'s' if len(names) != 1 else ''}: in the "
                         f"Replay Editor's {'FX' if title == 'preset' else 'Cameras'} tab from the next launch</p><ul style='margin-left:-24px'>{shown}{more}</ul>")
        self.ui.detailInfo.setText(info)
        enabled = self.selected_mod in self.services.profiles.get(self.services.settings.get("active_profile")).enabled_mods
        self.ui.toggleModButton.setText("Disable" if enabled else "Enable"); self._set_primary(self.ui.toggleModButton, not enabled)
        self.ui.toggleModButton.setEnabled(True); self.ui.removeModButton.setVisible(True); self.ui.removeModButton.setEnabled(True)
        self._open_mod_details()

    def _clear_detail_switches(self) -> SettingsCard:
        """The details' box of switches (HUD Options', a built-in mod's own), emptied."""
        box = self.hud_options_box
        while box.rows.count():
            widget = box.rows.takeAt(0).widget()
            if widget is not None: widget.deleteLater()
        return box

    def _show_mod_page_switches(self, key: str, mod_id: str, switches: tuple) -> None:
        """A built-in mod's own switches (MOD_PAGE_SWITCHES) under its details, read from the game's storage of them."""
        config = config_for(self.services.settings.get("game.executable"))
        if config is None: return
        box = self._clear_detail_switches()
        for flag, title, text in switches:
            switch = ToggleSwitch(mod_flag(config, mod_id, flag, True))
            switch.setObjectName(f"modPageSwitch_{key}_{flag}")
            switch.toggled.connect(lambda on, flag=flag: self._set_mod_page_flag(config, mod_id, flag, on))
            box.add_row(setting_row(title, text, switch))
        box.setVisible(True)

    def _set_mod_page_flag(self, config, mod_id: str, flag: str, on: bool) -> None:
        try:
            set_mod_flag(config, mod_id, flag, on)
            self.services.activity.add("mod_setting", f"{mod_id} {flag} {'on' if on else 'off'}")
        except OSError as exc:
            QMessageBox.warning(self, "Cannot change the setting", f"The game's mod settings could not be written: {exc}")

    def _show_hud_options(self, grouped: list) -> None:
        """HUD Options' details: a row with a switch for each of its mods (built again on every refresh)."""
        box = self._clear_detail_switches()
        for mod in grouped:
            switch = ToggleSwitch(mod.value.lower() == "on")
            switch.setObjectName(f"hudOptionsSwitch_{mod.key}")
            # after the click (the refresh it makes builds these rows again, the clicked switch with them)
            switch.toggled.connect(lambda on, key=mod.key: QTimer.singleShot(0, lambda: self._set_mod_enabled("builtin:" + key, on)))
            box.add_row(setting_row(self._builtin_name(mod), self._builtin_summary(mod), switch))
        box.setVisible(True)

    def clear_mod_details(self) -> None:
        self.selected_mod = ""
        self.hud_options_box.setVisible(False); self.ui.toggleModButton.setVisible(True)
        if self.details_animation is not None:
            self.details_animation.stop(); self.details_animation = None
        self.ui.detailTitle.setText("Select a mod to inspect it")
        self.ui.detailMeta.setText(""); self.ui.detailInfo.setText(""); self.ui.detailThumb.set_picture(QPixmap())
        self.ui.detailBody.setText("SCE package details, dependencies and runtime capability appear here.")
        self.ui.toggleModButton.setText("Enable / Disable"); self._set_primary(self.ui.toggleModButton, False)
        self.ui.toggleModButton.setEnabled(False); self.ui.removeModButton.setEnabled(False)
        self.ui.modDetails.setMaximumWidth(0)

    @staticmethod
    def _set_primary(button: QPushButton, primary: bool) -> None:
        """The orange look (main.qss [primary="true"])."""
        if bool(button.property("primary")) != primary:
            button.setProperty("primary", primary); button.style().unpolish(button); button.style().polish(button)

    def close_mod_details(self) -> None:
        self.ui.modList.blockSignals(True)
        try: self.ui.modList.setCurrentRow(-1); self.ui.modList.clearSelection()
        finally: self.ui.modList.blockSignals(False)
        self.clear_mod_details()

    def mod_checkbox_changed(self, item: QListWidgetItem) -> None:
        mod_id = item.data(Qt.UserRole)
        if mod_id and mod_id != HUD_OPTIONS_ID:
            self._set_mod_enabled(mod_id, item.checkState() == Qt.Checked)

    def choose_executable(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Select supported Skate 3 executable", "", "Executables (*.exe)")
        if path: self.exe_edit.setText(path); self.save_launch_settings(); self.verify_async()

    def save_launch_settings(self) -> None:
        settings = self.services.settings.load(); settings["game"].update(executable=self.exe_edit.text().strip(), launch_arguments=self.args_edit.text().strip()); self.services.settings.save(settings); self.refresh()

    def _work(self, function: object, success: object, failure: object | None = None) -> None:
        worker = Worker(function); worker.signals.result.connect(success); worker.signals.error.connect(failure or (lambda exc: QMessageBox.critical(self, "Operation failed", str(exc)))); self.pool.start(worker)

    def verify(self) -> None:
        self.save_launch_settings(); self.verify_async(show_dialog=True)

    def verify_async(self, show_dialog: bool = False) -> None:
        if not self.services.settings.get("game.executable"):
            self.last_verification = None; return
        self.ui.verificationLabel.setText("Verifying executable…")
        def done(result: object) -> None:
            wrapped_hash = "\u200b".join(result.actual_hash[i:i + 8] for i in range(0, len(result.actual_hash), 8))
            build = {"community": f"Community Edition build {result.build_id}".rstrip() + "\n", "recomp": "Recomp build\n"}.get(getattr(result, "kind", ""), "")
            self.last_verification = result; self.ui.verificationLabel.setText(f"{build}Verified SHA-256:\n{wrapped_hash}" if result.valid else result.error); self.refresh()
            if show_dialog: (QMessageBox.information if result.valid else QMessageBox.warning)(self, "Executable verification", "Supported build verified." if result.valid else result.error)
        self._work(self.services.launcher.verify, done)

    def launch_game(self) -> None:
        self.ui.playButton.setEnabled(False); self.ui.verificationLabel.setText("Verifying and launching…")
        def done(process: object) -> None:
            self.ui.playButton.setEnabled(True); self.ui.verificationLabel.setText(f"Running (PID {process.pid})"); self.tray.hide_for_game(self)
            if self.discord: self.discord.set_game_running(True)  # the game's own status takes over
        def failed(exc: Exception) -> None:
            self.ui.playButton.setEnabled(True); QMessageBox.critical(self, "Cannot launch", str(exc))
        self._work(lambda: self.services.launcher.launch(on_exit=lambda code: self.game_exited.emit(code)), done, failed)

    def _on_game_exit(self, code: int) -> None:
        self.show_and_raise(); self.ui.verificationLabel.setText(f"Game exited with code {code}"); self.refresh()
        if self.discord: self.discord.set_game_running(False)  # "In the launcher" again
        if self._pending_update is not None:  # the check found an update while the game ran
            result, self._pending_update = self._pending_update, None
            QTimer.singleShot(500, lambda: self.offer_update(result))

    # ---- ==== discord ==== "In the launcher" on the player's Discord while the game is closed (backend/discord_presence.py; user,
    # 2026-12-06: "have a thing that says in launcher when the game is not open"), as the game's discord_status allows
    def start_discord_status(self) -> None:
        from backend.discord_presence import DiscordPresence
        self.discord = DiscordPresence(self._discord_enabled, self._discord_build)
        self.discord.set_game_running(self.services.launcher.running)
        self.discord.start()

    def stop_discord_status(self) -> None:
        if self.discord: self.discord.stop()

    def _discord_enabled(self) -> bool:
        """The game's config.ini discord_status (on unless it says off); no game folder: no status."""
        path = config_for(self.services.settings.get("game.executable"))
        if path is None or not path.is_file(): return False
        setting = GameSettings(path).load().find("", "discord_status")
        return setting is None or setting.value.strip().lower() != "off"

    def _discord_build(self) -> str:
        """The game folder's build number (its build stamp), as the game shows "Playtest build N"; empty for a dev build."""
        from backend.verification import read_build_stamp
        executable = self.services.settings.get("game.executable")
        stamp = read_build_stamp(Path(executable)) if executable else None
        return stamp["build_id"] if stamp and stamp["build_id"].isdigit() else ""

    def show_and_raise(self) -> None:
        self.show(); self.showNormal() if self.isMinimized() else None; self.raise_(); self.activateWindow()

    def select_profile(self, index: int) -> None:
        profile_id = self.ui.profileCombo.itemData(index)
        if profile_id: self.services.profiles.select(profile_id); self.services.activity.add("profile_selected", f"Selected profile {profile_id}"); self.refresh()

    def import_mod(self) -> None:
        paths, _ = QFileDialog.getOpenFileNames(self, "Import SCE packages", "", "Skate 3 mod (*.sce *.zip)")
        self._install_mods([Path(p) for p in paths])

    def _install_mods(self, paths: list[Path]) -> None:
        # one at a time: installs share the mods folder and the profile; files dropped while busy join the queue
        idle = not self._install_queue; self._install_queue += paths
        if idle and self._install_queue: self._install_next()

    def _install_next(self) -> None:
        path, left = self._install_queue[0], len(self._install_queue)
        self.ui.importModButton.setEnabled(False); self.ui.importModButton.setText(f"Importing… ({left} left)" if left > 1 else "Importing…")
        def finished(_: object = None) -> None:
            self._install_queue.pop(0)
            if self._install_queue: self._install_next(); return
            self.ui.importModButton.setEnabled(True); self.ui.importModButton.setText("Import SCE"); self.refresh()
        def report(exc: Exception) -> None:
            QMessageBox.critical(self, "Import failed", f"{path.name}: {exc}"); finished()
        def failed(exc: Exception) -> None:
            if not isinstance(exc, ConfirmationRequired): report(exc)
            elif QMessageBox.question(self, "Replace installed mod", str(exc)) == QMessageBox.Yes: self._work(lambda: self.services.mods.install_path(path, replace=True), finished, report)
            else: finished()
        self._work(lambda: self.services.mods.install_path(path), finished, failed)

    def toggle_mod(self) -> None:
        if not self.selected_mod or self.selected_mod == HUD_OPTIONS_ID: return
        if self.selected_mod.startswith("builtin:"):
            mod = self._builtin_mod(self.selected_mod)
            if mod is not None: self._set_mod_enabled(self.selected_mod, mod.value.lower() != "on")
            return
        profile = self.services.profiles.get(self.services.settings.get("active_profile")); enable = self.selected_mod not in profile.enabled_mods
        self._set_mod_enabled(self.selected_mod, enable)

    def _set_mod_enabled(self, mod_id: str, enable: bool) -> None:
        if mod_id.startswith("builtin:"):
            mod = self._builtin_mod(mod_id)
            if mod is not None and self._builtin_blocked(mod): return  # greyed out: no pack, or the Graphics Overhaul is off
            path = config_for(self.services.settings.get("game.executable"))
            try:
                settings = GameSettings(path).load()
                if settings.set("mods", mod_id.partition(":")[2], "on" if enable else "off"): settings.save()
                self.services.activity.add("mod_toggled", f"{'Enabled' if enable else 'Disabled'} {mod_id.partition(':')[2]} (config.ini)")
            except OSError as exc:
                QMessageBox.warning(self, "Cannot change mod", f"config.ini could not be written: {exc}")
            self.refresh(); return
        profile = self.services.profiles.get(self.services.settings.get("active_profile"))
        if (mod_id in profile.enabled_mods) == enable: return
        try: self.services.mods.set_enabled(mod_id, profile.id, enable); self.refresh()
        except ConfirmationRequired as exc:
            if QMessageBox.question(self, "Resolve dependencies", str(exc)) == QMessageBox.Yes:
                self.services.mods.set_enabled(mod_id, profile.id, enable, confirmed=True)
            self.refresh()
        except ValidationError as exc:
            QMessageBox.warning(self, "Cannot change mod", str(exc)); self.refresh()

    def remove_mod(self) -> None:
        if not self.selected_mod or self.selected_mod.startswith("builtin"): return  # builtin: / builtin-group: (the game's own)
        try: self.services.mods.remove(self.selected_mod)
        except ConfirmationRequired as exc:
            if QMessageBox.question(self, "Uninstall mod", str(exc)) != QMessageBox.Yes: return
            self.services.mods.remove(self.selected_mod, confirmed=True)
        self.clear_mod_details(); self.refresh()

    def _builtin_mods(self) -> list:
        """The game's own mods: the [mods] switches of the config.ini beside the selected skate 3.exe (empty without one), less the
        ones the game does not list (UNLISTED_BUILTIN_MODS)."""
        path = config_for(self.services.settings.get("game.executable"))
        if path is None or not path.is_file(): return []
        try:
            settings = GameSettings(path).load()
        except OSError:
            return []
        return [m for section in settings.sections if section.name.lower() == "mods" for m in section.settings
                if m.kind == "switch" and m.key not in UNLISTED_BUILTIN_MODS]

    def _builtin_blocked(self, mod) -> str:
        """Why a game mod is greyed out here as in the game (Game Settings > Mods: "Weather (Needs Weather Pack)"), its switch left
        alone; "" when it is not. Weather and Christmas need their pack (user 2026-12-18: "dont let you use them until youve downloaded
        the relevant packs"), Weather the Graphics Overhaul on too."""
        if mod.key in PACK_MODS:
            kind, folder_of, pack = PACK_MODS[mod.key]
            if not self._has_pack(kind, folder_of): return f"Needs {pack}"
        if mod.key != "weather": return ""
        overhaul = next((m for m in self._builtin_mods() if m.key == "graphics_overhaul"), None)
        return "Needs Graphics Overhaul" if overhaul is not None and overhaul.value.lower() != "on" else ""

    def _has_pack(self, kind: str, folder_of) -> bool:
        """An enabled pack of `kind` in the launcher (the launch copies it to the game), or one of the player's own in the game's folder
        for it (no launcher marker: the launch leaves it there)."""
        mods = self.services.mods.list()
        if any(m in mods and mods[m].type == kind for m in self.services.profiles.get(self.services.settings.get("active_profile")).enabled_mods):
            return True
        exe = self.services.settings.get("game.executable")
        folder = folder_of(Path(exe).parent) if exe else None
        return folder is not None and folder.is_dir() and any(p.is_dir() and not (p / cosmetics.MANAGED_MARKER).exists() for p in folder.iterdir())

    def _builtin_mod(self, mod_id: str):
        key = mod_id.partition(":")[2]
        return next((m for m in self._builtin_mods() if m.key == key), None)

    @staticmethod
    def _builtin_name(mod) -> str:
        """'Graphics Overhaul: dynamic lighting ...' -> 'Graphics Overhaul'; else the key as words."""
        head = mod.description.split(":", 1)[0].strip()
        return head if head and len(head) <= 40 and ":" in mod.description else mod.label

    @classmethod
    def _builtin_summary(cls, mod) -> str:
        """'Graphics Overhaul: dynamic lighting ...' -> 'Dynamic lighting ...' (what the card's name does not already say)."""
        text = mod.description.strip()
        if ":" in text and cls._builtin_name(mod) == text.split(":", 1)[0].strip():
            text = text.split(":", 1)[1].strip()
        return text[:1].upper() + text[1:]

    def _selected_profile(self) -> str | None:
        item = self.ui.profilesList.currentItem(); return item.data(Qt.UserRole) if item else None

    def create_profile(self) -> None:
        name, ok = QInputDialog.getText(self, "Create profile", "Name")
        if ok and name.strip(): self.services.profiles.create(name); self.refresh()

    def rename_profile(self) -> None:
        pid = self._selected_profile()
        if pid:
            name, ok = QInputDialog.getText(self, "Rename profile", "Name", text=self.services.profiles.get(pid).name)
            if ok: self.services.profiles.rename(pid, name); self.refresh()

    def duplicate_profile(self) -> None:
        pid = self._selected_profile()
        if pid:
            name, ok = QInputDialog.getText(self, "Duplicate profile", "New name")
            if ok and name: self.services.profiles.duplicate(pid, name); self.refresh()

    def delete_profile(self) -> None:
        pid = self._selected_profile()
        if pid and QMessageBox.question(self, "Delete profile", f"Delete {pid}?") == QMessageBox.Yes:
            try: self.services.profiles.delete(pid); self.refresh()
            except ValidationError as exc: QMessageBox.warning(self, "Cannot delete", str(exc))

    def import_profile(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Import profile", "", "JSON (*.json)")
        if path:
            try: self.services.profiles.import_profile(Path(path)); self.refresh()
            except ValidationError as exc: QMessageBox.warning(self, "Import failed", str(exc))

    def export_profile(self) -> None:
        pid = self._selected_profile()
        if pid:
            path, _ = QFileDialog.getSaveFileName(self, "Export profile", f"{pid}.json", "JSON (*.json)")
            if path: self.services.profiles.export_profile(pid, Path(path))

    @staticmethod
    def _installable(local: str) -> bool:  # an .sce / .zip package, or a mod folder (info.json inside)
        return bool(local) and (local.lower().endswith((".sce", ".zip")) or (Path(local).is_dir() and (Path(local) / "info.json").is_file()))

    def dragEnterEvent(self, event: object) -> None:
        if any(self._installable(url.toLocalFile()) for url in event.mimeData().urls()):
            event.acceptProposedAction()
            self.drop_overlay.setGeometry(self.rect().adjusted(12, 12, -12, -12)); self.drop_overlay.raise_(); self.drop_overlay.show()

    def dragLeaveEvent(self, event: object) -> None:
        self.drop_overlay.hide()

    def dropEvent(self, event: object) -> None:
        self.drop_overlay.hide()
        self._install_mods([Path(url.toLocalFile()) for url in event.mimeData().urls() if self._installable(url.toLocalFile())])

    def _restore_geometry(self) -> None:
        settings = self.services.settings.load()["ui"]
        if settings.get("geometry"):
            try: self.restoreGeometry(QByteArray.fromBase64(settings["geometry"].encode("ascii")))
            except Exception: pass
        screen = self.screen().availableGeometry()
        if not screen.intersects(self.frameGeometry()): self.move(screen.center() - self.rect().center())
        if settings.get("maximized"): self.showMaximized()

    def closeEvent(self, event: QCloseEvent) -> None:
        settings = self.services.settings.load(); settings["ui"]["geometry"] = bytes(self.saveGeometry().toBase64()).decode("ascii"); settings["ui"]["maximized"] = self.isMaximized(); self.services.settings.save(settings)
        if self.services.launcher.running and self.tray.tray and not self.force_exit: event.ignore(); self.hide(); return
        if not self.controllers.ask_to_save(): event.ignore(); return
        self.controllers.shutdown(); event.accept()

    def resizeEvent(self, event: QResizeEvent) -> None:
        super().resizeEvent(event); self._update_window_shape()
        if hasattr(self, "_fit_timer"): self._fit_timer.start()

    def showEvent(self, event: QEvent) -> None:
        super().showEvent(event)
        if hasattr(self, "_fit_timer"): self._fit_ui_scale()  # before the first frame: no full-size flash

    # ------------------------------------------------------------------------------------------------ the Controllers page's scale
    def _fit_ui_scale(self) -> None:
        """The largest scale (never above 1, gui/ui_scale.py) at which the Controllers page fits its area with every row of
        boxes on one line. Only that page scales (user, 2026-11-28: "remove the autoscale thing from every tab but the
        controller config"); it is worked out while the page is in front."""
        if not self.isVisible() or self.ui.pages.currentIndex() != self.CONTROLLERS_PAGE or self.ui.pages.width() <= 0 or self.ui.pages.height() <= 0:
            return
        # what the page needs at each scale does not depend on the window's size: kept until the page itself changes
        # (another handler's boxes, a longer device name), which a new look at the current scale shows
        now = self._ui_need()
        if self._ui_needs.get(self.ui_scale, now) != now:
            self._ui_needs.clear()
        self._ui_needs[self.ui_scale] = now

        def need_at(scale: float) -> QSize:
            if scale not in self._ui_needs:
                self._apply_ui_scale(scale)
                self._ui_needs[scale] = self._ui_need()
            return self._ui_needs[scale]
        best = ui_scale.fit_scale(self.ui.pages.width(), self.ui.pages.height(), need_at)
        if best != self.ui_scale:
            self._apply_ui_scale(best)

    def _apply_ui_scale(self, scale: float) -> None:
        self.ui_scale = scale
        self.scaler.apply(scale)
        self.ui.controllersPage.layout().activate()

    def _ui_need(self) -> QSize:
        """The page area's size for the Controllers page unwrapped and unscrolled, at the current scale."""
        page = self.controllers.natural_size()
        m = self.ui.controllersHostLayout.contentsMargins()
        return QSize(page.width() + m.left() + m.right(), page.height() + m.top() + m.bottom())

    def changeEvent(self, event: QEvent) -> None:
        super().changeEvent(event)
        if event.type() == QEvent.WindowStateChange: QTimer.singleShot(0, self._update_window_shape)

    def mousePressEvent(self, event: QMouseEvent) -> None:
        if event.button() == Qt.LeftButton and self.begin_edge_resize(event.globalPos()):
            return
        super().mousePressEvent(event)

