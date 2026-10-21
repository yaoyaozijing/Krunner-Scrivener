#include <KRunner/AbstractRunner>
#include <KRunner/QueryMatch>
#include <KRunner/RunnerContext>
#include <KRunner/Action>
#include <KLocalizedString>
#include <KPluginFactory>

#include <QDir>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QSet>
#include <QUrl>

#include <algorithm>

namespace {
struct Project {
    QString kind;
    QString name;
    QString path;
    bool exists = false;
};

QString configFilePath()
{
    const QString xdg = qEnvironmentVariable("XDG_CONFIG_HOME",
                                              QDir::homePath() + QStringLiteral("/.config"));
    return QDir(xdg).filePath(QStringLiteral("scrivener-runner/config.json"));
}

QJsonObject readConfig()
{
    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &error);
    return error.error == QJsonParseError::NoError && doc.isObject() ? doc.object() : QJsonObject{};
}

QString settingsFile(const QJsonObject &config)
{
    const QString custom = config.value(QStringLiteral("settings_file")).toString().trimmed();
    if (!custom.isEmpty()) {
        return QDir::cleanPath(custom.startsWith(QStringLiteral("~/"))
                                   ? QDir::homePath() + custom.mid(1)
                                   : custom);
    }
    const QString xdg = qEnvironmentVariable("XDG_CONFIG_HOME",
                                              QDir::homePath() + QStringLiteral("/.config"));
    return QDir(xdg).filePath(QStringLiteral("Scrivener/Scrivener.conf"));
}

QString normalizedPath(QString path)
{
    path = path.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) {
        path = QUrl(path).toLocalFile();
    }
    if (path.startsWith(QStringLiteral("~/"))) {
        path = QDir::homePath() + path.mid(1);
    }
    if (path.endsWith(QStringLiteral(".scrivx"), Qt::CaseInsensitive)) {
        path = QFileInfo(path).absolutePath();
    }
    return QDir::cleanPath(path);
}

QStringList settingList(QSettings &settings, const QString &key)
{
    QVariant value = settings.value(key);
    if (!value.isValid()) {
        for (const QString &candidate : settings.allKeys()) {
            if (candidate.endsWith(QLatin1Char('/') + key)
                || candidate.endsWith(QLatin1Char('\\') + key)) {
                value = settings.value(candidate);
                break;
            }
        }
    }
    if (!value.isValid()) {
        return {};
    }
    if (value.metaType().id() == QMetaType::QStringList) {
        return value.toStringList();
    }
    if (value.metaType().id() == QMetaType::QVariantList) {
        QStringList result;
        for (const QVariant &item : value.toList()) {
            result.append(item.toString());
        }
        return result;
    }

    const QString text = value.toString().trimmed();
    if (text.isEmpty() || text.startsWith(QStringLiteral("@Invalid"))) {
        return {};
    }
    QStringList result;
    QString current;
    bool quoted = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('"')) {
            quoted = !quoted;
        } else if (c == QLatin1Char(',') && !quoted) {
            const QString item = current.trimmed();
            if (!item.isEmpty()) result.append(item);
            current.clear();
        } else {
            current.append(c);
        }
    }
    const QString last = current.trimmed();
    if (!last.isEmpty()) result.append(last);
    return result;
}

QList<Project> collectProjects(const QJsonObject &config)
{
    QSettings settings(settingsFile(config), QSettings::IniFormat);
    const QStringList favorites = settingList(settings, QStringLiteral("FavoriteProjects"));
    const QStringList recent = settingList(settings, QStringLiteral("Recent"));
    const bool includeMissing = config.value(QStringLiteral("include_missing")).toBool(false);

    QList<Project> result;
    QSet<QString> seen;
    const auto append = [&](const QStringList &paths, const QString &kind) {
        for (const QString &raw : paths) {
            const QString path = normalizedPath(raw);
            if (path.isEmpty() || seen.contains(path)) continue;
            seen.insert(path);
            const QFileInfo info(path);
            const bool exists = info.isDir();
            if (!exists && !includeMissing) continue;
            QString name = info.fileName();
            if (name.endsWith(QStringLiteral(".scriv"), Qt::CaseInsensitive)) name.chop(6);
            result.append({kind, name, path, exists});
        }
    };
    if (config.value(QStringLiteral("include_favorites")).toBool(true)) {
        append(favorites, QStringLiteral("favorite"));
    }
    if (config.value(QStringLiteral("include_recent")).toBool(true)) {
        append(recent, QStringLiteral("recent"));
    }
    return result;
}

