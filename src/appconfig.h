#pragma once

#include <QObject>
#include <qqmlintegration.h>

// Owns ~/.config/dynamic-island.conf, which may hold secret calendar links, so it is kept private (0600).
class AppConfig : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString path READ path CONSTANT)
    Q_PROPERTY(bool autostart READ autostart WRITE setAutostart NOTIFY autostartChanged)

public:
    explicit AppConfig(QObject *parent = nullptr);
    explicit AppConfig(const QString &path, QObject *parent = nullptr);

    QString path() const { return m_path; }
    bool autostart() const;
    void setAutostart(bool on);

    // Writes the settings to `target` (a copy of the file) without the secret calendar addresses; false on failure.
    Q_INVOKABLE bool exportSettings(const QString &where) const;
    // Reads settings from a file made by exportSettings() into the config file, keeping this computer's
    // calendar addresses. Returns how many settings were taken over, or -1 if the file can't be read.
    // They apply the next time the island starts.
    Q_INVOKABLE int importSettings(const QString &from);
    // A path, or a file: URL as the file dialogs give it, as a plain path.
    static QString localPath(const QString &fileOrUrl);

    // Takes settings of features that no longer exist out of the file, so it doesn't collect leftovers.
    // Returns how many were removed; the file isn't touched when there is nothing to remove.
    static int dropRemovedSettings(const QString &path);

    static QString defaultPath();
    static QString autostartPath();

Q_SIGNALS:
    void autostartChanged();

private:
    QString m_path;
};
