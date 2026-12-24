// Settings dialog (KCModule) for the Scrivener KRunner plugin.
//
// KDE's "Search" settings page shows a configure button for every runner whose
// metadata contains "X-KDE-ConfigModule". This module is loaded from there.
//
// It edits the same ~/.config/scrivener-runner/config.json that the runner
// reads, so existing configs keep working and unknown keys are preserved.

#include "configfile.h"
#include "winesupport.h"

#include <KCModule>
#include <KLocalizedString>
#include <KPluginFactory>

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace {
const QStringList kDefaultKeywords{QStringLiteral("scrivener"), QStringLiteral("scriv")};

QStringList parseKeywords(const QString &text)
{
    QStringList result;
    const QStringList parts = text.split(QRegularExpression(QStringLiteral("[,，;；\\s]+")),
                                         Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString keyword = part.trimmed().toLower();
        if (!keyword.isEmpty() && !result.contains(keyword)) {
            result.append(keyword);
        }
    }
    return result;
}

} // namespace

class ScrivenerConfig final : public KCModule
{
    Q_OBJECT
public:
    ScrivenerConfig(QObject *parent, const KPluginMetaData &data)
        : KCModule(parent, data)
    {
        buildUi();
        load();
    }

    void load() override
    {
        const QJsonObject c = ConfigFile::read();
        const QJsonObject d = ConfigFile::defaults();
        const auto str = [&](const char *key) {
            return c.value(QLatin1String(key)).toString(d.value(QLatin1String(key)).toString());
        };
        const auto flag = [&](const char *key) {
            return c.value(QLatin1String(key)).toBool(d.value(QLatin1String(key)).toBool());
        };
        const auto num = [&](const char *key) {
            return c.value(QLatin1String(key)).toInt(d.value(QLatin1String(key)).toInt());
        };

        QString command = str("scrivener_command");

        QStringList keywords;
        const QJsonArray configured = c.value(QStringLiteral("trigger_keywords")).toArray();
        for (const QJsonValue &v : configured) {
            if (v.isString()) keywords.append(v.toString());
        }
        if (keywords.isEmpty()) keywords = kDefaultKeywords;

        applyValues(str("settings_source"), str("settings_file"), str("wine_prefix"), flag("include_favorites"), flag("include_recent"),
                    flag("include_missing"), num("max_results"), keywords.join(QStringLiteral(", ")),
                    flag("search_indexed_scrivx"), num("index_cache_seconds"), str("open_target"),
                    command, str("launch_command"), flag("show_reveal_action"));
        m_loaded = collect();
        updateState();
    }

    void save() override
    {
        const QJsonObject current = collect();
        QString error;
        if (!ConfigFile::write(current, &error)) {
            m_status->setText(i18n("Saving failed: %1", error));
            return;
        }
        m_status->clear();

        m_loaded = current;
        updateState();
        KCModule::save();
    }

    void defaults() override
    {
        const QJsonObject d = ConfigFile::defaults();
        QStringList keywords;
        for (const QJsonValue &v : d.value(QStringLiteral("trigger_keywords")).toArray()) {
            keywords.append(v.toString());
        }
        applyValues(d.value(QStringLiteral("settings_source")).toString(),
                    d.value(QStringLiteral("settings_file")).toString(),
                    d.value(QStringLiteral("wine_prefix")).toString(),
                    d.value(QStringLiteral("include_favorites")).toBool(),
                    d.value(QStringLiteral("include_recent")).toBool(),
                    d.value(QStringLiteral("include_missing")).toBool(),
                    d.value(QStringLiteral("max_results")).toInt(),
                    keywords.join(QStringLiteral(", ")),
                    d.value(QStringLiteral("search_indexed_scrivx")).toBool(),
                    d.value(QStringLiteral("index_cache_seconds")).toInt(),
                    d.value(QStringLiteral("open_target")).toString(),
                    d.value(QStringLiteral("scrivener_command")).toString(),
                    d.value(QStringLiteral("launch_command")).toString(),
                    d.value(QStringLiteral("show_reveal_action")).toBool());
        updateState();
        KCModule::defaults();
    }

private:
    static QLabel *hint(const QString &text, QWidget *parent)
    {
        auto *label = new QLabel(text, parent);
        label->setWordWrap(true);
        label->setForegroundRole(QPalette::PlaceholderText);
        return label;
    }

