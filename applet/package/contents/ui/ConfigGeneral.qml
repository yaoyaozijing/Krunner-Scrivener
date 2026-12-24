pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts

import org.kde.kcmutils as KCMUtils
import org.kde.kirigami as Kirigami

import io.github.yaoyaozijing.scrivenerprojects

KCMUtils.SimpleKCM {
    id: page

    property bool cfg_gridView

    // The search settings are kept in the KRunner plugin's file, not in Plasma's.
    readonly property var current: ({
        settings_source: sourceBox.currentIndex === 1 ? "registry" : "file",
        settings_file: settingsField.text.trim(),
        wine_prefix: prefixField.text.trim(),
        include_favorites: favoritesBox.checked,
        include_recent: recentBox.checked,
        include_missing: missingBox.checked,
        search_indexed_scrivx: indexBox.checked,
        max_results: resultsBox.value,
        open_target: targetBox.currentIndex === 1 ? "project" : "scrivx",
        scrivener_command: commandField.text.trim(),
        launch_command: launchField.text.trim()
    })
    property bool loaded: false
    // Plasma looks at this to enable Apply, and calls saveConfig().
    readonly property bool unsavedChanges: loaded && Object.keys(current).some(key => current[key] !== search.stored[key])

    function saveConfig(): void {
        if (!unsavedChanges) {
            return;
        }
        const error = search.save(current);
        failure.text = error === "" ? "" : i18n("Saving failed: %1", error);
    }

    Component.onCompleted: {
        const stored = search.stored;
        sourceBox.currentIndex = stored.settings_source === "registry" ? 1 : 0;
        settingsField.text = stored.settings_file;
        prefixField.text = stored.wine_prefix;
        favoritesBox.checked = stored.include_favorites;
        recentBox.checked = stored.include_recent;
        missingBox.checked = stored.include_missing;
        indexBox.checked = stored.search_indexed_scrivx;
        resultsBox.value = stored.max_results;
        targetBox.currentIndex = stored.open_target === "project" ? 1 : 0;
        commandField.text = stored.scrivener_command;
        launchField.text = stored.launch_command;
        loaded = true;
    }

    SearchConfig {
        id: search
    }

    FileDialog {
        id: settingsDialog
        title: i18nc("@title:window", "Select Scrivener Settings File")
        nameFilters: [i18n("Config files (*.conf *.ini)"), i18n("All files (*)")]
        onAccepted: settingsField.text = search.localPath(selectedFile)
    }

    FolderDialog {
        id: prefixDialog
        title: i18nc("@title:window", "Select Wine Prefix")
        onAccepted: prefixField.text = search.localPath(selectedFolder)
    }

    component Hint: QQC2.Label {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 24
        wrapMode: Text.Wrap
        font: Kirigami.Theme.smallFont
        opacity: 0.75
    }

    header: Kirigami.InlineMessage {
        id: failure
        position: Kirigami.InlineMessage.Position.Header
        type: Kirigami.MessageType.Error
        visible: text !== ""
    }

    Kirigami.FormLayout {
        QQC2.ComboBox {
            Kirigami.FormData.label: i18nc("@label:listbox", "Show projects as:")
            model: [i18nc("@item:inlistbox", "List"), i18nc("@item:inlistbox", "Grid")]
            currentIndex: page.cfg_gridView ? 1 : 0
            onActivated: index => page.cfg_gridView = index === 1
        }

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: i18nc("@title:group", "Project sources")
        }

        Hint {
            text: i18n("The settings below are shared with the search in KRunner.")
        }

        QQC2.ComboBox {
            id: sourceBox
            Kirigami.FormData.label: i18nc("@label:listbox", "Read projects from:")
            implicitContentWidthPolicy: QQC2.ComboBox.WidestText
            model: [i18nc("@item:inlistbox", "Scrivener settings file"), i18nc("@item:inlistbox", "Wine registry")]
        }

        RowLayout {
            Kirigami.FormData.label: i18nc("@label:textbox", "Scrivener settings file:")
            visible: sourceBox.currentIndex === 0

            QQC2.TextField {
                id: settingsField
                Layout.fillWidth: true
                Layout.preferredWidth: Kirigami.Units.gridUnit * 18
                placeholderText: search.defaultSettingsFile
            }

            QQC2.Button {
                icon.name: "document-open"
                text: i18nc("@action:button", "Browse…")
                onClicked: settingsDialog.open()
            }
        }

        RowLayout {
            Kirigami.FormData.label: i18nc("@label:textbox", "Wine prefix:")
            visible: sourceBox.currentIndex === 1

            QQC2.TextField {
                id: prefixField
                Layout.fillWidth: true
                Layout.preferredWidth: Kirigami.Units.gridUnit * 18
                placeholderText: search.defaultWinePrefix
            }

            QQC2.Button {
                icon.name: "document-open-folder"
                text: i18nc("@action:button", "Browse…")
                onClicked: prefixDialog.open()
            }
        }

        Hint {
            visible: sourceBox.currentIndex === 1
            text: {
                switch (search.prefixState(prefixField.text)) {
                case SearchConfig.NoRegistry:
                    return i18n("No Wine registry (user.reg) found in %1.", prefixField.text.trim() || search.defaultWinePrefix);
                case SearchConfig.NoScrivener:
                    return i18n("This prefix contains no Scrivener settings. Start Scrivener in it once.");
                default:
                    return i18n("Scrivener settings found. Wine may write changes to the registry file with a short delay.");
                }
            }
        }

        QQC2.CheckBox {
            id: favoritesBox
            text: i18nc("@option:check", "Include favorite projects")
        }

        QQC2.CheckBox {
            id: recentBox
            text: i18nc("@option:check", "Include recent projects")
        }

        QQC2.CheckBox {
            id: missingBox
            text: i18nc("@option:check", "Show projects that no longer exist (broken paths)")
        }

        QQC2.CheckBox {
            id: indexBox
            text: i18nc("@option:check", "Include all projects in the file index (Baloo)")
        }

        Hint {
            visible: !search.indexAvailable
            text: i18n("baloosearch6 / baloosearch was not found. Install baloo first; without it this option has no effect.")
        }

        QQC2.SpinBox {
            id: resultsBox
            Kirigami.FormData.label: i18nc("@label:spinbox", "Maximum number of search results:")
            from: 1
            to: 100
        }

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: i18nc("@title:group", "Opening projects")
        }

        QQC2.ComboBox {
            id: targetBox
            Kirigami.FormData.label: i18nc("@label:listbox", "Target passed to Scrivener:")
            implicitContentWidthPolicy: QQC2.ComboBox.WidestText
            model: [i18nc("@item:inlistbox", "Project file (.scrivx)"), i18nc("@item:inlistbox", "Project folder (.scriv)")]
        }

        Hint {
            text: i18n("Scrivener running in Wine always receives the project file.")
        }

        QQC2.TextField {
            id: commandField
            Kirigami.FormData.label: i18nc("@label:textbox", "Scrivener command:")
            Layout.fillWidth: true
            placeholderText: i18n("Auto-detect (.desktop file or scrivener in PATH)")
        }

        QQC2.TextField {
            id: launchField
            Kirigami.FormData.label: i18nc("@label:textbox", "Custom launch command:")
            Layout.fillWidth: true
            placeholderText: i18n("e.g. env QT_QPA_PLATFORM=xcb {cmd} {path}")
        }

        Hint {
            text: i18n("Placeholders: {cmd} (the Scrivener command above), {path} (the target to open; a Windows path when Scrivener runs in Wine), {unixpath} (the same target as a Linux path), {project} (the project folder). If empty, the Scrivener command is run directly; if none is available, xdg-open is used.")
        }
    }
}
