from __future__ import annotations

import hashlib
import logging
import sys

from PyQt5.QtCore import QLockFile
from PyQt5.QtGui import QIcon
from PyQt5.QtNetwork import QLocalServer, QLocalSocket
from PyQt5.QtWidgets import QApplication

from backend.services import Services
from gui.theme import configure_application_theme


def requested_page(argv: list[str]) -> tuple[bool, str]:
    """`--controllers [--input-configs DIR]`: open on the Controllers page (the game's F8 / `skate 3.exe -controller`), on
    the input_configs folder the game reads."""
    controllers = "--controllers" in argv
    folder = ""
    if "--input-configs" in argv:
        at = argv.index("--input-configs")
        folder = argv[at + 1] if at + 1 < len(argv) else ""
    return controllers, folder


def after_update(argv: list[str]) -> int:
    """`--after-update PID`: the launcher that put this (new) launcher.exe in place (backend/updater.py relaunch); 0 when absent."""
    if "--after-update" not in argv:
        return 0
    at = argv.index("--after-update")
    try:
        return int(argv[at + 1])
    except (IndexError, ValueError):
        return -1


def update_and_play(argv: list[str]) -> int:
    """`--update-and-play PID`: the game's Options > Check for Updates > Yes (it closes itself, PID): update, then start the game; 0 when
    absent."""
    if "--update-and-play" not in argv:
        return 0
    at = argv.index("--update-and-play")
    try:
        return int(argv[at + 1])
    except (IndexError, ValueError):
        return -1


def main() -> int:
    updated_from = after_update(sys.argv[1:])
    play_after = update_and_play(sys.argv[1:])
    if updated_from:
        from backend.updater import wait_for_process
        wait_for_process(updated_from)  # the old launcher still holds the single-instance lock until it has ended
    services = Services.create()
    from gui.error_report import install as report_errors
    report_errors(services.paths.logs)  # an unexpected error is logged and shown, not the end of the launcher (gui/error_report.py)
    if updated_from:
        from backend.updater import Updater
        Updater.for_services(services).finish_after_update()
    controllers, input_configs = requested_page(sys.argv[1:])
    message = (f"update-and-play|{play_after}" if play_after else "controllers|" + input_configs if controllers else "show").encode("utf-8")
    if sys.platform == "win32":
        try:
            import ctypes

            ctypes.windll.shell32.SetCurrentProcessExplicitAppUserModelID("Skate3CommunityEdition.Launcher")
        except (AttributeError, OSError):
            pass
    app = QApplication(sys.argv); app.setApplicationName("Skate 3 Community Edition"); app.setQuitOnLastWindowClosed(False)
    from gui.widgets import WheelGuard  # the wheel scrolls pages smoothly and never changes a box under the mouse on the way
    wheel_guard = WheelGuard(app); app.installEventFilter(wheel_guard)
    configure_application_theme(app, services.paths.resources)
    app.setWindowIcon(QIcon(str(services.paths.resources / "assets" / "branding" / "logo_orange.png")))
    lock_path = services.paths.data / "gui-instance.lock"
    lock = QLockFile(str(lock_path)); lock.setStaleLockTime(10_000)
    server_name = "Skate3CommunityEdition-" + hashlib.sha1(str(services.paths.root).encode("utf-8")).hexdigest()[:12]
    if not lock.tryLock(100):
        socket = QLocalSocket(); socket.connectToServer(server_name)
        if socket.waitForConnected(500):
            socket.write(message); socket.flush(); socket.waitForBytesWritten(500); return 0
        lock.removeStaleLockFile()
        if not lock.tryLock(100):
            try: lock_path.unlink(missing_ok=True)
            except OSError: return 1
            if not lock.tryLock(100): return 1
    from gui.main_window import MainWindow
    window = MainWindow(services)
    window.start_discord_status(); app.aboutToQuit.connect(window.stop_discord_status)  # "In the launcher" on Discord
    QLocalServer.removeServer(server_name)
    server = QLocalServer(window); server.listen(server_name)
    def activate_existing() -> None:
        connection = server.nextPendingConnection()
        if connection:
            connection.waitForReadyRead(200); text = bytes(connection.readAll()).decode("utf-8", "replace")
            if text.startswith("controllers"): window.show_controllers(text.partition("|")[2] or None)
            elif text.startswith("update-and-play"): window.update_and_play(int(text.partition("|")[2] or 0))  # (the game asked a running launcher)
            else: window.show_and_raise()
            connection.disconnectFromServer()
    server.newConnection.connect(activate_existing)
    # No setup wizard (user, 2026-12-01: "remove this when the game doesnt find a gamedata folder"): the launcher takes the game
    # beside it (Services.create: bundled_game.restore + adopt_bundled_game); without one it opens anyway and Settings > Game
    # executable picks it.
    window.show()
    if controllers: window.show_controllers(input_configs or None)
    else:
        from gui.first_launch import FirstLaunchDialog, needs_first_launch
        game_dir = needs_first_launch(services)  # a game folder with gamedata\: the first start, or its disc image / TU3 is missing
        if game_dir is not None:
            FirstLaunchDialog(services, game_dir, window).exec_(); window.refresh()
        if play_after: window.update_and_play(play_after)  # ==== update check ==== the game's Check for Updates > Yes
        elif updated_from and "--play" in sys.argv[1:]: window.launch_game()  # (the new launcher, after that update: back into the game)
        else: window.start_update_check(after_update=bool(updated_from))  # Settings > Launch > Automatic updates (gui/update_dialog.py)
    try: return app.exec_()
    except Exception: logging.exception("Unhandled GUI failure"); return 1


if __name__ == "__main__":
    try: code = main()
    except Exception:
        logging.exception("Fatal launcher startup failure"); raise
    raise SystemExit(code)
