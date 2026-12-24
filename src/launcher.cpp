#include "launcher.h"
#include "winesupport.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

namespace {
struct Command {
    QStringList arguments;
    QString winePrefix; // set when the program expects Windows paths
};

QStringList applicationDirs()
{
    const QString dataHome = qEnvironmentVariable("XDG_DATA_HOME",
                                                   QDir::homePath() + QStringLiteral("/.local/share"));
    return {QDir(dataHome).filePath(QStringLiteral("applications")),
            QStringLiteral("/usr/local/share/applications"),
            QStringLiteral("/usr/share/applications"),
            QStringLiteral("/var/lib/flatpak/exports/share/applications"),
            QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/share/applications"),
            QStringLiteral("/var/lib/snapd/desktop/applications")};
}

// Raw value of a key in the [Desktop Entry] group.
QString desktopValue(const QString &path, const QString &key)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    const QString start = key + QLatin1Char('=');
    bool mainGroup = false;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            mainGroup = line == QLatin1String("[Desktop Entry]");
        } else if (mainGroup && line.startsWith(start)) {
            return line.mid(start.size()).trimmed();
        }
    }
    return {};
}

QStringList desktopExec(const QString &path)
{
    QString line = desktopValue(path, QStringLiteral("Exec"));
    line.remove(QRegularExpression(QStringLiteral("%[fFuUdDnNickvm]")));
    return QProcess::splitCommand(line.trimmed());
}

// Menu entries that start Scrivener itself.
QStringList scrivenerEntries()
{
    QStringList entries;
    for (const QString &dir : applicationDirs()) {
        // Wine puts start menu entries into sub-folders.
        QDirIterator it(dir, {QStringLiteral("*scrivener*.desktop")}, QDir::Files, QDirIterator::Subdirectories);
        QStringList files;
        while (it.hasNext()) files.append(it.next());
        files.sort();
        for (const QString &path : std::as_const(files)) {
            const QString name = QFileInfo(path).fileName();
            // Wine's link/file type handlers and uninstallers are not Scrivener itself.
            if (name.startsWith(QLatin1String("wine-protocol-")) || name.startsWith(QLatin1String("wine-extension-"))
                || name.contains(QLatin1String("uninstall"), Qt::CaseInsensitive)) {
                continue;
            }
            entries.append(path);
        }
    }
    return entries;
}

bool isWineCommand(const QStringList &command)
{
    for (const QString &argument : command) {
        const QString name = QFileInfo(argument).fileName();
        if (name == QLatin1String("wine") || name == QLatin1String("wine64")
            || name == QLatin1String("wine-stable")) {
            return true;
        }
    }
    return false;
}

Command wineCommand(const QString &prefix)
{
    const QString wine = QStandardPaths::findExecutable(QStringLiteral("wine"));
    const QString exe = WineSupport::scrivenerExe(prefix);
    if (wine.isEmpty() || exe.isEmpty()) return {};
    return {{QStringLiteral("env"), QStringLiteral("WINEPREFIX=") + prefix, wine, exe}, prefix};
}

Command detectCommand(const QJsonObject &config)
{
    const QString configuredPrefix =
        WineSupport::resolvePrefix(config.value(QStringLiteral("wine_prefix")).toString());
    const bool registry = Launcher::usesRegistry(config);

    const QString custom = config.value(QStringLiteral("scrivener_command")).toString().trimmed();
    if (!custom.isEmpty()) {
        return {QProcess::splitCommand(custom), registry ? configuredPrefix : QString()};
    }
    if (registry) return wineCommand(configuredPrefix);

    QStringList prefixes;
    const QStringList applications = scrivenerEntries();
    for (const QString &path : applications) {
        const QStringList command = desktopExec(path);
        if (command.isEmpty()) continue;
        if (!isWineCommand(command)) return {command, {}};
        // Remember the prefix only: the entry starts a .lnk file, while
        // opening a project needs Scrivener.exe and a Windows path.
        for (const QString &argument : command) {
            if (argument.startsWith(QLatin1String("WINEPREFIX="))) prefixes.append(argument.mid(11));
        }
    }

    for (const QString &candidate : {QStringLiteral("scrivener"), QStringLiteral("Scrivener"),
                                     QStringLiteral("scrivener3"), QStringLiteral("Scrivener3")}) {
        const QString path = QStandardPaths::findExecutable(candidate);
        if (!path.isEmpty()) return {{path}, {}};
    }

    prefixes.append(configuredPrefix);
    prefixes.removeDuplicates();
    for (const QString &prefix : std::as_const(prefixes)) {
        const Command command = wineCommand(prefix);
        if (!command.arguments.isEmpty()) return command;
    }
    return {};
}
} // namespace

namespace Launcher {
bool usesRegistry(const QJsonObject &config)
{
    return config.value(QStringLiteral("settings_source")).toString() == QLatin1String("registry");
}

QStringList buildCommand(const QString &projectPath, const QJsonObject &config)
{
    const Command base = detectCommand(config);
    const bool wine = !base.winePrefix.isEmpty();

    const QDir project(projectPath);
    const QStringList entries = project.entryList({QStringLiteral("*.scrivx")}, QDir::Files, QDir::Name);
    // Scrivener for Windows registers .scrivx files only, so never hand it the folder.
    const bool wantFolder = !wine
        && config.value(QStringLiteral("open_target")).toString() == QLatin1String("project");
    const QString unixTarget = wantFolder || entries.isEmpty() ? projectPath : project.filePath(entries.first());
    const QString target = wine ? WineSupport::toWindowsPath(base.winePrefix, unixTarget) : unixTarget;

    const QString launchTemplate = config.value(QStringLiteral("launch_command")).toString().trimmed();
    if (launchTemplate.isEmpty()) {
        if (base.arguments.isEmpty()) return {QStringLiteral("xdg-open"), unixTarget};
        return base.arguments + QStringList{target};
    }

    // Split first and substitute afterwards, so paths containing spaces or
    // quotes always stay a single argument. One pass over each argument keeps
    // placeholder-like text inside a path from being expanded again.
    static const QRegularExpression placeholder(QStringLiteral(R"(\{(cmd|exe|path|unixpath|project)\})"));
    QStringList result;
    const QStringList parts = QProcess::splitCommand(launchTemplate);
    for (const QString &part : parts) {
        if (part == QLatin1String("{cmd}") || part == QLatin1String("{exe}")) {
            result += base.arguments;
            continue;
        }
        QString expanded;
        qsizetype last = 0;
        auto it = placeholder.globalMatch(part);
        while (it.hasNext()) {
            const auto match = it.next();
            expanded += part.mid(last, match.capturedStart() - last);
            last = match.capturedEnd();
            const QString name = match.captured(1);
            if (name == QLatin1String("path")) expanded += target;
            else if (name == QLatin1String("unixpath")) expanded += unixTarget;
            else if (name == QLatin1String("project")) expanded += projectPath;
            else expanded += base.arguments.join(QLatin1Char(' '));
        }
        result.append(expanded + part.mid(last));
    }
    return result;
}
} // namespace Launcher