    void buildUi()
    {
        QWidget *root = widget();
        auto *layout = new QVBoxLayout(root);

        // ---- Project sources ----------------------------------------------
        auto *sources = new QGroupBox(i18nc("@title:group", "Project sources"), root);
        auto *sourcesForm = new QFormLayout(sources);
        m_sourcesForm = sourcesForm;

        m_source = new QComboBox(sources);
        m_source->addItem(i18nc("@item:inlistbox", "Scrivener settings file"), QStringLiteral("file"));
        m_source->addItem(i18nc("@item:inlistbox", "Wine registry"), QStringLiteral("registry"));
        sourcesForm->addRow(i18nc("@label:listbox", "Read projects from:"), m_source);

        m_settingsFile = new QLineEdit(sources);
        m_settingsFile->setClearButtonEnabled(true);
        m_settingsFile->setPlaceholderText(ConfigFile::defaultSettingsFile());
        auto *browse = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open")),
                                       i18nc("@action:button", "Browse…"), sources);
        auto *fileRow = new QHBoxLayout;
        fileRow->addWidget(m_settingsFile, 1);
        fileRow->addWidget(browse);
        sourcesForm->addRow(i18nc("@label:textbox", "Scrivener settings file:"), fileRow);
        m_fileRow = sourcesForm->rowCount() - 1;
        sourcesForm->addRow(QString(), hint(i18n("Leave empty to use the default location. The FavoriteProjects and Recent entries of this file are read."), sources));

