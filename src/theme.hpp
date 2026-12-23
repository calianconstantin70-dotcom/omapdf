#pragma once

#include <QColor>
#include <QString>

namespace omapdf {

// Paletă și metrici exacte preluate din OmaImage (src/qml/ui/Theme.qml)
inline QString omaStudioStyleSheet(const QString &accentHex = QStringLiteral("#22c55e"),
                                   const QString &accentFg = QStringLiteral("#04121A"),
                                   int radius = 3) {
    const QColor ac = QColor::fromString(accentHex).isValid() ? QColor::fromString(accentHex) : QColor(QStringLiteral("#22c55e"));
    const QString acRgba14 = QStringLiteral("rgba(%1, %2, %3, 0.14)").arg(ac.red()).arg(ac.green()).arg(ac.blue());
    const QString acRgba22 = QStringLiteral("rgba(%1, %2, %3, 0.22)").arg(ac.red()).arg(ac.green()).arg(ac.blue());
    const int rCtrl = (radius > 0 && radius <= 6) ? radius : 3;
    QString qss = QStringLiteral(R"QSS(
* {
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 12px;
    color: #E7EDF7;
}
QMainWindow, QDialog {
    background-color: #0B0E13;
}
QMainWindow::separator {
    background-color: #293241;
    width: 1px;
    height: 1px;
}
QWidget#topStudioBar {
    background-color: #111722;
    border-bottom: 1px solid #293241;
}
QWidget#contextOptionsBar {
    background-color: #111722;
    border-bottom: 1px solid #293241;
}
QWidget#emptyStateCanvas {
    background-color: #0B0E13;
}
QMenuBar#inlineMenuBar {
    background: transparent;
    border: none;
    padding: 0px;
}
QMenuBar#inlineMenuBar::item {
    background: transparent;
    padding: 4px 8px;
    margin: 2px 1px;
    border-radius: @RCTRL@px;
    color: #A7B1C1;
}
QMenuBar#inlineMenuBar::item:selected,
QMenuBar#inlineMenuBar::item:pressed {
    background-color: #1B2431;
    color: #E7EDF7;
}
QMenu {
    background-color: #171E2A;
    border: 1px solid #293241;
    border-radius: 4px;
    padding: 4px;
}
QMenu::item {
    padding: 5px 22px 5px 10px;
    border-radius: 3px;
    color: #E7EDF7;
}
QMenu::item:selected {
    background-color: #1B2431;
    color: #FFFFFF;
}
QMenu::separator {
    height: 1px;
    background-color: #293241;
    margin: 4px 6px;
}
QToolBar#leftTools {
    background-color: #111722;
    border-right: 1px solid #293241;
    spacing: 3px;
    padding: 6px 5px;
}
QToolBar#leftTools::separator {
    background-color: #293241;
    height: 1px;
    margin: 4px 4px;
}
QToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: @RCTRL@px;
    padding: 4px;
    color: #A7B1C1;
}
QToolButton:hover {
    background-color: #1B2431;
    border-color: #293241;
    color: #E7EDF7;
}
QToolButton:checked {
    background-color: @ACCENT_14@;
    border: 1px solid @ACCENT@;
    color: #E7EDF7;
}
QPushButton {
    background-color: #1B2431;
    border: 1px solid #293241;
    border-radius: @RCTRL@px;
    padding: 4px 10px;
    color: #E7EDF7;
    font-weight: 500;
    min-height: 22px;
}
QPushButton:hover {
    background-color: #222D3D;
    border-color: #3A4658;
}
QPushButton:pressed {
    background-color: #171E2A;
}
QPushButton#accentGreen {
    background-color: @ACCENT@;
    border: 1px solid @ACCENT@;
    color: @ACCENT_FG@;
    font-weight: 600;
}
QPushButton#accentGreen:hover {
    border-color: #E7EDF7;
}
QPushButton#accentAi {
    background-color: #8B5CF6;
    border: 1px solid #9F7AEA;
    color: #F5F3FF;
    font-weight: 600;
}
QPushButton#accentAi:hover {
    background-color: #7C3AED;
}
QPushButton#flatLink {
    background: transparent;
    border: 1px solid #293241;
    border-radius: @RCTRL@px;
    color: #A7B1C1;
    padding: 2px 8px;
    min-height: 16px;
    font-size: 11px;
}
QPushButton#flatLink:hover {
    background-color: #1B2431;
    color: #E7EDF7;
    border-color: #3A4658;
}
QPushButton#wsTab {
    background: transparent;
    border: none;
    border-bottom: 2px solid transparent;
    border-radius: 0px;
    padding: 6px 10px;
    color: #A7B1C1;
    font-size: 11px;
    font-weight: 600;
    letter-spacing: 0.4px;
    min-height: 20px;
}
QPushButton#wsTab:hover {
    background-color: #171E2A;
    color: #E7EDF7;
}
QPushButton#wsTab:checked {
    color: @ACCENT@;
    border-bottom: 2px solid @ACCENT@;
}
QPushButton#togglePill {
    background-color: #171E2A;
    border: 1px solid #293241;
    border-radius: @RCTRL@px;
    padding: 3px 8px;
    color: #A7B1C1;
    font-size: 11px;
}
QPushButton#togglePill:hover {
    border-color: #3A4658;
    color: #E7EDF7;
}
QPushButton#togglePill:checked {
    background-color: @ACCENT_22@;
    border-color: @ACCENT@;
    color: @ACCENT@;
    font-weight: 600;
}
QDockWidget {
    background-color: #111722;
    color: #E7EDF7;
    titlebar-close-icon: none;
    titlebar-normal-icon: none;
}
QDockWidget::title {
    background-color: #1B2431;
    border-top: 1px solid #293241;
    border-bottom: 1px solid #293241;
    padding: 5px 10px;
    text-align: left;
    font-size: 11px;
    font-weight: 600;
    color: #A7B1C1;
}
QTabWidget::pane {
    border: none;
    background-color: #0B0E13;
}
QTabWidget#dockSubTabs::pane {
    background-color: #111722;
}
QTabBar {
    background-color: #1B2431;
    border-bottom: 1px solid #293241;
}
QTabBar::tab {
    background-color: #1B2431;
    color: #727E90;
    padding: 5px 12px;
    border-right: 1px solid #293241;
    border-bottom: 2px solid transparent;
    font-size: 11px;
    font-weight: 600;
}
QTabBar::tab:hover {
    color: #A7B1C1;
}
QTabBar::tab:selected {
    background-color: #111722;
    color: #E7EDF7;
    border-bottom: 2px solid @ACCENT@;
}
QTabBar#docTabBar {
    background-color: #111722;
    border-bottom: 1px solid #293241;
}
QTabBar#docTabBar::tab {
    background-color: #111722;
    color: #727E90;
    padding: 4px 12px;
    border-right: 1px solid #293241;
    border-bottom: 2px solid transparent;
    font-size: 11px;
}
QTabBar#docTabBar::tab:selected {
    background-color: #0B0E13;
    color: #E7EDF7;
    border-bottom: 2px solid @ACCENT@;
}
QWidget#panelSurface {
    background-color: #111722;
}
QScrollArea {
    background-color: #0B0E13;
}
QScrollArea#dockScroll {
    background-color: #111722;
}
QGroupBox {
    background-color: #171E2A;
    border: 1px solid #293241;
    border-radius: 0px;
    margin-top: 16px;
    padding: 8px 8px 8px 8px;
    font-size: 11px;
    font-weight: 600;
    color: #A7B1C1;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 8px;
    padding: 0 4px;
    color: #A7B1C1;
}
QLineEdit, QPlainTextEdit, QTextEdit, QComboBox, QSpinBox {
    background-color: #0B0E13;
    border: 1px solid #293241;
    border-radius: @RCTRL@px;
    padding: 4px 7px;
    color: #E7EDF7;
    selection-background-color: @ACCENT_22@;
}
QLineEdit:focus, QPlainTextEdit:focus, QComboBox:focus, QSpinBox:focus {
    border-color: @ACCENT@;
}
QComboBox::drop-down {
    border: none;
    width: 18px;
}
QListWidget, QTreeView {
    background-color: #0B0E13;
    border: 1px solid #293241;
    border-radius: @RCTRL@px;
    outline: none;
}
QListWidget::item {
    padding: 5px;
    border-radius: @RCTRL@px;
    margin: 2px;
    color: #A7B1C1;
}
QListWidget::item:selected {
    background-color: @ACCENT_22@;
    border: 1px solid @ACCENT@;
    color: #E7EDF7;
}
QSlider::groove:horizontal {
    height: 3px;
    background: #293241;
    border-radius: 1px;
}
QSlider::sub-page:horizontal {
    background: @ACCENT@;
    border-radius: 1px;
}
QSlider::handle:horizontal {
    background: #E7EDF7;
    border: 1px solid #3A4658;
    width: 10px;
    height: 10px;
    margin: -4px 0;
    border-radius: 5px;
}
QStatusBar {
    background-color: #111722;
    border-top: 1px solid #293241;
    color: #727E90;
    padding: 0px 10px;
    min-height: 24px;
    max-height: 24px;
}
QStatusBar QLabel {
    color: #A7B1C1;
    font-size: 11px;
}
QStatusBar QPushButton {
    min-height: 16px;
    padding: 1px 7px;
    font-size: 11px;
}
QScrollBar:vertical, QScrollBar:horizontal {
    background: #0B0E13;
    width: 7px;
    height: 7px;
}
QScrollBar::handle {
    background: #3A4658;
    border-radius: 3px;
    min-height: 24px;
}
QScrollBar::add-line, QScrollBar::sub-line {
    height: 0px;
    width: 0px;
}
)QSS");
    qss.replace(QStringLiteral("@ACCENT@"), ac.name());
    qss.replace(QStringLiteral("@ACCENT_FG@"), accentFg);
    qss.replace(QStringLiteral("@ACCENT_14@"), acRgba14);
    qss.replace(QStringLiteral("@ACCENT_22@"), acRgba22);
    qss.replace(QStringLiteral("@RCTRL@"), QString::number(rCtrl));
    return qss;
}

} // namespace omapdf
