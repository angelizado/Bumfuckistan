"""The Cosmetic Builder page (developer mode, Settings > Developer): a cosmetics pack from your images and a form, checked as
the launcher checks any pack, exported as an .sce or installed here, and previewed by the game itself (backend/cosmetic_builder.py)."""
from __future__ import annotations

import logging
import shutil
import tempfile
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QProcess, QRect, QSize, Qt, QTimer, pyqtSignal
from PyQt5.QtGui import QPixmap
from PyQt5.QtWidgets import (QComboBox, QFileDialog, QFormLayout, QFrame, QHBoxLayout, QLabel, QLineEdit, QListWidget, QListWidgetItem,
                             QMenu, QMessageBox, QPlainTextEdit, QPushButton, QScrollArea, QSizePolicy, QSlider, QTabWidget, QVBoxLayout,
                             QWidget)

from backend import cosmetic_builder as cb
from backend.cosmetics import IMAGE_SUFFIXES
from backend.errors import LauncherError
from .controllers_page import _flow  # boxes that wrap onto the next line (the Controllers page's FlowLayout)

IMAGE_FILTER = "Images (*.png *.jpg *.jpeg)"
log = logging.getLogger(__name__)


class ImageSlot(QFrame):
    """One picture of the pack: drop a file on it or click it to pick one; right click (or the x) clears it."""
    changed = pyqtSignal(str)

    def __init__(self, label: str, hint: str = "", png_only: bool = False):
        super().__init__()
        self.path = ""; self.png_only = png_only; self.setObjectName("imageSlot"); self.setAcceptDrops(True)
        self.setCursor(Qt.PointingHandCursor); self.setToolTip(hint or f"Drop an image here or click to pick one: {label}")
        self.setStyleSheet("#imageSlot { border: 1px dashed #4a5357; border-radius: 6px; background: #14181a; }"
                           "#imageSlot[filled=\"true\"] { border: 1px solid #e87722; }")
        layout = QVBoxLayout(self); layout.setContentsMargins(6, 6, 6, 6); layout.setSpacing(4)
        self.picture = QLabel("drop image"); self.picture.setAlignment(Qt.AlignCenter); self.picture.setFixedSize(QSize(104, 104))
        self.picture.setStyleSheet("color: #6c777c;")
        top = QHBoxLayout(); title = QLabel(label); title.setStyleSheet("font-weight: 600;")
        self.clear_button = QPushButton("×"); self.clear_button.setFixedSize(20, 20); self.clear_button.setToolTip("Clear")
        self.clear_button.setStyleSheet("QPushButton { padding: 0; min-width: 0; min-height: 0; font-size: 14px; font-weight: 700; }")
        self.clear_button.clicked.connect(lambda: self.set_path("", emit=True))
        top.addWidget(title, 1); top.addWidget(self.clear_button)
        layout.addLayout(top); layout.addWidget(self.picture, 0, Qt.AlignCenter)
        self.name = QLabel(""); self.name.setStyleSheet("color: #8a969b; font-size: 11px;"); self.name.setMaximumWidth(116)
        layout.addWidget(self.name)
        self.set_path("")

    def set_path(self, path: str, emit: bool = False) -> None:
        self.path = path
        self.setProperty("filled", bool(path)); self.style().unpolish(self); self.style().polish(self)
        self.clear_button.setVisible(bool(path))
        if path and (pixmap := QPixmap(path)) and not pixmap.isNull():
            self.picture.setPixmap(pixmap.scaled(self.picture.size(), Qt.KeepAspectRatio, Qt.SmoothTransformation))
            self.name.setText(Path(path).name); self.name.setToolTip(path)
        else:
            self.picture.setPixmap(QPixmap()); self.picture.setText("drop image" if not path else "unreadable"); self.name.setText("")
        if emit: self.changed.emit(path)

    def _accepts(self, path: str) -> bool:
        suffix = Path(path).suffix.casefold()
        return suffix == ".png" if self.png_only else suffix in IMAGE_SUFFIXES

    def mousePressEvent(self, event) -> None:
        if event.button() == Qt.RightButton:
            self.set_path("", emit=True); return
        path, _ = QFileDialog.getOpenFileName(self, "Pick an image", str(Path(self.path).parent) if self.path else "",
                                              "PNG (*.png)" if self.png_only else IMAGE_FILTER)
        if path: self.set_path(path, emit=True)

    def dragEnterEvent(self, event) -> None:
        urls = event.mimeData().urls()
        if urls and urls[0].isLocalFile() and self._accepts(urls[0].toLocalFile()): event.acceptProposedAction()
        else: event.ignore()

    def dropEvent(self, event) -> None:
        self.set_path(event.mimeData().urls()[0].toLocalFile(), emit=True); event.acceptProposedAction()


