from __future__ import annotations

from PyQt5.QtCore import QEasingCurve, QEvent, QObject, QPoint, QRectF, QSize, Qt, QVariantAnimation
from PyQt5.QtGui import QColor, QPainter, QPainterPath, QPixmap
from PyQt5.QtWidgets import (QAbstractItemView, QAbstractScrollArea, QAbstractSlider, QAbstractSpinBox, QApplication, QCheckBox,
                             QComboBox, QFrame, QHBoxLayout, QLabel, QScrollBar, QSizePolicy, QVBoxLayout, QWidget)

ACCENT = QColor("#ff7400")


class ToggleSwitch(QCheckBox):
    """An on / off switch (a QCheckBox underneath: isChecked, toggled). Drawn as a track and a knob, no text."""

    def __init__(self, checked: bool = False, parent: QWidget | None = None):
        super().__init__(parent)
        self.setChecked(checked)
        self.setCursor(Qt.PointingHandCursor)
        self.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)

    def sizeHint(self) -> QSize:  # noqa: N802 (Qt)
        return QSize(42, 24)

    def minimumSizeHint(self) -> QSize:  # noqa: N802 (Qt)
        return self.sizeHint()

    def hitButton(self, pos: QPoint) -> bool:  # noqa: N802 (Qt)
        return self.rect().contains(pos)

    def paintEvent(self, _event: object) -> None:  # noqa: N802 (Qt)
        painter = QPainter(self)
        paint_switch(painter, QRectF(self.rect()).adjusted(1, 1, -1, -1), self.isChecked(), self.isEnabled(),
                     self.underMouse() or self.hasFocus())
        painter.end()


def paint_switch(painter: QPainter, rect: QRectF, on: bool, enabled: bool = True, hot: bool = False) -> None:
    """The switch drawn in `rect` (also by the mod cards, gui/mod_cards.py)."""
    painter.save()
    painter.setRenderHint(QPainter.Antialiasing, True)
    track = QColor(ACCENT if on else QColor("#343e43"))
    if hot:
        track = track.lighter(112)
    if not enabled:
        track.setAlpha(90)
    painter.setPen(Qt.NoPen)
    painter.setBrush(track)
    radius = rect.height() / 2
    painter.drawRoundedRect(rect, radius, radius)
    knob = rect.height() - 6
    x = rect.right() - 3 - knob if on else rect.left() + 3
    painter.setBrush(QColor("#ffffff" if on else "#c6cdd2") if enabled else QColor("#70787e"))
    painter.drawEllipse(QRectF(x, rect.top() + 3, knob, knob))
    painter.restore()


class SettingsCard(QFrame):
    """A rounded box of setting rows with a thin line between them (the Settings tabs)."""

    def __init__(self, parent: QWidget | None = None):
        super().__init__(parent)
        self.setObjectName("settingsCard")
        self.rows = QVBoxLayout(self)
        self.rows.setContentsMargins(0, 0, 0, 0)
        self.rows.setSpacing(0)

    def add_row(self, row: QWidget) -> QWidget:
        if self.rows.count():
            line = QFrame()
            line.setObjectName("settingDivider")
            line.setFixedHeight(1)
            self.rows.addWidget(line)
        self.rows.addWidget(row)
        return row


def setting_row(title: str, text: str = "", editor: QWidget | None = None, below: bool = False, tooltip: str = "") -> QWidget:
    """One setting: its name and a line on what it does on the left, its control on the right (or under the text, `below`,
    for a wide one such as a path)."""
    row = QWidget()
    row.setObjectName("settingRow")
    outer = QVBoxLayout(row)
    outer.setContentsMargins(16, 12, 16, 12)
    outer.setSpacing(8)
    line = QHBoxLayout()
    line.setSpacing(18)
    words = QVBoxLayout()
    words.setSpacing(3)
    name = QLabel(title)
    name.setObjectName("settingName")
    if tooltip:
        name.setToolTip(tooltip)
    words.addWidget(name)
    if text:
        about = QLabel(text)
        about.setObjectName("settingDescription")
        about.setWordWrap(True)
        about.setMinimumWidth(1)
        about.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        words.addWidget(about)
    line.addLayout(words, 1)
    outer.addLayout(line)
    if editor is not None:
        if below:
            outer.addWidget(editor)
        else:
            line.addWidget(editor, 0, Qt.AlignRight | Qt.AlignVCenter)
    return row


