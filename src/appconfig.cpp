#include "appconfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QUrl>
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

QString AppConfig::localPath(const QString &fileOrUrl)
{
    // The file dialog hands over a file: URL (percent-encoded); a plain path is used as it is.
    return fileOrUrl.startsWith(QLatin1String("file:")) ? QUrl(fileOrUrl).toLocalFile() : fileOrUrl;
}

bool AppConfig::exportSettings(const QString &where) const
{
    const QString target = localPath(where);
    if (target.isEmpty() || QFileInfo(target).canonicalFilePath() == QFileInfo(m_path).canonicalFilePath())
        return false;
    // Written beside the target and renamed over it, so a failed export never destroys an older file.
    const QString temp = target + QStringLiteral(".part");
    QFile::remove(temp);
    {
        QFile create(temp);
        if (!create.open(QIODevice::WriteOnly))
            return false;
        create.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
    {
        const QSettings from(m_path, QSettings::IniFormat);
        QSettings to(temp, QSettings::IniFormat);
        for (const QString &key : from.allKeys())
            if (!isPrivateKey(key))
                to.setValue(key, from.value(key));
        to.sync();
        if (to.status() != QSettings::NoError) {
            QFile::remove(temp);
            return false;
        }
    }
    QFile::remove(target);
    if (!QFile::rename(temp, target)) {
        QFile::remove(temp);
        return false;
    }
    QFile::setPermissions(target, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

int AppConfig::importSettings(const QString &from)
{
    const QString source = localPath(from);
    const QFileInfo info(source);
    if (!info.isFile() || info.canonicalFilePath() == QFileInfo(m_path).canonicalFilePath())
        return -1;
    const QSettings in(source, QSettings::IniFormat);
    if (in.status() != QSettings::NoError)
        return -1;
    QStringList keys;
    for (const QString &key : in.allKeys())
        if (!isPrivateKey(key))
            keys << key;
    // Anything that isn't a settings file reads as empty rather than as an error.
    if (keys.isEmpty())
        return -1;
    QSettings to(m_path, QSettings::IniFormat);
    for (const QString &key : std::as_const(keys))
        to.setValue(key, in.value(key));
    to.sync();
    if (to.status() != QSettings::NoError)
        return -1;
    QFile::setPermissions(m_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    dropRemovedSettings(m_path);
    return int(keys.size());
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