class CosmeticBuilderPage(QWidget):
    """`executable` gives the game the launcher is set to; `install` installs a pack folder and enables it (the Mods page's way)."""

    def __init__(self, executable: Callable[[], str], install: Callable[[Path], str], work_root: Path):
        super().__init__()
        self.executable, self.install_folder, self.work_root = executable, install, work_root
        self.pack = cb.BuilderPack(name="My Cosmetics", items=[cb.BuilderItem(name="My Shirt")])
        self.current = 0; self.loading = False; self.project_path: Path | None = None
        self.process: QProcess | None = None; self.preview_item = -1
        self.preview_pixmaps: list[QPixmap] = []
        self._build()
        self.check_timer = QTimer(self); self.check_timer.setSingleShot(True); self.check_timer.setInterval(300)
        self.check_timer.timeout.connect(self.run_check)
        self.load_pack_into_form()

    # ---------------------------------------------------------------- layout
    # The page fits the launcher's window at full size (user, 2026-11-29: "cosmetic tools is completly broken with the smaller
    # UI", once only the Controllers page scaled itself): the pack column and the item editor scroll instead of squashing, the
    # editor's fields put their names above them when narrow, the picture slots wrap, and the preview is a third column only
    # when there is room for it; else the item editor and the preview are two tabs, Item and Preview (user: "make the render
    # preview a tab when scaled small").
    LEFT_WIDTH, EDITOR_MIN, PREVIEW_MIN, GAP = 270, 330, 300, 14

    def _scroll(self, content: QWidget) -> QScrollArea:
        scroll = QScrollArea(); scroll.setWidgetResizable(True); scroll.setFrameShape(QFrame.NoFrame)
        scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff); scroll.setWidget(content)
        scroll.setObjectName("builderScroll"); content.setObjectName("builderScrollBody")
        return scroll

    def _build(self) -> None:
        self.setObjectName("cosmeticBuilderPage")
        outer = QVBoxLayout(self); outer.setContentsMargins(30, 26, 30, 20); outer.setSpacing(12)
        head = QHBoxLayout(); head.setSpacing(8)
        title = QLabel("COSMETIC BUILDER"); title.setObjectName("builderTitle")
        head.addWidget(title); head.addStretch(1)
        self.file_button = QPushButton("File"); self.file_button.setObjectName("builderFileButton")
        menu = QMenu(self.file_button)
        for text, slot in (("New", self.new_pack), ("Open Pack…", self.open_pack), ("Open Project…", self.open_project),
                           ("Save Project…", self.save_project)):
            menu.addAction(text, slot)
        self.file_button.setMenu(menu); head.addWidget(self.file_button)
        for text, slot in (("Export .sce…", self.export_sce), ("Install && Enable", self.install)):
            button = QPushButton(text); button.clicked.connect(slot); head.addWidget(button)
            if text.startswith("Install"): button.setObjectName("primaryButton")
        outer.addLayout(head)
        self.body = QHBoxLayout(); self.body.setSpacing(self.GAP); outer.addLayout(self.body, 1)

        # left: the pack and its items
        left = QVBoxLayout(); left.setSpacing(8); left.setContentsMargins(0, 0, 8, 0)
        pack_form = QFormLayout(); pack_form.setLabelAlignment(Qt.AlignRight); pack_form.setRowWrapPolicy(QFormLayout.WrapLongRows)
        self.pack_name = QLineEdit(); self.pack_id = QLineEdit(); self.pack_id.setPlaceholderText("made from the name")
        self.pack_version = QLineEdit(); self.pack_author = QLineEdit(); self.pack_tags = QLineEdit(); self.pack_tags.setPlaceholderText("Cosmetics, Shirts")
        self.pack_description = QPlainTextEdit(); self.pack_description.setFixedHeight(64)
        for label, widget in (("Pack name", self.pack_name), ("Pack id", self.pack_id), ("Version", self.pack_version), ("Author", self.pack_author),
                              ("Tags", self.pack_tags), ("Description", self.pack_description)):
            pack_form.addRow(label, widget)
        left.addLayout(pack_form)
        self.pack_thumb = ImageSlot("Pack picture", "thumb.png: the launcher's picture of the pack (and a one-item pack's in Edit Skater)", png_only=True)
        left.addWidget(self.pack_thumb, 0, Qt.AlignLeft)
        left.addWidget(QLabel("Items"))
        self.item_list = QListWidget(); self.item_list.setMinimumHeight(110); left.addWidget(self.item_list, 1)
        item_buttons = QHBoxLayout(); item_buttons.setSpacing(6)
        for text, slot in (("Add", self.add_item), ("Duplicate", self.duplicate_item), ("Remove", self.remove_item)):
            button = QPushButton(text); button.clicked.connect(slot); item_buttons.addWidget(button)
        left.addLayout(item_buttons)
        left_host = QWidget(); left_host.setLayout(left)
        self.left_scroll = self._scroll(left_host); self.left_scroll.setFixedWidth(self.LEFT_WIDTH); self.body.addWidget(self.left_scroll)

        # middle: the selected item
        middle = QVBoxLayout(); middle.setSpacing(10); middle.setContentsMargins(0, 0, 8, 0)
        form = QFormLayout(); form.setLabelAlignment(Qt.AlignRight); form.setRowWrapPolicy(QFormLayout.WrapLongRows)
        form.setFieldGrowthPolicy(QFormLayout.AllNonFixedFieldsGrow)
        self.item_name = QLineEdit()
        self.item_model = QComboBox(); self.item_model.setEditable(True); self.item_model.setInsertPolicy(QComboBox.NoInsert)
        for alias, text in cb.model_choices(): self.item_model.addItem(f"{alias}  —  {text}", alias)
        self.item_model.setToolTip("An alias, the game's model name or its 0x id (skate3_cosmetics_tool list), or an item's code "
                                   "copied in Edit Skater (Ctrl+C on the item; fills Variant too)")
        self.item_category = QComboBox(); self.item_category.setEditable(True)
        for c in ("", "skateboard", "wheels", "trucks", "shirt", "buttonshirt", "hoodie", "jacket", "sweater", "pants", "shorts", "hat", "shoes", "socks"):
            self.item_category.addItem(c or "(from the model)", c)
        self.item_key = QLineEdit(); self.item_key.setPlaceholderText("optional: keeps a saved skater's item when you rename it")
        self.item_material = QLineEdit(); self.item_material.setPlaceholderText("optional 0x variant id")
        self.item_shading = QComboBox()
        for text, value in (("Auto (PBR when it has a map)", ""), ("PBR", "pbr"), ("Game's own shader", "game")): self.item_shading.addItem(text, value)
        self.item_normal = QComboBox(); self.item_normal.addItem("DirectX (green down)", "directx"); self.item_normal.addItem("OpenGL (green up)", "opengl")
        for combo in (self.item_model, self.item_category, self.item_shading, self.item_normal):  # long entries never widen the page
            combo.setSizeAdjustPolicy(QComboBox.AdjustToMinimumContentsLengthWithIcon); combo.setMinimumContentsLength(12)
        for label, widget in (("Name", self.item_name), ("Model", self.item_model), ("Category", self.item_category), ("Item id", self.item_key),
                              ("Variant", self.item_material), ("Shading", self.item_shading), ("Normal map", self.item_normal)):
            form.addRow(label, widget)
        middle.addLayout(form)
        self.slots: dict[str, ImageSlot] = {}
        slots = []
        for kind in cb.IMAGE_KINDS:
            slot = ImageSlot(cb.IMAGE_LABELS[kind]); slot.changed.connect(lambda path, k=kind: self.image_changed(k, path))
            self.slots[kind] = slot; slots.append(slot)
        middle.addWidget(_flow(*slots))  # as many across as fit
        self.check_label = QLabel(""); self.check_label.setWordWrap(True); self.check_label.setTextFormat(Qt.PlainText)
        middle.addWidget(self.check_label); middle.addStretch(1)
        middle_host = QWidget(); middle_host.setLayout(middle)
        self.editor_scroll = self._scroll(middle_host); self.editor_scroll.setMinimumWidth(self.EDITOR_MIN)
        self.tabs = QTabWidget(); self.tabs.setObjectName("builderTabs"); self.tabs.tabBar().setDrawBase(False); self.tabs.hide()
        self.body.addWidget(self.tabs, 1)  # a narrow page: Item / Preview tabs (_place_preview)
        self.body.addWidget(self.editor_scroll, 1)

        # right: the game's preview
        right = QVBoxLayout(); right.setSpacing(8); right.setContentsMargins(0, 0, 0, 0)
        right.addWidget(QLabel("Preview (rendered by the game)"))
        self.preview = QLabel("Render a preview to see the item\non the game's skater."); self.preview.setAlignment(Qt.AlignCenter)
        self.preview.setMinimumSize(260, 300); self.preview.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        self.preview.setStyleSheet("background: #0f1213; border-radius: 6px; color: #6c777c;")
        right.addWidget(self.preview, 1)
        self.turn = QSlider(Qt.Horizontal); self.turn.setRange(0, cb.PREVIEW_ANGLES - 1); self.turn.setEnabled(False)
        self.turn.valueChanged.connect(self.show_angle); right.addWidget(self.turn)
        buttons = QHBoxLayout()
        self.render_button = QPushButton("Render Preview"); self.render_button.clicked.connect(self.render_preview)
        self.thumbnail_button = QPushButton("Make Edit Skater Picture"); self.thumbnail_button.clicked.connect(self.make_thumbnail)
        self.thumbnail_button.setToolTip("The game renders the item worn and cut out on a transparent background, as its own Edit "
                                         "Skater pictures are, into the item's Edit Skater picture slot")
        buttons.addWidget(self.render_button, 1); buttons.addWidget(self.thumbnail_button, 1); right.addLayout(buttons)
        self.preview_status = QLabel(""); self.preview_status.setWordWrap(True); right.addWidget(self.preview_status)
        self.preview_host = QWidget(); self.preview_host.setLayout(right); self.preview_host.setMinimumWidth(self.PREVIEW_MIN)
        self.preview_beside = None  # where the preview is: None until the first resize, then beside (True) or in a tab (False)
        self._place_preview(True)

        for widget in (self.pack_name, self.pack_id, self.pack_version, self.pack_author, self.pack_tags, self.item_name, self.item_key, self.item_material):
            widget.textEdited.connect(self.form_changed)
        self.pack_description.textChanged.connect(self.form_changed)
        self.item_model.currentTextChanged.connect(self.form_changed)
        for combo in (self.item_category, self.item_shading, self.item_normal):
            combo.currentIndexChanged.connect(self.form_changed)
        self.item_category.currentTextChanged.connect(self.form_changed)
        self.pack_thumb.changed.connect(self.pack_thumb_changed)
        self.item_list.currentRowChanged.connect(self.select_item)

    # ---------------------------------------------------------------- form <-> pack
    def _combo_value(self, combo: QComboBox) -> str:
        text = combo.currentText().strip()
        index = combo.findText(text)
        if index >= 0 and combo.itemData(index) is not None: return str(combo.itemData(index))
        return text.split()[0] if text else ""

    def load_pack_into_form(self) -> None:
        self.loading = True
        p = self.pack
        self.pack_name.setText(p.name); self.pack_id.setText(p.id); self.pack_version.setText(p.version); self.pack_author.setText(p.author)
        self.pack_tags.setText(", ".join(p.tags)); self.pack_description.setPlainText(p.description); self.pack_thumb.set_path(p.thumb)
        self.item_list.clear()
        for item in p.items: self.item_list.addItem(QListWidgetItem(item.name or "(unnamed)"))
        self.loading = False
        self.current = min(self.current, len(p.items) - 1)
        self.item_list.setCurrentRow(max(self.current, 0)); self.select_item(self.item_list.currentRow())
        self.check_timer.start()

    def select_item(self, row: int) -> None:
        if row < 0 or row >= len(self.pack.items): return
        self.current = row; item = self.pack.items[row]; self.loading = True
        self.item_name.setText(item.name)
        index = self.item_model.findData(item.model)
        if index >= 0: self.item_model.setCurrentIndex(index)
        else: self.item_model.setEditText(item.model)
        index = self.item_category.findData(item.category)
        if index >= 0: self.item_category.setCurrentIndex(index)
        else: self.item_category.setEditText(item.category)
        for combo in (self.item_model, self.item_category):  # a long entry shows from its start in a narrow box
            combo.lineEdit().setCursorPosition(0)
        self.item_key.setText(item.key); self.item_material.setText(item.material)
        self.item_shading.setCurrentIndex(max(0, self.item_shading.findData(item.shading)))
        self.item_normal.setCurrentIndex(max(0, self.item_normal.findData(item.normal_format)))
        for kind, slot in self.slots.items(): slot.set_path(item.images.get(kind, ""))
        self.loading = False
        if self.preview_item != row: self.clear_preview()

    def form_changed(self, *_args) -> None:
        if self.loading: return
        p = self.pack
        p.name = self.pack_name.text(); p.id = self.pack_id.text().strip(); p.version = self.pack_version.text()
        p.author = self.pack_author.text(); p.description = self.pack_description.toPlainText()
        p.tags = [t.strip() for t in self.pack_tags.text().split(",") if t.strip()]
        self.pack_id.setPlaceholderText(p.pack_id)
        if 0 <= self.current < len(p.items):
            item = p.items[self.current]
            # an item code pasted from Edit Skater (Ctrl+C, developer mode): "0x<model>:0x<variant>" fills Model and Variant
            if (code := cb.split_item_code(self.item_model.currentText())) is not None:
                self.loading = True
                self.item_model.setEditText(code[0]); self.item_material.setText(code[1])
                self.loading = False
            item.name = self.item_name.text(); item.model = self._combo_value(self.item_model).casefold()
            item.category = self._combo_value(self.item_category); item.key = self.item_key.text().strip()
            item.material = self.item_material.text().strip()
            item.shading = str(self.item_shading.currentData() or ""); item.normal_format = str(self.item_normal.currentData() or "directx")
            if (row := self.item_list.item(self.current)) is not None: row.setText(item.name or "(unnamed)")
        self.check_timer.start()

    def image_changed(self, kind: str, path: str) -> None:
        if self.loading or not 0 <= self.current < len(self.pack.items): return
        images = self.pack.items[self.current].images
        if path: images[kind] = path
        else: images.pop(kind, None)
        if kind == "image" and path and not self.item_name.text().strip():  # a name from the first image
            self.item_name.setText(Path(path).stem.replace("_", " ").title()); self.form_changed()
        self.check_timer.start()

    def pack_thumb_changed(self, path: str) -> None:
        if not self.loading: self.pack.thumb = path; self.check_timer.start()

    def run_check(self) -> None:
        try:
            result, notes = cb.check(self.pack)
            lines = [f"✓ Ready: {len(result.items)} item(s) — " + "; ".join(f"{i.name}: {i.shading_label}" for i in result.items)]
            lines += [f"• {n}" for n in notes]
            self.check_label.setStyleSheet("color: #7bc47f;" if not notes else "color: #d9b45a;"); self.check_label.setText("\n".join(lines))
            return True
        except LauncherError as exc:
            self.check_label.setStyleSheet("color: #e06c5a;"); self.check_label.setText(f"✗ {exc}")
            return False
        # Anything else (an image that cannot be copied: OneDrive's online-only files, one another program holds, a full or
        # locked temp folder): said on the check line. Before 2026-12-08 it left this timer's slot and PyQt ended the launcher
        # (user: "when selecting the model the launcher always crashes for certain people").
        except Exception as exc:  # noqa: BLE001
            log.exception("Cosmetic Builder: the check could not run")
            self.check_label.setStyleSheet("color: #e06c5a;"); self.check_label.setText(f"✗ The check could not run: {exc}")
            return False

    # ---------------------------------------------------------------- items
    def add_item(self) -> None:
        self.pack.items.append(cb.BuilderItem(name=f"Item {len(self.pack.items) + 1}")); self.current = len(self.pack.items) - 1
        self.load_pack_into_form()

    def duplicate_item(self) -> None:
        if not 0 <= self.current < len(self.pack.items): return
        source = self.pack.items[self.current]
        copy = cb.BuilderItem(**{**source.__dict__, "images": dict(source.images), "name": f"{source.name} copy", "key": ""})
        self.pack.items.insert(self.current + 1, copy); self.current += 1; self.load_pack_into_form()

    def remove_item(self) -> None:
        if len(self.pack.items) <= 1 or not 0 <= self.current < len(self.pack.items): return
        del self.pack.items[self.current]; self.current = max(0, self.current - 1); self.load_pack_into_form()

    # ---------------------------------------------------------------- files
    def new_pack(self) -> None:
        self.pack = cb.BuilderPack(name="My Cosmetics", items=[cb.BuilderItem(name="My Shirt")]); self.current = 0; self.project_path = None
        self.load_pack_into_form()

    def open_pack(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Open a cosmetics pack", "", "Cosmetics packs (*.sce *.zip info.json)")
        if not path: return
        source = Path(path).parent if Path(path).name.casefold() == "info.json" else Path(path)
        try: self.pack = cb.open_pack(source, self.work_root / "opened")
        except (LauncherError, OSError, ValueError) as exc: QMessageBox.warning(self, "Open Pack", str(exc)); return
        self.current = 0; self.project_path = None; self.load_pack_into_form()

    def open_project(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Open a builder project", "", f"Cosmetic Builder projects (*{cb.PROJECT_SUFFIX})")
        if not path: return
        try: self.pack = cb.load_project(Path(path))
        except (OSError, ValueError, TypeError) as exc: QMessageBox.warning(self, "Open Project", str(exc)); return
        self.current = 0; self.project_path = Path(path); self.load_pack_into_form()

    def save_project(self) -> None:
        start = str(self.project_path or Path.home() / f"{self.pack.pack_id}{cb.PROJECT_SUFFIX}")
        path, _ = QFileDialog.getSaveFileName(self, "Save the builder project", start, f"Cosmetic Builder projects (*{cb.PROJECT_SUFFIX})")
        if not path: return
        if not path.endswith(cb.PROJECT_SUFFIX): path += cb.PROJECT_SUFFIX
        try: cb.save_project(self.pack, Path(path)); self.project_path = Path(path)
        except OSError as exc: QMessageBox.warning(self, "Save Project", str(exc))

    def export_sce(self) -> None:
        if not self.run_check(): QMessageBox.warning(self, "Export .sce", self.check_label.text()); return
        path, _ = QFileDialog.getSaveFileName(self, "Export the pack", str(Path.home() / f"{self.pack.pack_id}.sce"), "SCE packs (*.sce)")
        if not path: return
        try: cb.export_sce(self.pack, Path(path)); self.preview_status.setText(f"Exported {Path(path).name}.")
        except (LauncherError, OSError) as exc: QMessageBox.warning(self, "Export .sce", str(exc))

    def install(self) -> None:
        if not self.run_check(): QMessageBox.warning(self, "Install", self.check_label.text()); return
        scratch: Path | None = None
        try:
            self.work_root.mkdir(parents=True, exist_ok=True)
            scratch = Path(tempfile.mkdtemp(prefix="sce-builder-", dir=self.work_root))
            folder = cb.stage(self.pack, scratch / self.pack.pack_id)
            message = self.install_folder(folder)
            self.preview_status.setText(message)
        except (LauncherError, OSError) as exc: QMessageBox.warning(self, "Install", str(exc))
        except Exception as exc:  # noqa: BLE001 (the mods page's refresh after the install, say)
            log.exception("Cosmetic Builder: install"); QMessageBox.warning(self, "Install", f"The pack could not be installed: {exc}")
        finally:
            if scratch is not None: shutil.rmtree(scratch, ignore_errors=True)

    # ---------------------------------------------------------------- preview
    def clear_preview(self) -> None:
        self.preview_pixmaps = []; self.preview_item = -1; self.turn.setEnabled(False)
        self.preview.setPixmap(QPixmap()); self.preview.setText("Render a preview to see the item\non the game's skater.")

    def _run_game(self, make: Callable[..., cb.PreviewRun], message: str, finished: Callable[[cb.PreviewRun, int, int], None]) -> None:
        """One hidden game run at a time (the preview or the picture) for the selected item; `finished(run, item, exit code)`."""
        if self.process is not None: return
        if not self.run_check(): self.preview_status.setText(self.check_label.text()); return
        try: run = make(self.pack, Path(self.executable() or ""), self.current, self.work_root)
        except (LauncherError, OSError) as exc: self.preview_status.setText(str(exc)); return
        item = self.current
        self.process = QProcess(self); self.process.setWorkingDirectory(str(run.cwd))
        self.process.finished.connect(lambda code, _status: self._game_finished(run, item, code, finished))
        for button in (self.render_button, self.thumbnail_button): button.setEnabled(False)
        self.preview_status.setText(message)
        self.process.start(run.command[0], run.command[1:])

    def _game_finished(self, run: cb.PreviewRun, item: int, code: int, finished: Callable[[cb.PreviewRun, int, int], None]) -> None:
        self.process = None
        for button in (self.render_button, self.thumbnail_button): button.setEnabled(True)
        try: finished(run, item, code)
        finally: shutil.rmtree(run.work / "cosmetics", ignore_errors=True); shutil.rmtree(run.work / "profile", ignore_errors=True)

    @staticmethod
    def _run_failure(run: cb.PreviewRun, code: int) -> str:
        log = run.out / "preview.log"
        return log.read_text(encoding="utf-8", errors="replace").strip()[-400:] if log.is_file() else f"the game exited with code {code}"

    def render_preview(self) -> None:
        self._run_game(cb.preview_run, "The game is rendering the preview (it runs hidden)…", self._preview_finished)

    def make_thumbnail(self) -> None:
        """The game makes the item's Edit Skater picture (the item worn, cut out on a transparent background, as the game's own
        pictures are): it fills the item's Edit Skater picture slot (and the pack picture when that is empty)."""
        self._run_game(cb.thumbnail_run, "The game is making the Edit Skater picture (it runs hidden)…", self._thumbnail_finished)

    def _thumbnail_finished(self, run: cb.PreviewRun, item: int, code: int) -> None:
        made = cb.thumbnail_image(run)
        if made is None or not 0 <= item < len(self.pack.items):
            self.preview_status.setText(f"No picture: {self._run_failure(run, code)}"); return
        keep = self.work_root / "thumbnails" / f"{self.pack.pack_id}-{self.pack.items[item].stem(item)}-{run.work.name[-6:]}.png"
        try: keep.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(made, keep)
        except OSError as exc: self.preview_status.setText(f"The picture could not be kept: {exc}"); return
        self.pack.items[item].images["thumbnail"] = str(keep)
        filled_pack = not self.pack.thumb
        if filled_pack: self.pack.thumb = str(keep)
        if item == self.current: self.slots["thumbnail"].set_path(str(keep))
        if filled_pack: self.pack_thumb.set_path(str(keep))
        self.check_timer.start()
        self.preview_status.setText("Edit Skater picture made by the game" + (" (also the pack picture)." if filled_pack else "."))

    def _preview_finished(self, run: cb.PreviewRun, item: int, code: int) -> None:
        self.preview_item = item
        images = cb.preview_images(run)
        # Edit Skater frames the skater right of the middle (its menus are on the left): that part of the frame
        self.preview_pixmaps = [self._framed(QPixmap(str(p))) for p in images]
        if self.preview_pixmaps:
            self.turn.setRange(0, len(self.preview_pixmaps) - 1); self.turn.setEnabled(True); self.turn.setValue(0)
            self.show_preview_tab(); self.show_angle(0)
            self.preview_status.setText(f"{len(images)} views from the game. Drag the slider to turn the skater.")
        else:
            self.preview_status.setText(f"No preview: {self._run_failure(run, code)}")

    @staticmethod
    def _framed(pixmap: QPixmap) -> QPixmap:
        w, h = pixmap.width(), pixmap.height()
        return pixmap.copy(QRect(int(w * .25), 0, int(w * .70), h)) if w > h else pixmap

    def show_angle(self, index: int) -> None:
        if 0 <= index < len(self.preview_pixmaps):
            self.preview.setPixmap(self.preview_pixmaps[index].scaled(self.preview.size(), Qt.KeepAspectRatio, Qt.SmoothTransformation))

    def _place_preview(self, beside: bool) -> None:
        """The item editor and the preview side by side (a wide page), or as the Item and Preview tabs (a narrow one)."""
        if beside == self.preview_beside: return
        self.preview_beside = beside
        if beside:
            while self.tabs.count(): self.tabs.removeTab(0)  # the pages stay; they go back into the row
            self.tabs.hide()
            self.body.addWidget(self.editor_scroll, 1); self.body.addWidget(self.preview_host, 1)
            self.editor_scroll.show(); self.preview_host.show()
        else:
            self.body.removeWidget(self.editor_scroll); self.body.removeWidget(self.preview_host)
            self.tabs.addTab(self.editor_scroll, "Item"); self.tabs.addTab(self.preview_host, "Preview")
            self.tabs.show()

    def show_preview_tab(self) -> None:
        """A narrow page: bring the Preview tab to the front (a render finished)."""
        if not self.preview_beside: self.tabs.setCurrentWidget(self.preview_host)

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        m = self.layout().contentsMargins()
        room = self.width() - m.left() - m.right()
        self._place_preview(room >= self.LEFT_WIDTH + self.EDITOR_MIN + self.PREVIEW_MIN + 2 * self.GAP)
        self.show_angle(self.turn.value())
