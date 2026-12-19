"""The Reel page: the game's demos and saved replays (as skate.Reel > My Replays lists them), demos marked with the red recording dot;
one exported as a .s3demo, renamed, removed (to the Recycle Bin, after asking) or rendered to a video by the game, hidden.
backend/reel.py."""
from __future__ import annotations

import datetime
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QFile, QProcess, QSize, Qt
from PyQt5.QtGui import QColor, QIcon, QImage, QPainter, QPixmap
from PyQt5.QtWidgets import (QAbstractItemView, QFileDialog, QHBoxLayout, QHeaderView, QInputDialog, QLabel, QLineEdit, QMessageBox,
                             QPushButton, QTreeWidget, QTreeWidgetItem, QVBoxLayout, QWidget)

from backend import reel
from backend.errors import LauncherError


THUMB = QSize(96, 54)  # the game's 320 x 180 picture, shrunk


def demo_icon(size: int = 16, demo: bool = True, thumb: bytes = b"") -> QIcon:
    """The item's picture (the frame the game grabbed when it saved it; a dark tile without one) with the game's My Replays mark for a
    demo in its top left corner (reel_card_texture): a red dot in a white ring. `size`: the dot's."""
    pixmap = QPixmap(THUMB); pixmap.fill(QColor(29, 32, 38))
    picture = QImage.fromData(thumb, "JPG") if thumb else QImage()
    painter = QPainter(pixmap); painter.setRenderHint(QPainter.Antialiasing); painter.setRenderHint(QPainter.SmoothPixmapTransform)
    if not picture.isNull():
        painter.drawImage(pixmap.rect(), picture)
    if demo:
        painter.setPen(Qt.NoPen)
        painter.setBrush(QColor(255, 255, 255)); painter.drawEllipse(4, 4, size - 2, size - 2)
        inset = round(size * 0.2)
        painter.setBrush(QColor(224, 48, 42)); painter.drawEllipse(3 + inset, 3 + inset, size - 2 * inset, size - 2 * inset)
    painter.end()
    icon = QIcon(pixmap); icon.addPixmap(pixmap, QIcon.Selected)  # (not tinted into the selection's colour)
    return icon


