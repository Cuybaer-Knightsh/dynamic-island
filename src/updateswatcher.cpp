#include "updateswatcher.h"
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QProcess>
#include <QStandardPaths>

UpdatesWatcher::UpdatesWatcher(QObject *parent)
: QObject(parent)
{
    m_timer.setInterval(30 * 60 * 1000);
    connect(&m_timer, &QTimer::timeout, this, &UpdatesWatcher::check);

    // Watch local pacman database for package changes (installs, upgrades, removals)
    auto *watcher = new QFileSystemWatcher(this);
    watcher->addPath(QStringLiteral("/var/lib/pacman/local"));
    // Only while the count is wanted: otherwise every install would run checkupdates for nothing.
    // An upgrade changes it once per package, so wait until it has been quiet for a few seconds.
    m_settle.setSingleShot(true);
    m_settle.setInterval(5000);
    connect(&m_settle, &QTimer::timeout, this, &UpdatesWatcher::check);
    connect(watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        if (enabled())
            m_settle.start();
    });

    connect(&m_proc, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        const QByteArray out = m_proc.readAllStandardOutput();
        m_packages = status == QProcess::NormalExit && code == 0 ? parseList(out) : QVariantList();
        const int n = status == QProcess::NormalExit ? parse(code, out) : -1;
        if (n == m_count)
            Q_EMIT countChanged(); // the list may have changed with the same count
        setCount(n);
        // The database changed while that run was going, so its answer may be out of date.
        if (m_again) {
            m_again = false;
            check();
        }
    });
    connect(&m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            setCount(-1);
    });
}

void UpdatesWatcher::setEnabled(bool on)
{
    if (on == enabled())
        return;
    if (on) {
        m_timer.start();
        check();
    } else {
        m_timer.stop();
        m_settle.stop();
        m_again = false;
        m_packages.clear();
        setCount(-1);
    }
    Q_EMIT enabledChanged();
}

void UpdatesWatcher::check()
{
    if (m_proc.state() == QProcess::NotRunning)
        m_proc.start(QStringLiteral("checkupdates"), {});
    else
        m_again = true;
}

void UpdatesWatcher::setCount(int n)
{
    if (n != m_count) {
        m_count = n;
        Q_EMIT countChanged();
    }
}

int UpdatesWatcher::parse(int exitCode, const QByteArray &out)
{
    if (exitCode == 2)
        return 0;
    if (exitCode != 0)
        return -1;
    return out.trimmed().isEmpty() ? 0 : out.trimmed().split('\n').size();
}

QVariantList UpdatesWatcher::parseList(const QByteArray &out)
{
    QVariantList list;
    for (const QByteArray &raw : out.split('\n')) {
        const QList<QByteArray> parts = raw.simplified().split(' ');
        // name old -> new
        if (parts.size() < 4 || parts.at(2) != "->")
            continue;
        list.append(QVariantMap{{QStringLiteral("name"), QString::fromUtf8(parts.at(0))},
                                {QStringLiteral("from"), QString::fromUtf8(parts.at(1))},
                                {QStringLiteral("to"), QString::fromUtf8(parts.at(3))}});
    }
    return list;
}

QStringList UpdatesWatcher::upgradeCommand(bool hasParu, bool hasYay)
{
    if (hasParu)
        return {QStringLiteral("paru"), QStringLiteral("-Syu")};
    if (hasYay)
        return {QStringLiteral("yay"), QStringLiteral("-Syu")};
    return {QStringLiteral("sudo"), QStringLiteral("pacman"), QStringLiteral("-Syu")};
}

QStringList UpdatesWatcher::terminalCandidates(const QString &envTerminal)
{
    // The user's own choice first, then the desktop's default, then whatever is likely installed.
    QStringList list;
    if (!envTerminal.trimmed().isEmpty())
        list << envTerminal.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts).first();
    list << QStringLiteral("xdg-terminal-exec") << QStringLiteral("konsole") << QStringLiteral("kitty") << QStringLiteral("alacritty")
         << QStringLiteral("gnome-terminal") << QStringLiteral("xterm");
    list.removeDuplicates();
    return list;
}

QStringList UpdatesWatcher::terminalLaunch(const QString &terminal, const QStringList &command)
{
    // One shell line, each word single-quoted, then a pause so the window doesn't vanish with the output.
    QStringList words;
    for (const QString &w : command) {
        QString q = w;
        q.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
        words << QLatin1Char('\'') + q + QLatin1Char('\'');
    }
    const QString line = words.join(QLatin1Char(' ')) + QStringLiteral("; printf '\\nPress Enter to close '; read _");
    const QStringList shell{QStringLiteral("sh"), QStringLiteral("-c"), line};
    const QString name = QFileInfo(terminal).fileName();
    // xdg-terminal-exec takes the command as it is; some terminals want "--" or their own words; most take -e.
    if (name == QLatin1String("xdg-terminal-exec"))
        return QStringList{terminal} + shell;
    if (name == QLatin1String("gnome-terminal") || name == QLatin1String("kgx") || name == QLatin1String("ptyxis"))
        return QStringList{terminal, QStringLiteral("--")} + shell;
    if (name == QLatin1String("wezterm"))
        return QStringList{terminal, QStringLiteral("start"), QStringLiteral("--")} + shell;
    if (name == QLatin1String("mate-terminal"))
        return QStringList{terminal, QStringLiteral("-x")} + shell;
    return QStringList{terminal, QStringLiteral("-e")} + shell;
}

void UpdatesWatcher::upgrade()
{
    const QStringList cmd = upgradeCommand(!QStandardPaths::findExecutable(QStringLiteral("paru")).isEmpty(),
                                           !QStandardPaths::findExecutable(QStringLiteral("yay")).isEmpty());
    const QStringList candidates = terminalCandidates(qEnvironmentVariable("TERMINAL"));
    for (const QString &t : std::as_const(candidates)) {
        const QString path = QStandardPaths::findExecutable(t);
        if (path.isEmpty())
            continue;
        const QStringList launch = terminalLaunch(path, cmd);
        // If this one can't start, the next candidate gets its turn.
        if (QProcess::startDetached(launch.first(), launch.mid(1)))
            return;
    }
}