def section_title(text: str) -> QLabel:
    label = QLabel(text.upper())
    label.setObjectName("settingsSectionTitle")
    return label


def filter_setting_rows(root: QWidget, query: str) -> int:
    """Settings search (user 2026-12-20: "add a search make it index everything"): under `root`, every setting row whose name,
    description, config key (its tooltip) or choices lack `query` is hidden, and so are the cards, section titles and section intros
    left empty. Returns how many rows match; an empty query shows everything again."""
    q = " ".join(query.split()).casefold()
    matched = 0
    for card in root.findChildren(SettingsCard):
        visible = 0
        for i in range(card.rows.count()):
            w = card.rows.itemAt(i).widget()
            if w is None:
                continue
            if w.objectName() == "settingDivider":
                w.setVisible(not q)
            elif w.objectName() == "settingRow":
                words = [label.text() + " " + label.toolTip() for label in w.findChildren(QLabel)]
                words += [box.itemText(k) for box in w.findChildren(QComboBox) for k in range(box.count())]
                hit = not q or q in " ".join(words).casefold()
                w.setVisible(hit)
                visible += hit
        card.setVisible(visible > 0)
        matched += visible
        # the title and intro just above the card in its layout go with it
        layout = card.parentWidget().layout() if card.parentWidget() else None
        at = layout.indexOf(card) if layout is not None else -1
        for k in range(at - 1, -1, -1):
            above = layout.itemAt(k).widget()
            if above is None:
                continue
            if isinstance(above, SettingsCard):
                break
            if above.objectName() in ("settingsSectionTitle", "settingDescription"):
                above.setVisible(visible > 0)
    return matched


