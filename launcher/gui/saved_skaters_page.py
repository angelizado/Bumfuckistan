"""The Saved Skaters page: the game's Swap Skater setups with their card photos; one exported as a .sceskater (with the cosmetics packs
it wears items of), one imported (its packs installed and enabled here), or one removed (to the Recycle Bin, after asking).
backend/saved_skaters.py."""
from __future__ import annotations

import shutil
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QFile, QProcess, QSize, Qt, QTimer
from PyQt5.QtGui import QColor, QIcon, QImage, QPixmap
from PyQt5.QtWidgets import (QFileDialog, QHBoxLayout, QLabel, QListView, QListWidget, QListWidgetItem, QMessageBox, QPushButton, QVBoxLayout,
                             QWidget)

from backend import saved_skaters
from backend.errors import LauncherError


class SavedSkatersPage(QWidget):
    def __init__(self, executable: Callable[[], str], mods: Path, install: Callable[[Path], str], enable: Callable[[str], None], work: Path):
        super().__init__()
        self.executable = executable; self.mods = mods; self.install = install; self.enable = enable; self.work = work
        self.process: QProcess | None = None; self.run: saved_skaters.PacksRun | None = None; self.timed_out = False
        self.exporting: tuple[saved_skaters.SavedSkater, Path] | None = None
        self.last_folder = Path.home()
        layout = QVBoxLayout(self); layout.setContentsMargins(24, 20, 24, 20); layout.setSpacing(8)
        title = QLabel("Saved Skaters"); title.setStyleSheet("font-size: 22px; font-weight: 700;")
        about = QLabel("Your Swap Skater setups (Career > Edit Skaters > Swap Skater). Export one to share it: the file carries the "
                       "custom cosmetics packs the skater uses. Import one to add it to your Swap Skaters, with its packs installed "
                       "and enabled. Remove takes one off the list (to the Recycle Bin).")
        about.setWordWrap(True); about.setObjectName("settingDescription")
        layout.addWidget(title); layout.addWidget(about); layout.addSpacing(8)
        self.list = QListWidget(); self.list.setViewMode(QListView.IconMode); self.list.setResizeMode(QListView.Adjust)
        self.list.setMovement(QListView.Static); self.list.setIconSize(QSize(96, 192)); self.list.setGridSize(QSize(132, 236))
        self.list.setWordWrap(True); self.list.setSpacing(6)
        self.list.itemSelectionChanged.connect(self._selection)
        layout.addWidget(self.list, 1)
        self.export_button = QPushButton("Export…"); self.export_button.clicked.connect(self.choose_export); self.export_button.setEnabled(False)
        self.import_button = QPushButton("Import…"); self.import_button.clicked.connect(self.choose_import)
        self.remove_button = QPushButton("Remove…"); self.remove_button.clicked.connect(self.choose_remove); self.remove_button.setEnabled(False)
        self.refresh_button = QPushButton("Refresh"); self.refresh_button.clicked.connect(self.refresh)
        buttons = QHBoxLayout(); buttons.addWidget(self.export_button); buttons.addWidget(self.import_button); buttons.addWidget(self.remove_button)
        buttons.addStretch(1)
        buttons.addWidget(self.refresh_button)
        layout.addLayout(buttons)
        self.status = QLabel(""); self.status.setWordWrap(True); self.status.setObjectName("settingDescription")
        layout.addWidget(self.status)
        self.timer = QTimer(self); self.timer.setSingleShot(True); self.timer.timeout.connect(self._timed_out)

    def folder(self) -> Path:
        return saved_skaters.setups_folder(Path(self.executable()))

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self.refresh()

    def refresh(self) -> None:
        selected = self._selected().id if self._selected() else ""
        self.list.clear()
        skaters = saved_skaters.list_setups(self.folder()) if self.executable() else []
        for skater in skaters:
            item = QListWidgetItem(skater.name or skater.id); item.setData(Qt.UserRole, skater); item.setToolTip(skater.id)
            item.setTextAlignment(Qt.AlignHCenter | Qt.AlignTop)
            if skater.photo:
                width, height, rgba = skater.photo
                item.setIcon(QIcon(QPixmap.fromImage(QImage(rgba, width, height, width * 4, QImage.Format_RGBA8888).copy())))
            else:  # no card photo (a setup saved before one was taken, a CFSS import): a blank card keeps the grid in line
                blank = QPixmap(128, 256); blank.fill(QColor(29, 32, 38)); item.setIcon(QIcon(blank))
            self.list.addItem(item)
            if skater.id == selected: item.setSelected(True)
        if not skaters and not self.status.text():
            self.status.setText("No saved skaters yet: save one in the game (Swap Skater > Save Current Skater), or import one.")
        self._selection()

    def _selected(self) -> saved_skaters.SavedSkater | None:
        items = self.list.selectedItems()
        return items[0].data(Qt.UserRole) if items else None

    def _selection(self) -> None:
        self.export_button.setEnabled(self._selected() is not None and self.process is None)
        self.remove_button.setEnabled(self._selected() is not None and self.process is None)

    # ---- export: the game names the packs, then the file is written
    def choose_export(self) -> None:
        skater = self._selected()
        if skater is None or self.process is not None: return
        default = self.last_folder / f"{skater.name or skater.id}{saved_skaters.EXTENSION}"
        path, _ = QFileDialog.getSaveFileName(self, "Export a saved skater", str(default), f"Saved skaters (*{saved_skaters.EXTENSION})")
        if path: self.export_to(skater, Path(path))

    def export_to(self, skater: saved_skaters.SavedSkater, out: Path) -> None:
        if out.suffix.lower() != saved_skaters.EXTENSION: out = out.with_name(out.name + saved_skaters.EXTENSION)
        self.last_folder = out.parent
        try:
            run = saved_skaters.packs_run(Path(self.executable()), skater.path, self.mods, self.work)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not exported: {exc}"); return
        self.run = run; self.exporting = (skater, out); self.timed_out = False
        self.export_button.setEnabled(False); self.import_button.setEnabled(False); self.remove_button.setEnabled(False)
        self.status.setText(f"Exporting {skater.name} … (the game checks which cosmetics packs it uses)")
        self.process = QProcess(self); self.process.setWorkingDirectory(str(run.cwd))
        self.process.finished.connect(self._finished)
        self.process.start(run.command[0], run.command[1:])
        self.timer.start(saved_skaters.TIMEOUT_MS)

    def _finished(self, code: int, _status: object = None) -> None:
        self.timer.stop()
        run, exporting = self.run, self.exporting
        self.process = None; self.run = None; self.exporting = None; self.import_button.setEnabled(True)
        if run is None or exporting is None: return
        skater, out = exporting
        try:
            if self.timed_out: raise LauncherError("the game took too long and was stopped.")
            packs, unknown = saved_skaters.read_packs_report(run, code)
            held = saved_skaters.export(skater, packs, self.mods, out)
            text = f"Exported {skater.name} to {out}"
            text += f" with {len(held)} cosmetics pack(s): {', '.join(held)}." if held else " (no custom cosmetics)."
            if unknown: text += f"\n{unknown} custom item(s) it holds are from packs not installed here: they are not in the file."
        except (LauncherError, OSError, ValueError) as exc:
            text = f"Not exported: {exc}"
        finally:
            shutil.rmtree(run.work, ignore_errors=True)
        self.status.setText(text); self._selection()

    def _timed_out(self) -> None:
        if self.process is not None:
            self.timed_out = True
            self.process.kill()

    # ---- import
    def choose_import(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Import a saved skater", str(self.last_folder),
                                              f"Saved skaters (*{saved_skaters.EXTENSION});;All files (*)")
        if path: self.import_file(Path(path))

    def import_file(self, path: Path) -> None:
        if self.process is not None: return
        self.last_folder = path.parent
        if not self.executable():
            self.status.setText("Not imported: set the game (skate 3.exe) on the Settings page first."); return
        try:
            result = saved_skaters.import_skater(path, self.folder(), self.install, self.enable)
        except (LauncherError, OSError, ValueError) as exc:
            self.status.setText(f"Not imported: {exc}"); return
        text = f"Imported {result.name} as {result.setup.stem}: it is in Swap Skater."
        if result.installed: text += f"\nInstalled and enabled: {', '.join(result.installed)} (in Edit Skater from the next launch)."
        if result.kept: text += f"\nAlready installed (kept, enabled): {', '.join(result.kept)}."
        self.status.setText(text); self.refresh()

    # ---- remove (user 2026-12-15: "Allow the user to remove a skater in the launcher too"): the file to the Recycle Bin; where there
    # is none (QFile.moveToTrash fails), deleted only on a second yes. Its cosmetics packs stay installed (Mods removes those).
    trash = staticmethod(lambda path: QFile.moveToTrash(path)[0])

    def choose_remove(self) -> None:
        skater = self._selected()
        if skater is None or self.process is not None: return
        if QMessageBox.question(self, "Remove a saved skater", f"Remove {skater.name or skater.id} from your saved skaters?\n\nIt goes to the "
                                "Recycle Bin. The cosmetics packs it uses stay installed.", QMessageBox.Yes | QMessageBox.No,
                                QMessageBox.No) != QMessageBox.Yes: return
        self.remove(skater)

    def remove(self, skater: saved_skaters.SavedSkater) -> None:
        name = skater.name or skater.id
        try:
            if self.trash(str(skater.path)):
                text = f"Removed {name}: it is in the Recycle Bin."
            elif QMessageBox.question(self, "Remove a saved skater", f"{name} cannot go to the Recycle Bin here. Delete it for good?\n\n"
                                      "This cannot be undone.", QMessageBox.Yes | QMessageBox.No, QMessageBox.No) == QMessageBox.Yes:
                skater.path.unlink(); text = f"Removed {name} (deleted)."
            else:
                text = f"{name} was not removed."
        except OSError as exc:
            text = f"Not removed: {exc}"
        self.status.setText(text); self.refresh()

