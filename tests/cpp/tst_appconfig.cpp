#include "appconfig.h"

#include <QFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TestAppConfig : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void testCreatesPrivateFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("island.conf"));
        AppConfig config(path);
        QCOMPARE(config.path(), path);
        QVERIFY(QFile::exists(path));
        QCOMPARE(QFile::permissions(path) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
    }

    void testDropsSettingsOfRemovedFeatures()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("island.conf"));
        {
            QSettings s(path, QSettings::IniFormat);
            s.setValue(QStringLiteral("prayer/enabled"), true);
            s.setValue(QStringLiteral("prayer/method"), QStringLiteral("auto"));
            s.setValue(QStringLiteral("fullScreen/prayer"), true);
            s.setValue(QStringLiteral("fullScreen/jobs"), true);
            s.setValue(QStringLiteral("style/look"), QStringLiteral("notch"));
        }
        QCOMPARE(AppConfig::dropRemovedSettings(path), 2);
        QSettings s(path, QSettings::IniFormat);
        QVERIFY(!s.contains(QStringLiteral("prayer/enabled")));
        QVERIFY(!s.contains(QStringLiteral("fullScreen/prayer")));
        QCOMPARE(s.value(QStringLiteral("fullScreen/jobs")).toBool(), true);
        QCOMPARE(s.value(QStringLiteral("style/look")).toString(), QStringLiteral("notch"));
        // Nothing left to drop: the file isn't rewritten.
        QCOMPARE(AppConfig::dropRemovedSettings(path), 0);
    }

    void testExportLeavesOutCalendarAddressesAndImportKeepsOwn()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("island.conf"));
        {
            QSettings s(path, QSettings::IniFormat);
            s.setValue(QStringLiteral("style/look"), QStringLiteral("pill"));
            s.setValue(QStringLiteral("calendar/icsUrls"), QStringLiteral("https://secret.example/private.ics"));
            s.setValue(QStringLiteral("calendar/refreshMinutes"), 30);
        }
        AppConfig config(path);
        const QString copy = dir.filePath(QStringLiteral("copy.conf"));
        QVERIFY(config.exportSettings(copy));
        {
            const QSettings c(copy, QSettings::IniFormat);
            QCOMPARE(c.value(QStringLiteral("style/look")).toString(), QStringLiteral("pill"));
            QCOMPARE(c.value(QStringLiteral("calendar/refreshMinutes")).toInt(), 30);
            QVERIFY(!c.contains(QStringLiteral("calendar/icsUrls")));
        }
        QCOMPARE(QFile::permissions(copy) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());

        // Another computer: its own calendar address stays, the look comes over.
        const QString other = dir.filePath(QStringLiteral("other.conf"));
        {
            QSettings s(other, QSettings::IniFormat);
            s.setValue(QStringLiteral("style/look"), QStringLiteral("notch"));
            s.setValue(QStringLiteral("calendar/icsUrls"), QStringLiteral("https://mine.example/own.ics"));
        }
        AppConfig second(other);
        QVERIFY(second.importSettings(copy) >= 2);
        const QSettings o(other, QSettings::IniFormat);
        QCOMPARE(o.value(QStringLiteral("style/look")).toString(), QStringLiteral("pill"));
        QCOMPARE(o.value(QStringLiteral("calendar/icsUrls")).toString(), QStringLiteral("https://mine.example/own.ics"));
        // Not a file, or the config itself: refused.
        QCOMPARE(second.importSettings(dir.filePath(QStringLiteral("missing.conf"))), -1);
        QCOMPARE(second.importSettings(other), -1);
        QVERIFY(!second.exportSettings(other));
    }

    void testImportIgnoresCalendarAddressesInTheFile()
    {
        QTemporaryDir dir;
        const QString own = dir.filePath(QStringLiteral("own.conf"));
        {
            QSettings s(own, QSettings::IniFormat);
            s.setValue(QStringLiteral("calendar/icsUrls"), QStringLiteral("https://mine.example/own.ics"));
            s.setValue(QStringLiteral("calendar/disabled"), QStringLiteral("https://mine.example/off.ics"));
        }
        const QString incoming = dir.filePath(QStringLiteral("incoming.conf"));
        {
            QSettings s(incoming, QSettings::IniFormat);
            s.setValue(QStringLiteral("calendar/icsUrls"), QStringLiteral("https://theirs.example/x.ics"));
            s.setValue(QStringLiteral("calendar/disabled"), QStringLiteral("https://theirs.example/y.ics"));
            s.setValue(QStringLiteral("style/accent"), QStringLiteral("#ff0000"));
        }
        AppConfig config(own);
        QCOMPARE(config.importSettings(incoming), 1);
        const QSettings o(own, QSettings::IniFormat);
        QCOMPARE(o.value(QStringLiteral("calendar/icsUrls")).toString(), QStringLiteral("https://mine.example/own.ics"));
        QCOMPARE(o.value(QStringLiteral("calendar/disabled")).toString(), QStringLiteral("https://mine.example/off.ics"));
        QCOMPARE(o.value(QStringLiteral("style/accent")).toString(), QStringLiteral("#ff0000"));
        QCOMPARE(QFile::permissions(own) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
    }

    void testImportRefusesWhatIsNotASettingsFile()
    {
        QTemporaryDir dir;
        AppConfig config(dir.filePath(QStringLiteral("island.conf")));
        QFile junk(dir.filePath(QStringLiteral("notes.txt")));
        QVERIFY(junk.open(QIODevice::WriteOnly));
        junk.write("just some words\nnothing like settings\n");
        junk.close();
        QCOMPARE(config.importSettings(junk.fileName()), -1);
        // A folder isn't a file either.
        QCOMPARE(config.importSettings(dir.path()), -1);
    }

    void testExportKeepsAnOlderFileWhenItFailsAndWorksWhenEmpty()
    {
        QTemporaryDir dir;
        AppConfig config(dir.filePath(QStringLiteral("island.conf")));
        // Nothing to save but the export still makes a (empty) file.
        const QString copy = dir.filePath(QStringLiteral("copy.conf"));
        QVERIFY(config.exportSettings(copy));
        QVERIFY(QFile::exists(copy));
        QVERIFY(!QFile::exists(copy + QStringLiteral(".part")));
        // A target in a folder that doesn't exist fails, and leaves an existing file elsewhere alone.
        QFile keep(dir.filePath(QStringLiteral("keep.conf")));
        QVERIFY(keep.open(QIODevice::WriteOnly));
        keep.write("keep me");
        keep.close();
        QVERIFY(!config.exportSettings(dir.filePath(QStringLiteral("nope/inside.conf"))));
        QVERIFY(keep.open(QIODevice::ReadOnly));
        QCOMPARE(keep.readAll(), QByteArray("keep me"));
    }

    void testFileUrlsFromTheDialogWork()
    {
        QCOMPARE(AppConfig::localPath(QStringLiteral("file:///home/a%20b/c.conf")), QStringLiteral("/home/a b/c.conf"));
        QCOMPARE(AppConfig::localPath(QStringLiteral("/plain/path.conf")), QStringLiteral("/plain/path.conf"));
    }

    void testAutostartToggle()
    {
        QTemporaryDir dir;
        AppConfig config(dir.filePath(QStringLiteral("island.conf")));
        const QString entry = AppConfig::autostartPath();
        QFile::remove(entry);
        QCOMPARE(config.autostart(), false);

        config.setAutostart(true);
        QCOMPARE(config.autostart(), true);
        QFile file(entry);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("Exec="));
        file.close();

        config.setAutostart(false);
        QCOMPARE(config.autostart(), false);
        QVERIFY(!QFile::exists(entry));
    }
};

QTEST_GUILESS_MAIN(TestAppConfig)
#include "tst_appconfig.moc"