QString balooSearchExecutable()
{
    for (const QString &candidate : {QStringLiteral("baloosearch6"), QStringLiteral("baloosearch")}) {
        const QString executable = QStandardPaths::findExecutable(candidate);
        if (!executable.isEmpty()) return executable;
    }
    return {};
}

QList<Project> collectIndexedScrivx(const QJsonObject &config)
{
    if (!config.value(QStringLiteral("search_indexed_scrivx")).toBool(false)) return {};

    // Baloo indexes filename terms. Cache results briefly so typing in KRunner
    // does not spawn a search process for every keystroke.
    static QMutex cacheMutex;
    static QList<Project> cachedProjects;
    static qint64 cachedAt = 0;
    QMutexLocker locker(&cacheMutex);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 ttlMs = qBound(0, config.value(QStringLiteral("index_cache_seconds")).toInt(30), 3600) * 1000LL;
    if (ttlMs > 0 && cachedAt != 0 && now - cachedAt < ttlMs) return cachedProjects;

    const QString executable = balooSearchExecutable();
    if (executable.isEmpty()) return {};

    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(executable, {QStringLiteral("filename:scrivx")});
    if (!process.waitForStarted(300) || !process.waitForFinished(1200)) {
        process.kill();
        process.waitForFinished(200);
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) return {};

    QList<Project> result;
    QSet<QString> seen;
    const QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
    static const QRegularExpression resultLine(QStringLiteral(R"(^\s*\d+\s+(.+?)\s*$)"));
    for (const QString &line : output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        QString indexedPath;
        const auto match = resultLine.match(line);
        if (match.hasMatch()) {
            indexedPath = match.captured(1).trimmed();
        } else if (line.trimmed().startsWith(QLatin1Char('/'))) {
            indexedPath = line.trimmed();
        }
        if (indexedPath.isEmpty()) continue;

        const QFileInfo fileInfo(indexedPath);
        if (!fileInfo.isFile() || fileInfo.suffix().compare(QStringLiteral("scrivx"), Qt::CaseInsensitive) != 0) {
            continue;
        }
        const QString projectPath = QDir::cleanPath(fileInfo.absolutePath());
        if (seen.contains(projectPath)) continue;
        seen.insert(projectPath);

        const QFileInfo projectInfo(projectPath);
        QString name = projectInfo.fileName();
        if (name.endsWith(QStringLiteral(".scriv"), Qt::CaseInsensitive)) name.chop(6);
        result.append({QStringLiteral("indexed"), name, projectPath, projectInfo.isDir()});
    }

    cachedProjects = result;
    cachedAt = now;
    return cachedProjects;
}

bool hasSpecificSearchTerm(const QString &query, const QJsonObject &config)
{
    QString q = query.trimmed().toLower();
    QStringList keywords{QStringLiteral("scrivener"), QStringLiteral("scriv")};
    const QJsonArray configured = config.value(QStringLiteral("trigger_keywords")).toArray();
    if (!configured.isEmpty()) {
        keywords.clear();
        for (const QJsonValue &item : configured) {
            if (item.isString()) keywords.append(item.toString().toLower());
        }
    }
    std::sort(keywords.begin(), keywords.end(),
              [](const QString &a, const QString &b) { return a.size() > b.size(); });
    for (const QString &keyword : keywords) {
        if (q == keyword) return false;
        if (q.startsWith(keyword + QLatin1Char(' '))) {
            q = q.mid(keyword.size()).trimmed();
            break;
        }
    }
    return q.size() >= 2;
}

