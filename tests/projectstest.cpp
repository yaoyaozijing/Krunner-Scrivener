#include "projectmodel.h"
#include "configfile.h"
#include "projects.h"
#include "searchconfig.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QSignalSpy>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QTest>

// Runs against a made-up home directory; never touches real settings.
class ProjectsTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_home;

    void write(const QString &relative, const QByteArray &data)
    {
        const QString path = m_home.filePath(relative);
        QDir().mkpath(QFileInfo(path).absolutePath());
        // Replaces the file like Scrivener and the settings dialog do.
        QFile::remove(path);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) qFatal("cannot write test file");
        file.write(data);
    }

    void addProject(const QString &name)
    {
        write(QStringLiteral("docs/%1.scriv/%1.scrivx").arg(name), "");
    }

    void writeSettings(const QStringList &favorites, const QStringList &recent)
    {
        const auto list = [this](const QStringList &names) {
            QStringList paths;
            for (const QString &name : names) paths.append(QStringLiteral("\"%1/docs/%2.scriv\"").arg(m_home.path(), name));
            return paths.join(QStringLiteral(", ")).toUtf8();
        };
        write(QStringLiteral("config/Scrivener/Scrivener.conf"),
              "[General]\nFavoriteProjects=" + list(favorites) + "\nRecent=" + list(recent) + "\n");
    }

    static QStringList rows(const ProjectModel &model)
    {
        QStringList result;
        for (int i = 0; i < model.rowCount(); ++i) {
            const QModelIndex index = model.index(i);
            result.append(index.data(ProjectModel::KindRole).toString().left(1) + QLatin1Char(':')
                          + index.data(ProjectModel::NameRole).toString());
        }
        return result;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_home.isValid());
        qputenv("HOME", m_home.path().toUtf8());
        qputenv("XDG_CONFIG_HOME", m_home.filePath(QStringLiteral("config")).toUtf8());
        for (const QString &name : {QStringLiteral("Novel"), QStringLiteral("Essay, One"), QStringLiteral("长篇"),
                                    QStringLiteral("Novel Two")}) {
            addProject(name);
        }
        writeSettings({QStringLiteral("Novel Two"), QStringLiteral("长篇")},
                      {QStringLiteral("Novel"), QStringLiteral("长篇"), QStringLiteral("Essay, One"), QStringLiteral("Gone")});
    }

    void listsFavoritesThenRecent()
    {
        ProjectModel model;
        QTRY_COMPARE(rows(model), (QStringList{QStringLiteral("f:Novel Two"), QStringLiteral("f:长篇"),
                                               QStringLiteral("r:Novel"), QStringLiteral("r:Essay, One")}));
        QCOMPARE(model.index(0).data(ProjectModel::PathRole).toString(), QStringLiteral("~/docs/Novel Two.scriv"));
        QVERIFY(!model.index(0).data(ProjectModel::IconRole).value<QIcon>().isNull());
    }

    void searchKeepsGroups()
    {
        ProjectModel model;
        // "Novel" matches the recent project better, favorites still come first.
        model.setQuery(QStringLiteral(" novel "));
        QTRY_COMPARE(rows(model), (QStringList{QStringLiteral("f:Novel Two"), QStringLiteral("r:Novel")}));
        model.setQuery(QStringLiteral("长"));
        QTRY_COMPARE(rows(model), QStringList{QStringLiteral("f:长篇")});
        model.setQuery(QStringLiteral("nothing"));
        QTRY_COMPARE(model.count(), 0);
        model.setQuery(QString());
        QTRY_COMPARE(model.count(), 4);
    }

    // Without a query the whole index is listed, without a limit.
    void listsIndex()
    {
        QByteArray script = "#!/bin/sh\n";
        const QStringList names{QStringLiteral("Zebra"), QStringLiteral("Alpha"), QStringLiteral("Novel")};
        for (const QString &name : names) {
            addProject(name);
            script += "echo '" + m_home.filePath(QStringLiteral("docs/%1.scriv/%1.scrivx").arg(name)).toUtf8() + "'\n";
        }
        write(QStringLiteral("bin/baloosearch6"), script);
        QFile::setPermissions(m_home.filePath(QStringLiteral("bin/baloosearch6")), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", QByteArray(m_home.filePath(QStringLiteral("bin")).toUtf8() + ":" + path));
        write(QStringLiteral("config/scrivener-runner/config.json"),
              "{\"search_indexed_scrivx\": true, \"index_cache_seconds\": 0, \"max_results\": 1}");

        ProjectModel model;
        QTRY_COMPARE(rows(model), (QStringList{QStringLiteral("f:Novel Two"), QStringLiteral("f:长篇"), QStringLiteral("r:Novel"),
                                               QStringLiteral("r:Essay, One"), QStringLiteral("i:Alpha"), QStringLiteral("i:Zebra")}));
        model.setQuery(QStringLiteral("alp"));
        QTRY_COMPARE(rows(model), QStringList{QStringLiteral("i:Alpha")});

        qputenv("PATH", path);
        QVERIFY(QDir(m_home.filePath(QStringLiteral("config/scrivener-runner"))).removeRecursively());
    }

    // Saved from the widget's settings page: shown at once, other keys kept.
    void savesSettings()
    {
        ProjectModel model; // the folder does not exist yet
        QTRY_COMPARE(model.count(), 4);
        SearchConfig config;
        QCOMPARE(config.stored().value(QStringLiteral("max_results")).toInt(), 15);
        QCOMPARE(config.save({{QStringLiteral("include_recent"), false}}), QString());
        QTRY_COMPARE(rows(model), (QStringList{QStringLiteral("f:Novel Two"), QStringLiteral("f:长篇")}));

        write(QStringLiteral("config/scrivener-runner/config.json"), "{\"own\": [1], \"include_recent\": false, \"max_results\": \"x\"}");
        QCOMPARE(config.stored().value(QStringLiteral("max_results")).toInt(), 15);
        QCOMPARE(config.stored().value(QStringLiteral("include_recent")).toBool(), false);
        QCOMPARE(config.save({{QStringLiteral("include_recent"), true}}), QString());
        QCOMPARE(ConfigFile::read(), (QJsonObject{{QStringLiteral("own"), QJsonArray{1}}, {QStringLiteral("include_recent"), true},
                                                  {QStringLiteral("max_results"), QStringLiteral("x")}}));
        QTRY_COMPARE(model.count(), 4);
        QCOMPARE(SearchConfig::prefixState(m_home.path()), SearchConfig::NoRegistry);
        QVERIFY(QDir(m_home.filePath(QStringLiteral("config/scrivener-runner"))).removeRecursively());
    }

    void runnerNeedsTwoCharacters()
    {
        const auto projects = Projects::collectProjects({});
        QVERIFY(Projects::matchingProjects(QStringLiteral("n"), projects, {}).isEmpty());
        QCOMPARE(Projects::matchingProjects(QStringLiteral("n"), projects, {}, 1).size(), 3);
        QCOMPARE(Projects::matchingProjects(QStringLiteral("scriv"), projects, {}).size(), 4);
    }

    void followsChangedSettings()
    {
        ProjectModel model;
        QTRY_COMPARE(model.count(), 4);
        for (int i = 0; i < 2; ++i) { // the watch has to survive replacing the file
            writeSettings({}, {QStringLiteral("Novel")});
            QTRY_COMPARE(rows(model), QStringList{QStringLiteral("r:Novel")});
            writeSettings({QStringLiteral("Novel")}, {});
            QTRY_COMPARE(rows(model), QStringList{QStringLiteral("f:Novel")});
        }
        // A config file that did not exist before is noticed, too.
        QDir().mkpath(m_home.filePath(QStringLiteral("config/scrivener-runner")));
        model.refresh();
        write(QStringLiteral("config/scrivener-runner/config.json"), "{\"include_favorites\": false}");
        QTRY_COMPARE(model.count(), 0);
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    ProjectsTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "projectstest.moc"
