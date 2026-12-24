import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid

import io.github.yaoyaozijing.scrivenerprojects

PlasmoidItem {
    id: root

    readonly property ProjectModel projects: ProjectModel {}

    readonly property bool onDesktop: Plasmoid.formFactor === PlasmaCore.Types.Planar

    // The list is always visible on the desktop, panels show an icon with a popup.
    preferredRepresentation: onDesktop ? fullRepresentation : null
    // Would take precedence over preferredRepresentation, so not on the desktop.
    switchWidth: onDesktop ? -1 : Kirigami.Units.gridUnit * 10
    switchHeight: onDesktop ? -1 : Kirigami.Units.gridUnit * 10

    toolTipSubText: i18n("Search and open Scrivener projects")

    fullRepresentation: ProjectList {
        projects: root.projects
        grid: Plasmoid.configuration.gridView
        onGridToggled: Plasmoid.configuration.gridView = !Plasmoid.configuration.gridView
        onConfigureRequested: Plasmoid.internalAction("configure").trigger()
        inPopup: !root.onDesktop && root.expanded
        onOpened: {
            projects.query = "";
            if (!root.onDesktop) {
                root.expanded = false;
            }
        }
    }
}