QStringList desktopExec()
{
    QStringList dirs;
    const QString dataHome = qEnvironmentVariable("XDG_DATA_HOME",
                                                   QDir::homePath() + QStringLiteral("/.local/share"));
    dirs << QDir(dataHome).filePath(QStringLiteral("applications"))
         << QStringLiteral("/usr/local/share/applications")
         << QStringLiteral("/usr/share/applications")
         << QStringLiteral("/var/lib/flatpak/exports/share/applications")
         << QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/share/applications")
         << QStringLiteral("/var/lib/snapd/desktop/applications");
    for (const QString &dir : dirs) {
        const auto files = QDir(dir).entryInfoList(
            {QStringLiteral("*scrivener*.desktop"), QStringLiteral("*Scrivener*.desktop")},
            QDir::Files, QDir::Name);
        for (const QFileInfo &fileInfo : files) {
            QFile file(fileInfo.absoluteFilePath());
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
            while (!file.atEnd()) {
                QString line = QString::fromUtf8(file.readLine()).trimmed();
                if (!line.startsWith(QStringLiteral("Exec="))) continue;
                line.remove(0, 5);
                line.remove(QRegularExpression(QStringLiteral("%[fFuUdDnNickvm]")));
                const QStringList command = QProcess::splitCommand(line.trimmed());
                if (!command.isEmpty()) return command;
            }
        }
    }
    return {};
}

QStringList baseCommand(const QJsonObject &config)
{
    QString custom = config.value(QStringLiteral("scrivener_command")).toString();
    if (!custom.isEmpty()) return QProcess::splitCommand(custom);

    const QStringList desktop = desktopExec();
    if (!desktop.isEmpty()) return desktop;

    for (const QString &candidate : {QStringLiteral("scrivener"), QStringLiteral("Scrivener"),
                                     QStringLiteral("scrivener3"), QStringLiteral("Scrivener3")}) {
        const QString path = QStandardPaths::findExecutable(candidate);
        if (!path.isEmpty()) return {path};
    }
    return {};
}

void openProject(const QString &path, const QJsonObject &config)
{
    const QDir project(path);
    const QStringList entries = project.entryList({QStringLiteral("*.scrivx")}, QDir::Files, QDir::Name);
    const QString scrivx = entries.isEmpty() ? QString{} : project.filePath(entries.first());
    const QString target = config.value(QStringLiteral("open_target")).toString() == QStringLiteral("project")
                               || scrivx.isEmpty() ? path : scrivx;

    const QString custom = config.value(QStringLiteral("launch_command")).toString();
    QString program;
    QStringList arguments;
    if (!custom.isEmpty()) {
        QString command = baseCommand(config).join(QLatin1Char(' '));
        QString expanded = custom;
        expanded.replace(QStringLiteral("{cmd}"), command);
        expanded.replace(QStringLiteral("{exe}"), command);
        expanded.replace(QStringLiteral("{path}"), target);
        expanded.replace(QStringLiteral("{project}"), path);
        const QStringList split = QProcess::splitCommand(expanded);
        if (split.isEmpty()) return;
        program = split.first();
        arguments = split.mid(1);
    } else {
        const QStringList base = baseCommand(config);
        if (!base.isEmpty()) {
            program = base.first();
            arguments = base.mid(1);
            arguments.append(target);
        } else {
            program = QStringLiteral("xdg-open");
            arguments = {target};
        }
    }
    QProcess::startDetached(program, arguments);
}

void revealProject(const QString &path)
{
    QProcess::startDetached(QStringLiteral("xdg-open"), {QFileInfo(path).absolutePath()});
}

