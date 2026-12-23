#pragma once

#include <QColor>
#include <QString>

namespace omapdf {

inline QString omaStudioStyleSheet(const QString &accentHex = QStringLiteral("#22c55e"),
                                   const QString &accentFg = QStringLiteral("#ffffff"),
                                   int radius = 6) {
    const QColor ac = QColor::fromString(accentHex).isValid() ? QColor::fromString(accentHex) : QColor(QStringLiteral("#22c55e"));
    const QString acRgba16 = QStringLiteral("rgba(%1, %2, %3, 0.16)").arg(ac.red()).arg(ac.green()).arg(ac.blue());
    const QString acRgba20 = QStringLiteral("rgba(%1, %2, %3, 0.20)").arg(ac.red()).arg(ac.green()).arg(ac.blue());
    const int btnR = std::max(4, std::min(radius > 0 ? radius : 5, 10));
    QString qss = QStringLiteral(R"QSS(
* {
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 12px;
    color: #dbe4ee;
}
QMainWindow, QDialog {
    background-color: #0b1015;
}
QMenuBar {
    background-color: #0e1319;
    border-bottom: 1px solid #1e2733;
    padding: 2px 6px;
}
QMenuBar::item {
    background: transparent;
    padding: 4px 9px;
    border-radius: 4px;
    color: #c2cedb;
}
QMenuBar::item:selected {
    background-color: #1a2330;
    color: #ffffff;
}
QMenu {
    background-color: #121821;
    border: 1px solid #263242;
    border-radius: 6px;
    padding: 4px;
}
QMenu::item {
    padding: 6px 24px 6px 12px;
    border-radius: 4px;
}
QMenu::item:selected {
    background-color: #1f2b3a;
    color: #ffffff;
}
QToolBar#leftTools {
    background-color: #0e1319;
    border-right: 1px solid #1e2733;
    spacing: 4px;
    padding: 6px 4px;
}
QToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 6px;
}
QToolButton:hover {
    background-color: #17202c;
    border-color: #273446;
}
QToolButton:checked {
    background-color: @ACCENT_16@;
    border: 1px solid @ACCENT@;
}
QWidget#topStudioBar {
    background-color: #0e1319;
    border-bottom: 1px solid #1e2733;
}
QPushButton {
    background-color: #161e28;
    border: 1px solid #263242;
    border-radius: 5px;
    padding: 5px 11px;
    color: #dbe4ee;
    font-weight: 600;
}
QPushButton:hover {
    background-color: #1e2937;
    border-color: #36475c;
}
QPushButton:pressed {
    background-color: #121922;
}
QPushButton#accentGreen {
    background-color: @ACCENT@;
    border: 1px solid @ACCENT@;
    color: @ACCENT_FG@;
}
QPushButton#accentGreen:hover {
    background-color: @ACCENT@;
}
QPushButton#accentBlue {
    background-color: #2563eb;
    border: 1px solid #3b82f6;
    color: #ffffff;
}
QPushButton#accentBlue:hover {
    background-color: #3b82f6;
}
QPushButton#wsTab {
    background: transparent;
    border: none;
    border-bottom: 2px solid transparent;
    border-radius: 0px;
    padding: 6px 12px;
    color: #7b8a9c;
    font-weight: 700;
    letter-spacing: 0.6px;
}
QPushButton#wsTab:hover {
    color: #dbe4ee;
}
QPushButton#wsTab:checked {
    color: @ACCENT@;
    border-bottom: 2px solid @ACCENT@;
}
QPushButton#togglePill {
    background-color: #161e28;
    border: 1px solid #2a3647;
    border-radius: @RADIUS@px;
    padding: 4px 10px;
}
QPushButton#togglePill:checked {
    background-color: @ACCENT_20@;
    border-color: @ACCENT@;
    color: @ACCENT@;
}
QTabWidget::pane {
    border: none;
    background-color: #0b1015;
}
QTabBar {
    background-color: #0c1117;
    border-bottom: 1px solid #1e2733;
}
QTabBar::tab {
    background-color: #0e141b;
    color: #8b9bb0;
    padding: 6px 14px;
    border-right: 1px solid #1c2531;
    border-top: 2px solid transparent;
}
QTabBar::tab:selected {
    background-color: #141c26;
    color: #ffffff;
    border-top: 2px solid @ACCENT@;
}
QWidget#panelSurface {
    background-color: #11171f;
    border-left: 1px solid #1e2733;
    border-right: 1px solid #1e2733;
}
QGroupBox {
    background-color: #131a23;
    border: 1px solid #222c3a;
    border-radius: 6px;
    margin-top: 14px;
    padding: 10px 8px 8px 8px;
    font-weight: 700;
    color: #94a3b8;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 10px;
    padding: 0 4px;
}
QLineEdit, QPlainTextEdit, QTextEdit, QComboBox, QSpinBox {
    background-color: #0d1218;
    border: 1px solid #253040;
    border-radius: 5px;
    padding: 5px 8px;
    color: #e6edf5;
}
QLineEdit:focus, QPlainTextEdit:focus, QComboBox:focus {
    border-color: @ACCENT@;
}
QListWidget, QTreeView {
    background-color: #0e1319;
    border: 1px solid #1e2733;
    border-radius: 5px;
    outline: none;
}
QListWidget::item {
    padding: 6px;
    border-radius: 5px;
    margin: 2px;
}
QListWidget::item:selected {
    background-color: @ACCENT_20@;
    border: 1px solid @ACCENT@;
}
QSlider::groove:horizontal {
    height: 4px;
    background: #232e3d;
    border-radius: 2px;
}
QSlider::handle:horizontal {
    background: #e2e8f0;
    width: 12px;
    height: 12px;
    margin: -4px 0;
    border-radius: 6px;
}
QStatusBar {
    background-color: #0e1319;
    border-top: 1px solid #1e2733;
    color: #8b9bb0;
    padding: 2px 8px;
}
QScrollBar:vertical, QScrollBar:horizontal {
    background: #0b1015;
    width: 10px;
    height: 10px;
}
QScrollBar::handle {
    background: #273242;
    border-radius: 4px;
    min-height: 24px;
}
QScrollBar::add-line, QScrollBar::sub-line {
    height: 0px;
    width: 0px;
}
)QSS");
    qss.replace(QStringLiteral("@ACCENT@"), ac.name());
    qss.replace(QStringLiteral("@ACCENT_FG@"), accentFg);
    qss.replace(QStringLiteral("@ACCENT_16@"), acRgba16);
    qss.replace(QStringLiteral("@ACCENT_20@"), acRgba20);
    qss.replace(QStringLiteral("@RADIUS@"), QString::number(btnR));
    return qss;
}

} // namespace omapdf