        m_winePrefix = new QLineEdit(sources);
        m_winePrefix->setClearButtonEnabled(true);
        m_winePrefix->setPlaceholderText(WineSupport::resolvePrefix(QString()));
        auto *browsePrefix = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open-folder")),
                                             i18nc("@action:button", "Browse…"), sources);
        auto *prefixRow = new QHBoxLayout;
        prefixRow->addWidget(m_winePrefix, 1);
        prefixRow->addWidget(browsePrefix);
        sourcesForm->addRow(i18nc("@label:textbox", "Wine prefix:"), prefixRow);
        m_prefixRow = sourcesForm->rowCount() - 1;
        m_prefixHint = hint(QString(), sources);
        sourcesForm->addRow(QString(), m_prefixHint);

        m_includeFavorites = new QCheckBox(i18nc("@option:check", "Include favorite projects"), sources);
        m_includeRecent = new QCheckBox(i18nc("@option:check", "Include recent projects"), sources);
        m_includeMissing = new QCheckBox(i18nc("@option:check", "Show projects that no longer exist (broken paths)"), sources);
        sourcesForm->addRow(m_includeFavorites);
        sourcesForm->addRow(m_includeRecent);
        sourcesForm->addRow(m_includeMissing);
        layout->addWidget(sources);

        // ---- Search --------------------------------------------------
        auto *search = new QGroupBox(i18nc("@title:group", "Search"), root);
        auto *searchForm = new QFormLayout(search);

        m_keywords = new QLineEdit(search);
        m_keywords->setClearButtonEnabled(true);
        m_keywords->setPlaceholderText(kDefaultKeywords.join(QStringLiteral(", ")));
        searchForm->addRow(i18nc("@label:textbox", "Trigger keywords:"), m_keywords);
        searchForm->addRow(QString(), hint(i18n("Separate with commas. Typing only a keyword lists all favorite and recent projects; \"keyword name\" searches by project name."), search));

        m_maxResults = new QSpinBox(search);
        m_maxResults->setRange(1, 100);
        searchForm->addRow(i18nc("@label:spinbox", "Maximum number of results:"), m_maxResults);
        layout->addWidget(search);

        // ---- File index ----------------------------------------------
        auto *index = new QGroupBox(i18nc("@title:group", "File index (Baloo)"), root);
        auto *indexForm = new QFormLayout(index);

        m_searchIndexed = new QCheckBox(i18nc("@option:check", "Also search .scrivx projects in the Baloo file index"), index);
        indexForm->addRow(m_searchIndexed);

        m_indexCache = new QSpinBox(index);
        m_indexCache->setRange(0, 3600);
        m_indexCache->setSuffix(i18nc("@item:valuesuffix short for seconds", " s"));
        m_indexCache->setSpecialValueText(i18nc("@item special spinbox value", "No cache"));
        indexForm->addRow(i18nc("@label:spinbox", "Cache index results for:"), m_indexCache);

        const bool haveBaloo = !QStandardPaths::findExecutable(QStringLiteral("baloosearch6")).isEmpty()
            || !QStandardPaths::findExecutable(QStringLiteral("baloosearch")).isEmpty();
        indexForm->addRow(QString(), hint(haveBaloo
            ? i18n("baloosearch was found. The index is only queried when a specific project name is typed.")
            : i18n("baloosearch6 / baloosearch was not found. Install baloo first; without it this option has no effect."), index));
        layout->addWidget(index);

        // ---- Opening projects ----------------------------------------------
        auto *open = new QGroupBox(i18nc("@title:group", "Opening projects"), root);
        auto *openForm = new QFormLayout(open);

        m_openTarget = new QComboBox(open);
        m_openTarget->addItem(i18nc("@item:inlistbox", "Project file (.scrivx)"), QStringLiteral("scrivx"));
        m_openTarget->addItem(i18nc("@item:inlistbox", "Project folder (.scriv)"), QStringLiteral("project"));
        openForm->addRow(i18nc("@label:listbox", "Target passed to Scrivener:"), m_openTarget);
        openForm->addRow(QString(), hint(i18n("Scrivener running in Wine always receives the project file."), open));

        m_command = new QLineEdit(open);
        m_command->setClearButtonEnabled(true);
        m_command->setPlaceholderText(i18n("Auto-detect (.desktop file or scrivener in PATH)"));
        openForm->addRow(i18nc("@label:textbox", "Scrivener command:"), m_command);

        m_launch = new QLineEdit(open);
        m_launch->setClearButtonEnabled(true);
        m_launch->setPlaceholderText(i18n("e.g. env QT_QPA_PLATFORM=xcb {cmd} {path}"));
        openForm->addRow(i18nc("@label:textbox", "Custom launch command:"), m_launch);
        openForm->addRow(QString(), hint(i18n("Placeholders: {cmd} (the Scrivener command above), {path} (the target to open; a Windows path when Scrivener runs in Wine), {unixpath} (the same target as a Linux path), {project} (the project folder). If empty, the Scrivener command is run directly; if none is available, xdg-open is used."), open));

        m_showReveal = new QCheckBox(i18nc("@option:check", "Offer a \"Show in file manager\" action on results"), open);
        openForm->addRow(m_showReveal);
        layout->addWidget(open);

        m_status = new QLabel(root);
        m_status->setWordWrap(true);
        m_status->setForegroundRole(QPalette::LinkVisited);
        layout->addWidget(m_status);
        layout->addStretch(1);

        connect(browse, &QPushButton::clicked, this, [this]() {
            const QString start = m_settingsFile->text().isEmpty() ? ConfigFile::defaultSettingsFile()
                                                                   : m_settingsFile->text();
            const QString file = QFileDialog::getOpenFileName(
                widget(), i18nc("@title:window", "Select Scrivener Settings File"), QFileInfo(start).absolutePath(),
                i18n("Config files (*.conf *.ini);;All files (*)"));
            if (!file.isEmpty()) m_settingsFile->setText(file);
        });
        connect(browsePrefix, &QPushButton::clicked, this, [this]() {
            const QString dir = QFileDialog::getExistingDirectory(
                widget(), i18nc("@title:window", "Select Wine Prefix"), WineSupport::resolvePrefix(m_winePrefix->text()),
                QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
            if (!dir.isEmpty()) m_winePrefix->setText(dir);
        });
        connect(m_source, &QComboBox::currentIndexChanged, this, &ScrivenerConfig::updateSourceRows);
        connect(m_winePrefix, &QLineEdit::textChanged, this, &ScrivenerConfig::updateSourceRows);
        connect(m_searchIndexed, &QCheckBox::toggled, m_indexCache, &QWidget::setEnabled);

        for (QLineEdit *edit : {m_settingsFile, m_winePrefix, m_keywords, m_command, m_launch}) {
            connect(edit, &QLineEdit::textChanged, this, &ScrivenerConfig::updateState);
        }
        for (QCheckBox *box : {m_includeFavorites, m_includeRecent, m_includeMissing, m_searchIndexed, m_showReveal}) {
            connect(box, &QCheckBox::toggled, this, &ScrivenerConfig::updateState);
        }
        for (QSpinBox *spin : {m_maxResults, m_indexCache}) {
            connect(spin, &QSpinBox::valueChanged, this, &ScrivenerConfig::updateState);
        }
        connect(m_source, &QComboBox::currentIndexChanged, this, &ScrivenerConfig::updateState);
        connect(m_openTarget, &QComboBox::currentIndexChanged, this, &ScrivenerConfig::updateState);
    }

    // Only the row belonging to the selected source is shown.
    void updateSourceRows()
    {
        const bool registry = m_source->currentData().toString() == QLatin1String("registry");
        m_sourcesForm->setRowVisible(m_fileRow, !registry);
        m_sourcesForm->setRowVisible(m_fileRow + 1, !registry);
        m_sourcesForm->setRowVisible(m_prefixRow, registry);
        m_sourcesForm->setRowVisible(m_prefixRow + 1, registry);
        if (!registry) return;

        const QString prefix = WineSupport::resolvePrefix(m_winePrefix->text());
        if (!QFileInfo(QDir(prefix).filePath(QStringLiteral("user.reg"))).isFile()) {
            m_prefixHint->setText(i18n("No Wine registry (user.reg) found in %1.", prefix));
        } else if (!WineSupport::projectLists(prefix).found) {
            m_prefixHint->setText(i18n("This prefix contains no Scrivener settings. Start Scrivener in it once."));
        } else {
            m_prefixHint->setText(i18n("Scrivener settings found. Wine may write changes to the registry file with a short delay."));
        }
    }

    void applyValues(const QString &source, const QString &settingsFile, const QString &winePrefix, bool favorites, bool recent, bool missing,
                     int maxResults, const QString &keywords, bool searchIndexed, int cacheSeconds,
                     const QString &openTarget, const QString &command, const QString &launch,
                     bool showReveal)
    {
        m_updating = true;
        const int sourceIndex = m_source->findData(source);
        m_source->setCurrentIndex(sourceIndex >= 0 ? sourceIndex : 0);
        m_settingsFile->setText(settingsFile);
        m_winePrefix->setText(winePrefix);
        updateSourceRows();
        m_includeFavorites->setChecked(favorites);
        m_includeRecent->setChecked(recent);
        m_includeMissing->setChecked(missing);
        m_maxResults->setValue(maxResults);
        m_keywords->setText(keywords);
        m_searchIndexed->setChecked(searchIndexed);
        m_indexCache->setValue(cacheSeconds);
        m_indexCache->setEnabled(searchIndexed);
        const int idx = m_openTarget->findData(openTarget);
        m_openTarget->setCurrentIndex(idx >= 0 ? idx : 0);
        m_command->setText(command);
        m_launch->setText(launch);
        m_showReveal->setChecked(showReveal);
        m_updating = false;
    }

    QJsonObject collect() const
    {
        QJsonObject o;
        o[QStringLiteral("settings_source")] = m_source->currentData().toString();
        o[QStringLiteral("wine_prefix")] = m_winePrefix->text().trimmed();
        o[QStringLiteral("settings_file")] = m_settingsFile->text().trimmed();
        o[QStringLiteral("include_favorites")] = m_includeFavorites->isChecked();
        o[QStringLiteral("include_recent")] = m_includeRecent->isChecked();
        o[QStringLiteral("include_missing")] = m_includeMissing->isChecked();
        o[QStringLiteral("max_results")] = m_maxResults->value();
        QStringList keywords = parseKeywords(m_keywords->text());
        if (keywords.isEmpty()) keywords = kDefaultKeywords;
        o[QStringLiteral("trigger_keywords")] = QJsonArray::fromStringList(keywords);
        o[QStringLiteral("search_indexed_scrivx")] = m_searchIndexed->isChecked();
        o[QStringLiteral("index_cache_seconds")] = m_indexCache->value();
        o[QStringLiteral("open_target")] = m_openTarget->currentData().toString();
        o[QStringLiteral("scrivener_command")] = m_command->text().trimmed();
        o[QStringLiteral("launch_command")] = m_launch->text().trimmed();
        o[QStringLiteral("show_reveal_action")] = m_showReveal->isChecked();
        return o;
    }

    void updateState()
    {
        if (m_updating) return;
        const QJsonObject now = collect();
        setNeedsSave(now != m_loaded);
        setRepresentsDefaults(now == ConfigFile::defaults());
    }

    QFormLayout *m_sourcesForm = nullptr;
    int m_fileRow = -1;
    int m_prefixRow = -1;
    QComboBox *m_source = nullptr;
    QLineEdit *m_settingsFile = nullptr;
    QLineEdit *m_winePrefix = nullptr;
    QLabel *m_prefixHint = nullptr;
    QCheckBox *m_includeFavorites = nullptr;
    QCheckBox *m_includeRecent = nullptr;
    QCheckBox *m_includeMissing = nullptr;
    QSpinBox *m_maxResults = nullptr;
    QLineEdit *m_keywords = nullptr;
    QCheckBox *m_searchIndexed = nullptr;
    QSpinBox *m_indexCache = nullptr;
    QComboBox *m_openTarget = nullptr;
    QLineEdit *m_command = nullptr;
    QLineEdit *m_launch = nullptr;
    QCheckBox *m_showReveal = nullptr;
    QLabel *m_status = nullptr;

    QJsonObject m_loaded;
    bool m_updating = false;
};

K_PLUGIN_CLASS(ScrivenerConfig)
#include "kcm_scrivener.moc"