class ReelPage(QWidget):
    def __init__(self, executable: Callable[[], str], work: Path):
        super().__init__()
        self.executable = executable; self.work = work
        self.process: QProcess | None = None; self.run: reel.RenderRun | None = None
        self.rendering: reel.ReelItem | None = None; self.output = ""; self.cancelled = False
        self.last_folder = Path.home()
        layout = QVBoxLayout(self); layout.setContentsMargins(24, 20, 24, 20); layout.setSpacing(8)
        title = QLabel("Reel"); title.setStyleSheet("font-size: 22px; font-weight: 700;")
        about = QLabel("Your demos (F9 / F10 in the game) and saved replays (the Replay Editor's Save Replay), newest first, as the game's "
                       "Create > skate.Reel > My Replays shows them. Demos have the red dot. Export a demo to share it, rename or remove one "
                       "(to the Recycle Bin), or render one to a video: the game draws it out of sight into gamedata\\videos.")
        about.setWordWrap(True); about.setObjectName("settingDescription")
        layout.addWidget(title); layout.addWidget(about); layout.addSpacing(8)
        self.list = QTreeWidget(); self.list.setColumnCount(4); self.list.setHeaderLabels(["Name", "Map", "Length", "Saved"])
        self.list.setRootIsDecorated(False); self.list.setUniformRowHeights(True); self.list.setIconSize(THUMB)
        self.list.setSelectionMode(QAbstractItemView.SingleSelection); self.list.setAlternatingRowColors(False)
        header = self.list.header(); header.setStretchLastSection(False); header.setSectionResizeMode(0, QHeaderView.Stretch)
        for column in (1, 2, 3): header.setSectionResizeMode(column, QHeaderView.ResizeToContents)
        self.list.itemSelectionChanged.connect(self._selection)
        layout.addWidget(self.list, 1)
        self.export_button = QPushButton("Export Demo…"); self.export_button.clicked.connect(self.choose_export)
        self.rename_button = QPushButton("Rename…"); self.rename_button.clicked.connect(self.choose_rename)
        self.delete_button = QPushButton("Delete…"); self.delete_button.clicked.connect(self.choose_delete)
        self.render_button = QPushButton("Render"); self.render_button.clicked.connect(self.render_or_cancel)
        self.refresh_button = QPushButton("Refresh"); self.refresh_button.clicked.connect(self.refresh)
        buttons = QHBoxLayout()
        for button in (self.export_button, self.rename_button, self.delete_button, self.render_button): buttons.addWidget(button)
        buttons.addStretch(1); buttons.addWidget(self.refresh_button)
        layout.addLayout(buttons)
        self.status = QLabel(""); self.status.setWordWrap(True); self.status.setObjectName("settingDescription")
        self.status.setTextInteractionFlags(Qt.TextSelectableByMouse)
        layout.addWidget(self.status)
        self._selection()

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self.refresh()

    def refresh(self) -> None:
        selected = self._selected().path if self._selected() else None
        self.list.clear()
        items = reel.list_items(*reel.folders(Path(self.executable()))[:2]) if self.executable() else []
        for entry in items:
            saved = datetime.datetime.fromtimestamp(entry.written).strftime("%Y-%m-%d %H:%M")
            row = QTreeWidgetItem([entry.name, entry.map or "-", reel.length_text(entry.seconds) or "-", saved])
            row.setIcon(0, demo_icon(16, entry.demo, entry.thumb)); row.setData(0, Qt.UserRole, entry)
            kind = "Demo" if entry.demo else "Saved replay"
            row.setToolTip(0, f"{kind}: {entry.path}" + (f" (in {entry.folder})" if entry.folder else ""))
            self.list.addTopLevelItem(row)
            if entry.path == selected: row.setSelected(True)
        if not items and not self.status.text():
            self.status.setText("No demos or saved replays yet: press F9 / F10 while skating, or Save Replay in the Replay Editor.")
        self._selection()

    def _selected(self) -> reel.ReelItem | None:
        rows = self.list.selectedItems()
        return rows[0].data(0, Qt.UserRole) if rows else None

    def _selection(self) -> None:
        picked = self._selected() is not None
        busy = self.process is not None
        for button in (self.export_button, self.rename_button, self.delete_button): button.setEnabled(picked and not busy)
        self.render_button.setEnabled(busy or picked)
        self.render_button.setText("Cancel Render" if busy else "Render")

    # ---- export: the demo itself, or a saved replay's ride (its clip.s3demo)
    def choose_export(self) -> None:
        entry = self._selected()
        if entry is None: return
        path, _ = QFileDialog.getSaveFileName(self, "Export a demo", str(self.last_folder / f"{entry.name}{reel.DEMO}"), f"Demos (*{reel.DEMO})")
        if path: self.export_to(entry, Path(path))

    def export_to(self, entry: reel.ReelItem, out: Path) -> None:
        self.last_folder = out.parent
        try:
            written = reel.export_demo(entry, out)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not exported: {exc}"); return
        self.status.setText(f"Exported {entry.name} to {written}" + ("" if entry.demo else " (the saved replay's demo)."))

    # ---- rename: the game's Rename Demo rule (backend/reel.py clean_name)
    def choose_rename(self) -> None:
        entry = self._selected()
        if entry is None: return
        typed, ok = QInputDialog.getText(self, "Rename", "New name:", QLineEdit.Normal, entry.name)
        if ok: self.rename_to(entry, typed)

    def rename_to(self, entry: reel.ReelItem, typed: str) -> None:
        try:
            target = reel.rename(entry, typed)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not renamed: {exc}"); return
        self.status.setText(f"Renamed {entry.name} to {target.stem}.")
        self.refresh()
        for i in range(self.list.topLevelItemCount()):
            if self.list.topLevelItem(i).data(0, Qt.UserRole).path == target: self.list.topLevelItem(i).setSelected(True)

    # ---- delete: to the Recycle Bin; where there is none (QFile.moveToTrash fails), deleted only on a second yes
    trash = staticmethod(lambda path: QFile.moveToTrash(path)[0])

    def choose_delete(self) -> None:
        entry = self._selected()
        if entry is None: return
        kind = "demo" if entry.demo else "saved replay"
        if QMessageBox.question(self, "Delete", f"Delete the {kind} {entry.name}?\n\nIt goes to the Recycle Bin.",
                                QMessageBox.Yes | QMessageBox.No, QMessageBox.No) != QMessageBox.Yes: return
        self.delete(entry)

    def delete(self, entry: reel.ReelItem) -> None:
        try:
            if self.trash(str(entry.path)):
                text = f"Deleted {entry.name}: it is in the Recycle Bin."
            elif QMessageBox.question(self, "Delete", f"{entry.name} cannot go to the Recycle Bin here. Delete it for good?\n\n"
                                      "This cannot be undone.", QMessageBox.Yes | QMessageBox.No, QMessageBox.No) == QMessageBox.Yes:
                entry.path.unlink(); text = f"Deleted {entry.name} (for good)."
            else:
                text = f"{entry.name} was not deleted."
        except OSError as exc:
            text = f"Not deleted: {exc}"
        self.status.setText(text); self.refresh()

    # ---- render: the game, hidden, draws the video (Render Video's defaults); its progress lines drive the status, Cancel stops it
    def render_or_cancel(self) -> None:
        if self.process is not None:
            self.cancelled = True; self.process.write(b"cancel\n")
            self.status.setText(f"Cancelling the render of {self.rendering.name if self.rendering else 'the video'}…"); return
        entry = self._selected()
        if entry is not None: self.render(entry)

    def render(self, entry: reel.ReelItem) -> None:
        try:
            run = reel.render_run(Path(self.executable()), entry, self.work)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not rendered: {exc}"); return
        self.run = run; self.rendering = entry; self.output = ""; self.cancelled = False
        self.status.setText(f"Rendering {entry.name} ({reel.RENDER_SIZE} at {reel.RENDER_FPS} fps)… the game is starting, out of sight.")
        self.process = QProcess(self); self.process.setWorkingDirectory(str(run.cwd))
        self.process.setProcessChannelMode(QProcess.MergedChannels)
        self.process.readyReadStandardOutput.connect(self._output)
        self.process.finished.connect(self._finished)
        self.process.start(run.command[0], run.command[1:])
        self._selection()

    def _output(self) -> None:
        if self.process is None or self.rendering is None: return
        self.output += bytes(self.process.readAllStandardOutput()).decode("utf-8", "replace")
        lines = self.output.splitlines()
        done = next((p for p in map(reel.progress, reversed(lines)) if p is not None), None)
        if done is not None and not self.cancelled: self.status.setText(f"Rendering {self.rendering.name}… {done} %")
        self.output = "\n".join(lines[-20:]) + "\n"  # (only the last lines matter)

    def _finished(self, code: int, _status: object = None) -> None:
        self._output()
        run, entry = self.run, self.rendering
        self.process = None; self.run = None; self.rendering = None
        if run is None or entry is None: return
        reel.finish(run)
        if self.cancelled:
            text = f"Render of {entry.name} cancelled: nothing was kept."
        elif code == 0 and run.video.is_file():
            text = f"Video saved: {run.video}"
        else:
            text = f"Not rendered (the game ended with code {code}). Its log is gamedata\\last_run.log beside skate 3.exe."
        self.status.setText(text); self._selection()
