#include "launcher.h"
#include "winesupport.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

// Runs against a made-up home directory with a fake wine executable.
class LauncherTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_home;
    QString m_prefix;
    QString m_wine;

    QString write(const QString &relative, const QByteArray &data, bool executable = false)
    {
        const QString path = m_home.filePath(relative);
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) qFatal("cannot write test file");
        file.write(data);
        file.close();
        if (executable) file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return path;
    }

    QStringList wineCall(const QString &target) const
    {
        return {QStringLiteral("env"), QStringLiteral("WINEPREFIX=") + m_prefix, m_wine,
                QStringLiteral("C:\\Program Files\\Scrivener3\\Scrivener.exe"), target};
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_home.isValid());
        m_prefix = m_home.filePath(QStringLiteral("my prefix"));
        m_wine = write(QStringLiteral("bin/wine"), "#!/bin/sh\n", true);
        qputenv("HOME", m_home.path().toUtf8());
        qputenv("XDG_DATA_HOME", m_home.filePath(QStringLiteral("share")).toUtf8());
        qputenv("PATH", m_home.filePath(QStringLiteral("bin")).toUtf8());

        write(QStringLiteral("my prefix/drive_c/Program Files/Scrivener3/Scrivener.exe"), "");
        write(QStringLiteral("my prefix/drive_c/users/me/Documents/One.scriv/One.scrivx"), "");
        write(QStringLiteral("docs/Essay Collection.scriv/Essay Collection.scrivx"), "");
        QDir(m_prefix).mkpath(QStringLiteral("dosdevices"));
        QVERIFY(QFile::link(QStringLiteral("../drive_c"), m_prefix + QStringLiteral("/dosdevices/c:")));
        QVERIFY(QFile::link(QStringLiteral("/"), m_prefix + QStringLiteral("/dosdevices/z:")));
        write(QStringLiteral("my prefix/system.reg"),
              "WINE REGISTRY Version 2\n\n"
              "[Software\\\\Classes\\\\scrivener.package\\\\shell\\\\open\\\\command] 1\n#time=1\n"
              "@=\"\\\"C:\\\\Program Files\\\\Scrivener3\\\\Scrivener.exe\\\" \\\"%1\\\"\"\n");
        write(QStringLiteral("my prefix/user.reg"),
              "WINE REGISTRY Version 2\n\n"
              "[Software\\\\Other] 1\n\"Recent\"=\"C:\\\\wrong\"\n\n"
              "[Software\\\\LiteratureAndLatte\\\\ScrivenerQt6] 1\n#time=1\n"
              "\"FavoriteProjects\"=str(7):\"Z:/a/\\x957f\\x7bc7.scriv\\0\"\n"
              "\"Recent\"=str(7):\"Z:/a/b.scriv\\0C:/USERS/me/documents/One.scriv\\0\"\n"
              "\"Hex\"=hex(7):41,00,62,00,\\\n  00,00,2d,4e,00,00,00,00\n\n"
              "[Software\\\\LiteratureAndLatte\\\\ScrivenerQt6\\\\Options] 1\n\"Recent\"=\"no\"\n");

        write(QStringLiteral("share/applications/wine-protocol-x-scrivener-item.desktop"),
              "[Desktop Entry]\nExec=wine start %u\n");
        write(QStringLiteral("share/applications/wine/Scrivener 3/Uninstall Scrivener.desktop"),
              "[Desktop Entry]\nExec=/bin/uninstall-me\n");
        write(QStringLiteral("share/applications/wine/Scrivener 3/Scrivener.desktop"),
              "[Desktop Entry]\nExec=env \"WINEPREFIX=" + m_prefix.toUtf8() + "\" wine \"C:\\\\\\\\Scrivener.lnk\"\n");
    }

    void registryLists()
    {
        const auto lists = WineSupport::projectLists(m_prefix);
        QVERIFY(lists.found);
        QCOMPARE(lists.favorites, QStringList{QStringLiteral("Z:/a/长篇.scriv")});
        QCOMPARE(lists.recent.size(), 2);
        const auto key = WineSupport::readKey(m_prefix + QStringLiteral("/user.reg"),
                                              QStringLiteral("software\\literatureandlatte\\scrivenerqt6"));
        QCOMPARE(key.values.value(QStringLiteral("hex")), (QStringList{QStringLiteral("Ab"), QStringLiteral("中")}));
        QVERIFY(!WineSupport::projectLists(QStringLiteral("/nonexistent")).found);
    }

    void pathMapping()
    {
        const QString project = m_prefix + QStringLiteral("/drive_c/users/me/Documents/One.scriv");
        QCOMPARE(WineSupport::toUnixPath(m_prefix, QStringLiteral("C:/USERS/me/documents/One.scriv")), project);
        QCOMPARE(WineSupport::toUnixPath(m_prefix, QStringLiteral("z:\\a\\b.scriv")), QStringLiteral("/a/b.scriv"));
        QCOMPARE(WineSupport::toUnixPath(m_prefix, QStringLiteral("Q:/gone.scriv")), QString());
        QCOMPARE(WineSupport::toWindowsPath(m_prefix, project), QStringLiteral("C:\\users\\me\\Documents\\One.scriv"));
        QCOMPARE(WineSupport::toWindowsPath(m_prefix, QStringLiteral("/a/b c")), QStringLiteral("Z:\\a\\b c"));
    }

    void registryLaunch()
    {
        const QString folder = m_prefix + QStringLiteral("/drive_c/users/me/Documents/One.scriv");
        QJsonObject config{{QStringLiteral("settings_source"), QStringLiteral("registry")},
                           {QStringLiteral("wine_prefix"), QStringLiteral("~/my prefix")},
                           {QStringLiteral("open_target"), QStringLiteral("project")}};
        const QString target = QStringLiteral("C:\\users\\me\\Documents\\One.scriv\\One.scrivx");
        QCOMPARE(Launcher::buildCommand(folder, config), wineCall(target));

        config[QStringLiteral("launch_command")] = QStringLiteral("nice {cmd} {path} --p={project}");
        QCOMPARE(Launcher::buildCommand(folder, config),
                 QStringList{QStringLiteral("nice")} + wineCall(target) + QStringList{QStringLiteral("--p=") + folder});
    }

    void detectsWineFromStartMenuEntry()
    {
        if (QFile::exists(QStringLiteral("/usr/share/applications/scrivener.desktop"))) QSKIP("native Scrivener installed");
        const QString folder = m_home.filePath(QStringLiteral("docs/Essay Collection.scriv"));
        QString target = QStringLiteral("Z:") + folder + QStringLiteral("/Essay Collection.scrivx");
        target.replace(QLatin1Char('/'), QLatin1Char('\\'));
        QCOMPARE(Launcher::buildCommand(folder, {}), wineCall(target));
    }

    void templateKeepsSpaces()
    {
        const QString folder = m_home.filePath(QStringLiteral("docs/Essay Collection.scriv"));
        const QString file = folder + QStringLiteral("/Essay Collection.scrivx");
        QJsonObject config{{QStringLiteral("scrivener_command"), QStringLiteral("\"/opt/My App/scrivener\" -x")}};
        const QStringList expected{QStringLiteral("env"), QStringLiteral("A=1"), QStringLiteral("/opt/My App/scrivener"),
                                   QStringLiteral("-x"), file};
        for (const QString &text : {QStringLiteral("env A=1 {cmd} {path}"), QStringLiteral("env A=1 {cmd} \"{path}\""),
                                    QStringLiteral("env A=1 {exe} {unixpath}")}) {
            config[QStringLiteral("launch_command")] = text;
            QCOMPARE(Launcher::buildCommand(folder, config), expected);
        }
    }
};

QTEST_GUILESS_MAIN(LauncherTest)
#include "launchertest.moc"
