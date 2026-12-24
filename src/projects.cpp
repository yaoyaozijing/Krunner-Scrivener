#include "projects.h"

#include "configfile.h"
#include "launcher.h"
#include "winesupport.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

using Projects::Project;

namespace {
QString settingsFile(const QJsonObject &config)
{
    const QString custom = config.value(QStringLiteral("settings_file")).toString().trimmed();
    if (!custom.isEmpty()) {
        return QDir::cleanPath(custom.startsWith(QStringLiteral("~/"))
                                   ? QDir::homePath() + custom.mid(1)
                                   : custom);
    }
    return ConfigFile::defaultSettingsFile();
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

// The same project can be reached through different paths, e.g. when a Wine
// prefix links its Documents folder to the one in the home directory.
QString projectKey(const QString &path)
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    return canonical.isEmpty() ? path : canonical;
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

bool hasSpecificSearchTerm(const QString &query, const QJsonObject &config, int minLength)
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
    return q.size() >= minLength;
}
} // namespace

namespace Projects {
QString sourceFile(const QJsonObject &config)
{
    if (!Launcher::usesRegistry(config)) return settingsFile(config);
    const QString prefix = WineSupport::resolvePrefix(config.value(QStringLiteral("wine_prefix")).toString());
    return QDir(prefix).filePath(QStringLiteral("user.reg"));
}

QList<Project> collectProjects(const QJsonObject &config)
{
    QStringList favorites;
    QStringList recent;
    if (Launcher::usesRegistry(config)) {
        const QString prefix = WineSupport::resolvePrefix(config.value(QStringLiteral("wine_prefix")).toString());
        const WineSupport::ProjectLists lists = WineSupport::projectLists(prefix);
        for (const QString &path : lists.favorites) favorites.append(WineSupport::toUnixPath(prefix, path));
        for (const QString &path : lists.recent) recent.append(WineSupport::toUnixPath(prefix, path));
    } else {
        QSettings settings(settingsFile(config), QSettings::IniFormat);
        favorites = settingList(settings, QStringLiteral("FavoriteProjects"));
        recent = settingList(settings, QStringLiteral("Recent"));
    }
    const bool includeMissing = config.value(QStringLiteral("include_missing")).toBool(false);

    QList<Project> result;
    QSet<QString> seen;
    const auto append = [&](const QStringList &paths, const QString &kind) {
        for (const QString &raw : paths) {
            if (raw.trimmed().isEmpty()) continue;
            const QString path = normalizedPath(raw);
            const QString key = projectKey(path);
            if (seen.contains(key)) continue;
            seen.insert(key);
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

QList<Project> searchableProjects(const QString &query, const QJsonObject &config, int minLength)
{
    QList<Project> projects = collectProjects(config);
    if (!hasSpecificSearchTerm(query, config, minLength)) return projects;
    QSet<QString> knownPaths;
    for (const Project &project : std::as_const(projects)) knownPaths.insert(projectKey(project.path));
    for (const Project &project : collectIndexedScrivx(config)) {
        const QString key = projectKey(project.path);
        if (!knownPaths.contains(key)) {
            knownPaths.insert(key);
            projects.append(project);
        }
    }
    return projects;
}

QList<QPair<Project, qreal>> matchingProjects(const QString &query,
                                               const QList<Project> &projects,
                                               const QJsonObject &config,
                                               int minLength)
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
    if (!showAll && q.size() < minLength) return {};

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
        qreal score = showAll ? 0.5 : (name == q ? 0.94 : (name.startsWith(q) ? 0.85 : 0.7));
        // Keeps favorites, recent and indexed projects in this order when they match equally well.
        score += project.kind == QStringLiteral("favorite") ? 0.05
            : project.kind == QStringLiteral("recent") ? 0.03 : 0.01;
        score -= qMin<qsizetype>(i, 50) * 0.0002;
        matches.append({project, qMin(score, 1.0)});
    }
    std::stable_sort(matches.begin(), matches.end(),
                     [](const auto &a, const auto &b) { return a.second > b.second; });
    const int maxResults = qMax(1, config.value(QStringLiteral("max_results")).toInt(15));
    while (matches.size() > maxResults) matches.removeLast();
    return matches;
}
QString displayPath(const QString &path)
{
    const QString home = QDir::homePath() + QLatin1Char('/');
    return path.startsWith(home) ? QStringLiteral("~/") + path.mid(home.size()) : path;
}
} // namespace Projects