class WheelGuard(QObject):
    """App-wide wheel handling (main.py installs it on the QApplication).

    - A number box, drop-down or slider takes the mouse wheel only while it has the keyboard focus (it was clicked into), so
      scrolling a page never changes a setting on the way (it set the game's exposure_ev to +3: user report, 2026-11-23).
    - Everything else scrolls the nearest scroll area under the mouse that can still move that way (an inner list at its end
      hands on to the page around it), smoothly: each notch slides the page with an eased animation and quick notches add up,
      instead of Qt's jump per notch (user, 2026-11-28: "make the scroll use the smooth one not the steppy one"). A touchpad's
      pixel scrolling is followed as it comes.

    The wheel used to be handed from a box to its parent with sendEvent; Qt passes only spontaneous wheel events further up, so
    over a box (most of the Controllers page and the settings rows) the page did not scroll at all (user, 2026-11-28: "youve
    made scroll wheel not do anything")."""

    PIXELS_PER_NOTCH = 55  # at Windows' default of 3 lines a notch (user, 2026-11-28: 110 "wayy to fast ... like half the speed")
    DURATION_MS = 240
    _BOXES = (QAbstractSpinBox, QComboBox, QAbstractSlider)

    def eventFilter(self, obj: QObject, event: QEvent) -> bool:  # noqa: N802 (Qt)
        if event.type() != QEvent.Wheel or not isinstance(obj, QWidget) or event.modifiers() & Qt.ControlModifier:
            return False
        box = self._box_of(obj)
        if box is not None and box.hasFocus():
            return False  # clicked into: the wheel changes it
        pixels = event.pixelDelta()
        angle = event.angleDelta()
        vertical = abs(angle.y()) >= abs(angle.x()) if pixels.isNull() else abs(pixels.y()) >= abs(pixels.x())
        if pixels.isNull():
            notches = (angle.y() if vertical else angle.x()) / 120.0
            distance = -notches * self.PIXELS_PER_NOTCH * max(1, QApplication.wheelScrollLines()) / 3.0
        else:
            distance = -float(pixels.y() if vertical else pixels.x())
        if distance == 0:
            return box is not None
        bar = self._bar_for(obj, vertical, distance)
        if bar is None:
            return box is not None  # no page to scroll: a box under the mouse still does not change
        if pixels.isNull():
            self._slide(bar, distance)
        else:
            self._stop(bar)
            bar.setValue(round(bar.value() + distance))
        return True

    def _box_of(self, widget: QWidget) -> QWidget | None:
        """The number box / drop-down / slider the widget is (or is part of: a spin box's line edit)."""
        for w in (widget, widget.parentWidget()):
            if isinstance(w, self._BOXES):
                return w
        return None

    def _bar_for(self, widget: QWidget, vertical: bool, distance: float) -> QScrollBar | None:
        """The scroll bar to move: the innermost scroll area that can still move that way, else the innermost that scrolls."""
        first = None
        w = widget
        while w is not None:
            if isinstance(w, QAbstractScrollArea):
                if isinstance(w, QAbstractItemView):  # a list scrolled by whole items would still step: by pixels instead
                    if w.verticalScrollMode() != QAbstractItemView.ScrollPerPixel:
                        w.setVerticalScrollMode(QAbstractItemView.ScrollPerPixel)
                    if w.horizontalScrollMode() != QAbstractItemView.ScrollPerPixel:
                        w.setHorizontalScrollMode(QAbstractItemView.ScrollPerPixel)
                bars = (w.verticalScrollBar(), w.horizontalScrollBar()) if vertical else (w.horizontalScrollBar(),)
                for bar in bars:  # a wheel on a list that only scrolls sideways moves it sideways
                    if bar is None or bar.maximum() <= bar.minimum():
                        continue
                    target = self._target(bar)
                    if (distance > 0 and target < bar.maximum()) or (distance < 0 and target > bar.minimum()):
                        return bar
                    first = first or bar
                    break
            if w.isWindow():
                break
            w = w.parentWidget()
        return first

    @staticmethod
    def _animation(bar: QScrollBar) -> QVariantAnimation | None:
        return bar.findChild(QVariantAnimation, "smoothWheel")

    def _target(self, bar: QScrollBar) -> float:
        """Where the bar is going: the running slide's end, unless something else moved the bar since (keys, a drag, code):
        then that slide is dropped and the bar's own place counts."""
        animation = self._animation(bar)
        if animation is None or animation.state() != QVariantAnimation.Running:
            return float(bar.value())
        if abs(bar.value() - round(float(animation.currentValue()))) > 1:
            animation.stop()
            return float(bar.value())
        return float(animation.endValue())

    def _stop(self, bar: QScrollBar) -> None:
        animation = self._animation(bar)
        if animation is not None:
            animation.stop()

    def _slide(self, bar: QScrollBar, distance: float) -> None:
        target = min(float(bar.maximum()), max(float(bar.minimum()), self._target(bar) + distance))
        animation = self._animation(bar)
        if animation is None:
            animation = QVariantAnimation(bar)
            animation.setObjectName("smoothWheel")
            animation.setEasingCurve(QEasingCurve.OutCubic)
            animation.valueChanged.connect(lambda value, bar=bar: bar.setValue(round(value)))
            bar.sliderPressed.connect(animation.stop)  # dragging the bar takes over
        animation.stop()
        animation.setDuration(self.DURATION_MS)
        animation.setStartValue(float(bar.value()))
        animation.setEndValue(target)
        animation.start()


class CoverImageLabel(QLabel):
    """Aspect-fill image label with clipped six-pixel corners."""

    def __init__(self, parent: object = None):
        super().__init__(parent)
        self._source = QPixmap()
        self._focus = (0.5, 0.5)  # which part stays in view when the picture is cut to fit: (0, 0) top left .. (1, 1) bottom right
        self.setAttribute(Qt.WA_OpaquePaintEvent, False)

    def set_source(self, path: str, focus: tuple[float, float] = (0.5, 0.5)) -> None:
        self._source = QPixmap(path)
        self._focus = focus
        self.update()

    def set_picture(self, picture: QPixmap) -> None:
        self._source = QPixmap(picture)
        self.update()

    def paintEvent(self, event: object) -> None:
        if self._source.isNull():
            super().paintEvent(event)
            return
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing, True)
        clip = QPainterPath()
        clip.addRoundedRect(QRectF(self.rect()), 6.0, 6.0)
        painter.setClipPath(clip)
        scaled = self._source.scaled(self.size(), Qt.KeepAspectRatioByExpanding, Qt.SmoothTransformation)
        x = round((self.width() - scaled.width()) * self._focus[0])
        y = round((self.height() - scaled.height()) * self._focus[1])
        painter.drawPixmap(x, y, scaled)

