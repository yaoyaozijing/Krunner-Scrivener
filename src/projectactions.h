// Opening projects and the icons shown for them. Shared by the KRunner plugin
// and the Plasma widget.
#pragma once

#include <QIcon>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace Projects {
// Starts a program outside of the calling process' systemd unit.
void launch(const QStringList &command);

void openProject(const QString &path, const QJsonObject &config);
void revealProject(const QString &path);

// Icon of the .scrivx document type, as registered by Wine or a native package.
QIcon documentIcon();

enum class Badge { Favorite, Recent, Indexed };
QIcon withBadge(const QIcon &base, Badge badge);
}