QList<QPair<Project, qreal>> matchingProjects(const QString &query,
                                               const QList<Project> &projects,
                                               const QJsonObject &config)
{
    QString q = query.trimmed().toLower();
    bool showAll = false;
    QStringList keywords{QStringLiteral("scrivener"), QStringLiteral("scriv")};
    const QJsonArray configured = config.value(QStringLiteral("trigger_keywords")).toArray();
    if (!configured.isEmpty()) {
        keywords.clear();
        for (const QJsonValue &item : configured) {
            if (item.isString()) keywords.append(item.toString().toLower());
        }
    }
    std::sort(keywords.begin(), keywords.end(),
              [](const QString &a, const QString &b) { return a.size() > b.size(); });
    for (const QString &keyword : keywords) {
        if (q == keyword || q.startsWith(keyword + QLatin1Char(' '))) {
            q = q.mid(keyword.size()).trimmed();
            showAll = q.isEmpty();
            break;
        }
    }
    if (!showAll && q.size() < 2) return {};

    const QStringList tokens = q.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    QList<QPair<Project, qreal>> matches;
    for (qsizetype i = 0; i < projects.size(); ++i) {
        const Project &project = projects.at(i);
        const QString name = project.name.toLower();
        bool matched = showAll;
        if (!showAll) {
            matched = true;
            for (const QString &token : tokens) {
                if (!name.contains(token)) {
                    matched = false;
                    break;
                }
            }
        }
        if (!matched) continue;
        qreal score = showAll ? 0.5 : (name == q ? 1.0 : (name.startsWith(q) ? 0.9 : 0.7));
        score += project.kind == QStringLiteral("favorite") ? 0.05 : 0.02;
        score -= static_cast<qreal>(i) * 0.0005;
        matches.append({project, qMin(score, 1.0)});
    }
    std::stable_sort(matches.begin(), matches.end(),
                     [](const auto &a, const auto &b) { return a.second > b.second; });
    const int maxResults = qMax(1, config.value(QStringLiteral("max_results")).toInt(15));
    while (matches.size() > maxResults) matches.removeLast();
    return matches;
}
} // namespace

class ScrivenerRunner final : public KRunner::AbstractRunner
{
    Q_OBJECT
public:
    ScrivenerRunner(QObject *parent, const KPluginMetaData &metadata, const QVariantList &args)
        : KRunner::AbstractRunner(parent, metadata)
    {
        Q_UNUSED(args);

        setObjectName(QStringLiteral("ScrivenerRunner"));
        setMinLetterCount(2);
        addSyntax(QStringLiteral("scrivener :q:"), i18n("Search Scrivener favorite and recent projects"));
        addSyntax(QStringLiteral(":q:"), i18n("Search Scrivener projects by name"));
    }

    void match(KRunner::RunnerContext &context) override
    {
        const QString query = context.query();
        if (!context.isValid()) return;
        const QJsonObject config = readConfig();
        QList<Project> projects = collectProjects(config);
        if (hasSpecificSearchTerm(query, config)) {
            QSet<QString> knownPaths;
            for (const Project &project : projects) knownPaths.insert(project.path);
            for (const Project &project : collectIndexedScrivx(config)) {
                if (!knownPaths.contains(project.path)) {
                    knownPaths.insert(project.path);
                    projects.append(project);
                }
            }
        }
        const auto matches = matchingProjects(query, projects, config);
        const bool showReveal = config.value(QStringLiteral("show_reveal_action")).toBool(true);

        for (const auto &entry : matches) {
            if (!context.isValid()) return;
            const Project &project = entry.first;
            KRunner::QueryMatch match(this);
            match.setId(project.path);
            match.setText(project.name);
            match.setIconName(QStringLiteral("x-office-document"));
            const QString sourceLabel = project.kind == QStringLiteral("favorite")
                                            ? i18nc("@item search result source", "★ Favorite")
                                            : project.kind == QStringLiteral("indexed")
                                                  ? i18nc("@item search result source", "File index")
                                                  : i18nc("@item search result source", "Recent");
            match.setSubtext(QStringLiteral("%1 · %2").arg(sourceLabel, project.path));
            match.setMatchCategory(i18n("Scrivener Projects"));
            match.setRelevance(entry.second);
            match.setData(project.path);
            match.setUrls({QUrl::fromLocalFile(project.path)});
            if (showReveal) {
                match.addAction(KRunner::Action(QStringLiteral("reveal"),
                                                QStringLiteral("folder-open"),
                                                i18n("Show in File Manager")));
            }
            context.addMatch(match);
        }
    }

    void run(const KRunner::RunnerContext &, const KRunner::QueryMatch &match) override
    {
        const QString path = match.data().toString();
        if (path.isEmpty()) return;
        const QString actionId = match.selectedAction().id();
        if (actionId == QStringLiteral("reveal")) {
            revealProject(path);
        } else {
            openProject(path, readConfig());
        }
    }
};

K_PLUGIN_CLASS_WITH_JSON(ScrivenerRunner, "scrivener-runner.json")
#include "krunnerplugin.moc"
