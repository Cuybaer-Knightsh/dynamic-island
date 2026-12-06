#include "appconfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

QString AppConfig::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/dynamic-island.conf");
}

QString AppConfig::autostartPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/autostart/dynamic-island.desktop");
}

AppConfig::AppConfig(QObject *parent)
    : AppConfig(defaultPath(), parent)
{
}

AppConfig::AppConfig(const QString &path, QObject *parent)
    : QObject(parent)
    , m_path(path)
{
    // Create it before the settings page can write to it, so it is never readable by others.
    QFile file(path);
    if (!file.exists() && file.open(QIODevice::WriteOnly))
        file.close();
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    dropRemovedSettings(path);
}

namespace
{
// Calendar addresses are secret links: they never leave this computer in a copy, and a copy never replaces them.
bool isPrivateKey(const QString &key)
{
    return key.startsWith(QLatin1String("calendar/icsUrls")) || key.startsWith(QLatin1String("calendar/disabled"));
}
}

bool AppConfig::exportSettings(const QString &target) const
{
    if (target.isEmpty() || QFileInfo(target).absoluteFilePath() == QFileInfo(m_path).absoluteFilePath())
        return false;
    QFile::remove(target);
    {
        const QSettings from(m_path, QSettings::IniFormat);
        QSettings to(target, QSettings::IniFormat);
        for (const QString &key : from.allKeys())
            if (!isPrivateKey(key))
                to.setValue(key, from.value(key));
        to.sync();
        if (to.status() != QSettings::NoError)
            return false;
    }
    // A copy of settings is still the user's own business.
    QFile::setPermissions(target, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return QFile::exists(target);
}

int AppConfig::importSettings(const QString &source)
{
    if (!QFile::exists(source) || QFileInfo(source).absoluteFilePath() == QFileInfo(m_path).absoluteFilePath())
        return -1;
    const QSettings from(source, QSettings::IniFormat);
    if (from.status() != QSettings::NoError)
        return -1;
    QSettings to(m_path, QSettings::IniFormat);
    int taken = 0;
    for (const QString &key : from.allKeys()) {
        if (isPrivateKey(key))
            continue;
        to.setValue(key, from.value(key));
        ++taken;
    }
    to.sync();
    QFile::setPermissions(m_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    dropRemovedSettings(m_path);
    return taken;
}

int AppConfig::dropRemovedSettings(const QString &path)
{
    // Groups and keys of removed features: prayer times (and their full-screen switch).
    static const QStringList kRemoved{QStringLiteral("prayer"), QStringLiteral("fullScreen/prayer")};
    QSettings settings(path, QSettings::IniFormat);
    int removed = 0;
    for (const QString &key : kRemoved) {
        if (settings.contains(key) || settings.childGroups().contains(key)) {
            settings.remove(key);
            ++removed;
        }
    }
    if (removed > 0) {
        settings.sync();
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
    return removed;
}

bool AppConfig::autostart() const
{
    return QFile::exists(autostartPath());
}

void AppConfig::setAutostart(bool on)
{
    if (on == autostart())
        return;
    const QString entry = autostartPath();
    if (on) {
        QDir().mkpath(QFileInfo(entry).path());
        QFile file(entry);
        if (!file.open(QIODevice::WriteOnly))
            return;
        file.write("[Desktop Entry]\nType=Application\nName=Dynamic Island\nComment=Song and controls at the top of the screen\nExec=");
        file.write(QCoreApplication::applicationFilePath().toUtf8());
        file.write("\nIcon=media-playback-start\nTerminal=false\nX-KDE-autostart-after=panel\n");
    } else {
        QFile::remove(entry);
    }
    Q_EMIT autostartChanged();
}
