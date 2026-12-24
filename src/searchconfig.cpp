#include "searchconfig.h"

#include "configfile.h"
#include "winesupport.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QStandardPaths>

QVariantMap SearchConfig::stored() const
{
    QJsonObject values = ConfigFile::defaults();
    const QJsonObject file = ConfigFile::read();
    for (auto it = file.begin(); it != file.end(); ++it) {
        // One of the wrong type counts as not stored, as it does when searching.
        if (!values.contains(it.key()) || values.value(it.key()).type() == it.value().type()) values[it.key()] = it.value();
    }
    return values.toVariantMap();
}

QString SearchConfig::defaultSettingsFile()
{
    return ConfigFile::defaultSettingsFile();
}

QString SearchConfig::defaultWinePrefix()
{
    return WineSupport::resolvePrefix(QString());
}

bool SearchConfig::indexAvailable()
{
    return !QStandardPaths::findExecutable(QStringLiteral("baloosearch6")).isEmpty()
        || !QStandardPaths::findExecutable(QStringLiteral("baloosearch")).isEmpty();
}

QString SearchConfig::save(const QVariantMap &values)
{
    QString error;
    ConfigFile::write(QJsonObject::fromVariantMap(values), &error);
    Q_EMIT storedChanged();
    return error;
}

SearchConfig::PrefixState SearchConfig::prefixState(const QString &prefix)
{
    const QString path = WineSupport::resolvePrefix(prefix);
    if (!QFileInfo(QDir(path).filePath(QStringLiteral("user.reg"))).isFile()) return NoRegistry;
    return WineSupport::projectLists(path).found ? PrefixReady : NoScrivener;
}

QString SearchConfig::localPath(const QUrl &url)
{
    return url.toLocalFile();
}
