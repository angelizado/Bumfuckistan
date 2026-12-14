"""The CFSS Importer page: an old RPCS3 skater package (.cfss) as a cosmetics pack (installed and enabled here) and a Swap Skater setup
named after the file (backend/cfss.py)."""
from __future__ import annotations

from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QProcess, QTimer
from PyQt5.QtWidgets import QFileDialog, QHBoxLayout, QLabel, QPushButton, QVBoxLayout, QWidget

from backend import cfss
from backend.errors import LauncherError


class CfssImporterPage(QWidget):
    def __init__(self, executable: Callable[[], str], install: Callable[[Path], str], work: Path):
        super().__init__()
        self.executable = executable; self.install = install; self.work = work
        self.process: QProcess | None = None; self.run: cfss.CfssRun | None = None; self.timed_out = False
        self.last_folder = Path.home()
        layout = QVBoxLayout(self); layout.setContentsMargins(24, 20, 24, 20); layout.setSpacing(8)
        title = QLabel("CFSS Importer"); title.setStyleSheet("font-size: 22px; font-weight: 700;")
        about = QLabel("Brings in a .cfss skater package from RPCS3: its textures become custom cosmetics (a pack installed and "
                       "enabled in Mods), and its player 1 skater becomes a Swap Skater with the file's name, wearing them "
                       "(Career > Edit Skaters > Swap Skater). Importing the same file again replaces both.")
        about.setWordWrap(True); about.setObjectName("settingDescription")
        layout.addWidget(title); layout.addWidget(about); layout.addSpacing(8)
        self.import_button = QPushButton("Import .cfss…"); self.import_button.clicked.connect(self.choose)
        buttons = QHBoxLayout(); buttons.addWidget(self.import_button); buttons.addStretch(1)
        layout.addLayout(buttons)
        self.status = QLabel(""); self.status.setWordWrap(True); self.status.setObjectName("settingDescription")
        layout.addWidget(self.status); layout.addStretch(1)
        self.timer = QTimer(self); self.timer.setSingleShot(True); self.timer.timeout.connect(self._timed_out)

    def choose(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Import a skater package", str(self.last_folder), "Skater packages (*.cfss);;All files (*)")
        if path: self.import_file(Path(path))

    def import_file(self, path: Path) -> None:
        if self.process is not None: return
        self.last_folder = path.parent
        try:
            self.work.mkdir(parents=True, exist_ok=True)
            run = cfss.import_run(Path(self.executable()), path, self.work)
        except (LauncherError, OSError) as exc:
            self.status.setText(str(exc)); return
        self.run = run; self.timed_out = False; self.import_button.setEnabled(False)
        self.status.setText(f"Importing {path.name} …")
        self.process = QProcess(self); self.process.setWorkingDirectory(str(run.cwd))
        self.process.finished.connect(self._finished)
        self.process.start(run.command[0], run.command[1:])
        self.timer.start(cfss.TIMEOUT_MS)

    def _finished(self, code: int, _status: object = None) -> None:
        self.timer.stop()
        run = self.run; self.process = None; self.import_button.setEnabled(True)
        if run is None: return
        try:
            ok, text = cfss.read_report(run, code)
            if self.timed_out: ok, text = False, "the game took too long and was stopped."
            if ok: text = f"Imported {text}.\n{self.install(run.pack)}"
            else: text = "Not imported: " + text
        except (LauncherError, OSError, ValueError) as exc:
            text = f"Not imported: {exc}"
        finally:
            cfss.finish(run)
        self.status.setText(text)

    def _timed_out(self) -> None:
        if self.process is not None:
            self.timed_out = True
            self.process.kill()
