// ~/.config/scrivener-runner/config.json, shared by the KRunner plugin, its
// settings dialog and the Plasma widget.
#pragma once

#include <QJsonObject>
#include <QString>

namespace ConfigFile {
QString path();

// As stored; empty if there is none.
QJsonObject read();

QJsonObject defaults();

// Scrivener.conf in its default place.
QString defaultSettingsFile();

// Stores [values]; all other keys are kept. False with [error] set on failure.
bool write(const QJsonObject &values, QString *error);
}
