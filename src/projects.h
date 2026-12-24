// Finding and matching Scrivener projects. Shared by the KRunner plugin and the
// Plasma widget, so both return the same results.
#pragma once

#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>

namespace Projects {
struct Project {
    QString kind; // "favorite", "recent" or "indexed"
    QString name;
    QString path;
    bool exists = false;
};

// The file the favorite and recent projects are read from: Scrivener.conf or user.reg.
QString sourceFile(const QJsonObject &config);

// Favorite and recent projects.
QList<Project> collectProjects(const QJsonObject &config);

// Same, plus projects from the file index if enabled and a name was typed.
// May wait for baloosearch, so do not call it in a GUI thread.
QList<Project> searchableProjects(const QString &query, const QJsonObject &config, int minLength = 2);

QList<QPair<Project, qreal>> matchingProjects(const QString &query, const QList<Project> &projects,
                                              const QJsonObject &config, int minLength = 2);

// Path for display, with the home directory shortened to "~".
QString displayPath(const QString &path);
}
