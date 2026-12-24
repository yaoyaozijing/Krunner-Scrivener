// Works out which command opens a Scrivener project.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace Launcher {
// True when projects are read from a Wine registry instead of Scrivener.conf.
bool usesRegistry(const QJsonObject &config);

// Program followed by its arguments; empty if the command is unusable.
QStringList buildCommand(const QString &projectPath, const QJsonObject &config);
}
