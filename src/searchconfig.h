#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <qqmlregistration.h>

// The search settings for the widget's settings page.
class SearchConfig : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // Every setting by its key in the file, defaults for those not stored.
    Q_PROPERTY(QVariantMap stored READ stored NOTIFY storedChanged)
    Q_PROPERTY(QString defaultSettingsFile READ defaultSettingsFile CONSTANT)
    Q_PROPERTY(QString defaultWinePrefix READ defaultWinePrefix CONSTANT)
    Q_PROPERTY(bool indexAvailable READ indexAvailable CONSTANT)

public:
    enum PrefixState { NoRegistry, NoScrivener, PrefixReady };
    Q_ENUM(PrefixState)

    using QObject::QObject;

    QVariantMap stored() const;
    static QString defaultSettingsFile();
    static QString defaultWinePrefix();
    static bool indexAvailable();

    // Returns the error, empty when saved.
    Q_INVOKABLE QString save(const QVariantMap &values);
    Q_INVOKABLE static SearchConfig::PrefixState prefixState(const QString &prefix);
    Q_INVOKABLE static QString localPath(const QUrl &url);

Q_SIGNALS:
    void storedChanged();
};
