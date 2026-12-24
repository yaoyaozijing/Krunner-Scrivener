#include "projectactions.h"
#include "configfile.h"
#include "projects.h"

#include <KLocalizedString>
#include <KPluginFactory>
#include <KRunner/AbstractRunner>
#include <KRunner/Action>
#include <KRunner/QueryMatch>
#include <KRunner/RunnerContext>

#include <QIcon>
#include <QJsonObject>
#include <QSet>
#include <QUrl>

using namespace Projects;

class ScrivenerRunner final : public KRunner::AbstractRunner
{
    Q_OBJECT
public:
    ScrivenerRunner(QObject *parent, const KPluginMetaData &metadata, const QVariantList &args)
        : KRunner::AbstractRunner(parent, metadata)
    {
        Q_UNUSED(args);

        setObjectName(QStringLiteral("ScrivenerRunner"));
        setMinLetterCount(2);

        // Built here because runners are created in the GUI thread, while match() is not called there.
        const QIcon base = documentIcon();
        m_favoriteIcon = withBadge(base, Badge::Favorite);
        m_recentIcon = withBadge(base, Badge::Recent);
        m_indexedIcon = withBadge(base, Badge::Indexed);
        addSyntax(QStringLiteral("scrivener :q:"), i18n("Search Scrivener favorite and recent projects"));
        addSyntax(QStringLiteral(":q:"), i18n("Search Scrivener projects by name"));
    }

    void match(KRunner::RunnerContext &context) override
    {
        const QString query = context.query();
        if (!context.isValid()) return;
        const QJsonObject config = ConfigFile::read();
        const QList<Project> projects = searchableProjects(query, config);
        const auto matches = matchingProjects(query, projects, config);
        const bool showReveal = config.value(QStringLiteral("show_reveal_action")).toBool(true);

        for (const auto &entry : matches) {
            if (!context.isValid()) return;
            const Project &project = entry.first;
            KRunner::QueryMatch match(this);
            match.setId(project.path);
            match.setText(project.name);
            const QString sourceLabel = project.kind == QStringLiteral("favorite")
                                            ? i18nc("@item search result source", "★ Favorite")
                                            : project.kind == QStringLiteral("indexed")
                                                  ? i18nc("@item search result source", "File index")
                                                  : i18nc("@item search result source", "Recent");
            match.setSubtext(QStringLiteral("%1 · %2").arg(sourceLabel, displayPath(project.path)));
            // KRunner shows the subtext of the selected result only, so the
            // source has to be visible from the group and the icon as well.
            // Slightly different group weights keep the groups in a fixed order
            // without moving them away from KRunner's default (Moderate, 50).
            const int groupRank = project.kind == QStringLiteral("favorite") ? 0
                : project.kind == QStringLiteral("recent") ? 1 : 2;
            match.setCategoryRelevance(static_cast<KRunner::QueryMatch::CategoryRelevance>(
                qToUnderlying(KRunner::QueryMatch::CategoryRelevance::Moderate) - groupRank));
            if (project.kind == QStringLiteral("favorite")) {
                match.setMatchCategory(i18nc("@title:group search results", "Scrivener Favorites"));
                match.setIcon(m_favoriteIcon);
            } else if (project.kind == QStringLiteral("indexed")) {
                match.setMatchCategory(i18nc("@title:group search results", "Scrivener File Index"));
                match.setIcon(m_indexedIcon);
            } else {
                match.setMatchCategory(i18nc("@title:group search results", "Scrivener Recent"));
                match.setIcon(m_recentIcon);
            }
            match.setRelevance(entry.second);
            match.setData(project.path);
            match.setUrls({QUrl::fromLocalFile(project.path)});
            if (showReveal) {
                match.addAction(KRunner::Action(QStringLiteral("reveal"),
                                                QStringLiteral("folder-open"),
                                                i18n("Show in File Manager")));
            }
            context.addMatch(match);
        }
    }

    void run(const KRunner::RunnerContext &, const KRunner::QueryMatch &match) override
    {
        const QString path = match.data().toString();
        if (path.isEmpty()) return;
        const QString actionId = match.selectedAction().id();
        if (actionId == QStringLiteral("reveal")) {
            revealProject(path);
        } else {
            openProject(path, ConfigFile::read());
        }
    }

private:
    QIcon m_favoriteIcon;
    QIcon m_recentIcon;
    QIcon m_indexedIcon;
};

K_PLUGIN_CLASS_WITH_JSON(ScrivenerRunner, "scrivener-runner.json")
#include "krunnerplugin.moc"
