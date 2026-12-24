#include "projectmodel.h"
#include "configfile.h"

#include "projectactions.h"

#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QtConcurrentRun>

#include <algorithm>

using Projects::Project;

namespace {
int kindRank(const QString &kind)
{
    return kind == QLatin1String("favorite") ? 0 : kind == QLatin1String("recent") ? 1 : 2;
}

QList<Project> findProjects(const QString &query)
{
    const QJsonObject config = ConfigFile::read();
    if (query.isEmpty()) {
        // The index gives no useful order.
        QList<Project> all = Projects::searchableProjects(query, config, 0);
        std::stable_sort(all.begin(), all.end(), [](const Project &a, const Project &b) {
            const int first = kindRank(a.kind);
            const int second = kindRank(b.kind);
            return first != second ? first < second : first == 2 && a.name.localeAwareCompare(b.name) < 0;
        });
        return all;
    }

    // Unlike in KRunner nothing else is searched, so a single character is
    // enough, which already is a useful query in Chinese or Japanese.
    QList<Project> result;
    const auto matches = Projects::matchingProjects(query, Projects::searchableProjects(query, config, 1), config, 1);
    for (const auto &match : matches) result.append(match.first);
    std::stable_sort(result.begin(), result.end(),
                     [](const Project &a, const Project &b) { return kindRank(a.kind) < kindRank(b.kind); });
    return result;
}
} // namespace

ProjectModel::ProjectModel(QObject *parent)
    : QAbstractListModel(parent)
{
    const QIcon base = Projects::documentIcon();
    m_favoriteIcon = Projects::withBadge(base, Projects::Badge::Favorite);
    m_recentIcon = Projects::withBadge(base, Projects::Badge::Recent);
    m_indexedIcon = Projects::withBadge(base, Projects::Badge::Indexed);

    // Collects quick successive changes (typing, files written in steps).
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(120);
    connect(&m_refreshTimer, &QTimer::timeout, this, &ProjectModel::refresh);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_refreshTimer, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_refreshTimer, qOverload<>(&QTimer::start));
    // The file index does not tell when it changed.
    m_indexTimer.setInterval(5 * 60 * 1000);
    m_indexTimer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_indexTimer, &QTimer::timeout, this, &ProjectModel::refresh);
    m_indexTimer.start();
    refresh();
}

void ProjectModel::setQuery(const QString &query)
{
    const QString trimmed = query.trimmed();
    if (trimmed == m_query) return;
    m_query = trimmed;
    Q_EMIT queryChanged();
    setLoading(true);
    m_refreshTimer.start();
}

void ProjectModel::refresh()
{
    m_refreshTimer.stop();
    watchFiles();
    setLoading(true);
    const int generation = ++m_generation;
    auto *watcher = new QFutureWatcher<QList<Project>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, generation]() {
        watcher->deleteLater();
        if (generation != m_generation) return; // a newer search is running
        setProjects(watcher->result());
        setLoading(false);
    });
    watcher->setFuture(QtConcurrent::run(findProjects, m_query));
}

void ProjectModel::watchFiles()
{
    // Both files are usually replaced rather than rewritten, which ends a file
    // watch, so they are added again on each refresh. The directory is only
    // needed while a file does not exist yet.
    QStringList wanted;
    for (const QString &file : {ConfigFile::path(), Projects::sourceFile(ConfigFile::read())}) {
        const QFileInfo info(file);
        if (info.exists()) wanted.append(info.filePath());
        else if (QFileInfo::exists(info.path())) wanted.append(info.path());
    }
    const QDir folder = QFileInfo(ConfigFile::path()).dir();
    if (!folder.exists()) wanted.append(QFileInfo(folder.path()).path()); // made with the first settings saved
    const QStringList current = m_watcher.files() + m_watcher.directories();
    for (const QString &path : current) {
        if (!wanted.contains(path)) m_watcher.removePath(path);
    }
    for (const QString &path : std::as_const(wanted)) {
        if (!current.contains(path)) m_watcher.addPath(path);
    }
}

void ProjectModel::setLoading(bool loading)
{
    if (m_loading == loading) return;
    m_loading = loading;
    Q_EMIT loadingChanged();
}

void ProjectModel::setProjects(const QList<Project> &projects)
{
    const bool same = std::equal(projects.begin(), projects.end(), m_projects.begin(), m_projects.end(),
                                 [](const Project &a, const Project &b) {
                                     return a.kind == b.kind && a.path == b.path && a.exists == b.exists;
                                 });
    if (same) return; // keeps the scroll position and selection
    beginResetModel();
    m_projects = projects;
    endResetModel();
    Q_EMIT countChanged();
}

int ProjectModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant ProjectModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
    const Project &project = m_projects.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case NameRole: return project.name;
    case PathRole: return Projects::displayPath(project.path);
    case KindRole: return project.kind;
    case ExistsRole: return project.exists;
    case IconRole:
        switch (kindRank(project.kind)) {
        case 0: return m_favoriteIcon;
        case 1: return m_recentIcon;
        default: return m_indexedIcon;
        }
    default: return {};
    }
}

QHash<int, QByteArray> ProjectModel::roleNames() const
{
    return {{NameRole, "name"}, {PathRole, "path"}, {KindRole, "kind"}, {IconRole, "projectIcon"}, {ExistsRole, "exists"}};
}

void ProjectModel::open(int row) const
{
    if (row >= 0 && row < count()) Projects::openProject(m_projects.at(row).path, ConfigFile::read());
}

void ProjectModel::reveal(int row) const
{
    if (row >= 0 && row < count()) Projects::revealProject(m_projects.at(row).path);
}
