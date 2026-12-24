#pragma once

#include "projects.h"

#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QIcon>
#include <QTimer>
#include <qqmlregistration.h>

// All projects (favorites, recent, those in the file index), or the search results while a query is set.
// Rows are grouped by kind: favorites, recent, file index.
class ProjectModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)

public:
    enum Role { NameRole = Qt::UserRole + 1, PathRole, KindRole, IconRole, ExistsRole };

    explicit ProjectModel(QObject *parent = nullptr);

    QString query() const { return m_query; }
    void setQuery(const QString &query);
    int count() const { return int(m_projects.size()); }
    bool isLoading() const { return m_loading; }

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void open(int row) const;
    Q_INVOKABLE void reveal(int row) const;
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void queryChanged();
    void countChanged();
    void loadingChanged();

private:
    void watchFiles();
    void setLoading(bool loading);
    void setProjects(const QList<Projects::Project> &projects);

    QString m_query;
    QList<Projects::Project> m_projects;
    QFileSystemWatcher m_watcher;
    QTimer m_refreshTimer;
    QTimer m_indexTimer;
    int m_generation = 0;
    bool m_loading = false;
    QIcon m_favoriteIcon;
    QIcon m_recentIcon;
    QIcon m_indexedIcon;
};
