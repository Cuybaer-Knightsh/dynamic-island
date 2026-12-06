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
