// Read-only access to a Wine prefix: registry files, drive mappings and the
// location of Scrivener.exe. Nothing here starts Wine or modifies the prefix.
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

namespace WineSupport {
struct RegistryKey {
    bool found = false;
    QHash<QString, QStringList> values; // lower-case value name -> strings; "@" is the default value
};

struct ProjectLists {
    bool found = false;
    QStringList favorites;
    QStringList recent;
};

// Expands "~/" and falls back to ~/.wine when nothing is configured.
QString resolvePrefix(const QString &configured);

// Reads the string values of one key from a user.reg / system.reg file.
RegistryKey readKey(const QString &regFile, const QString &key);

// Scrivener's favorite and recent projects, as stored (Windows paths).
ProjectLists projectLists(const QString &prefix);

QString toUnixPath(const QString &prefix, const QString &path);
QString toWindowsPath(const QString &prefix, const QString &path);

// Windows path of the installed Scrivener.exe, or an empty string.
QString scrivenerExe(const QString &prefix);
}
