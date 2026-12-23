#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>

namespace omapdf {

// Inspirat direct din omacom/omacut Theme: urmărește live ~/.local/state/omarchy/current/theme/colors.toml
// și rotunjirea colțurilor din Hyprland (hyprctl -j getoption decoration:rounding).
class ThemeLive : public QObject {
    Q_OBJECT
public:
    explicit ThemeLive(const QString &currentDirectory = {}, QObject *parent = nullptr, const QString &hyprctl = {});
    ~ThemeLive() override;

    QString accent() const { return m_accent; }
    QString accentForeground() const;
    int radius() const { return m_radius; }

    static QString readAccent(const QString &path);

signals:
    void changed();

private:
    void reload();
    void refreshRounding();

    QString m_directory;
    QString m_accent = QStringLiteral("#22c55e");
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 6;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll;
    QTimer m_roundingTimeout;
};

} // namespace omapdf
