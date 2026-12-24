#include "configfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

namespace {
QString inConfigHome(const QString &file)
{
    return QDir(qEnvironmentVariable("XDG_CONFIG_HOME", QDir::homePath() + QStringLiteral("/.config"))).filePath(file);
}
} // namespace

namespace ConfigFile {
QString path()
{
    return inConfigHome(QStringLiteral("scrivener-runner/config.json"));
}

QString defaultSettingsFile()
{
    return inConfigHome(QStringLiteral("Scrivener/Scrivener.conf"));
}

QJsonObject read()
{
    QFile file(path());
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &error);
    return error.error == QJsonParseError::NoError && doc.isObject() ? doc.object() : QJsonObject{};
}

QJsonObject defaults()
{
    return {
        {QStringLiteral("settings_source"), QStringLiteral("file")},
        {QStringLiteral("settings_file"), QString()},
        {QStringLiteral("wine_prefix"), QString()},
        {QStringLiteral("include_favorites"), true},
        {QStringLiteral("include_recent"), true},
        {QStringLiteral("include_missing"), false},
        {QStringLiteral("max_results"), 15},
        {QStringLiteral("trigger_keywords"), QJsonArray{QStringLiteral("scrivener"), QStringLiteral("scriv")}},
        {QStringLiteral("search_indexed_scrivx"), false},
        {QStringLiteral("index_cache_seconds"), 30},
        {QStringLiteral("open_target"), QStringLiteral("scrivx")},
        {QStringLiteral("scrivener_command"), QString()},
        {QStringLiteral("launch_command"), QString()},
        {QStringLiteral("show_reveal_action"), true},
    };
}

bool write(const QJsonObject &values, QString *error)
{
    QJsonObject out = read();
    for (auto it = values.begin(); it != values.end(); ++it) {
        out[it.key()] = it.value();
    }
    QDir().mkpath(QFileInfo(path()).absolutePath());
    QSaveFile file(path());
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(out).toJson(QJsonDocument::Indented));
        if (file.commit()) {
            QFile::setPermissions(path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
            return true;
        }
    }
    *error = file.errorString();
    return false;
}
} // namespace ConfigFile
