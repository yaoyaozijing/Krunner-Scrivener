pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras

import io.github.yaoyaozijing.scrivenerprojects

PlasmaExtras.Representation {
    id: root

    required property ProjectModel projects
    property bool inPopup: false
    property bool grid: false
    // Enter was pressed before the results for the typed text arrived.
    property bool openWhenReady: false
    // The ListView or GridView shown.
    readonly property var view: viewLoader.item ? viewLoader.item.contentItem : null

    signal opened
    signal gridToggled
    signal configureRequested

    function openRow(row: int): void {
        if (row < 0 || row >= projects.count) {
            return;
        }
        projects.open(row);
        opened();
    }

    // While searching, Enter opens the first result.
    function selectFirstResult(): void {
        if (view && projects.query.length > 0 && view.currentIndex < 0 && projects.count > 0) {
            view.currentIndex = 0;
        }
    }

    Layout.minimumWidth: Kirigami.Units.gridUnit * 12
    Layout.minimumHeight: Kirigami.Units.gridUnit * 12
    Layout.preferredWidth: Kirigami.Units.gridUnit * 18
    Layout.preferredHeight: Kirigami.Units.gridUnit * 22

    collapseMarginsHint: true

    // The popup keeps its contents between uses; start typing right away.
    onInPopupChanged: {
        if (inPopup) {
            searchField.forceActiveFocus();
            projects.refresh();
        } else {
            projects.query = "";
        }
    }

    Connections {
        target: root.projects
        function onModelReset() {
            if (root.view) {
                root.view.currentIndex = -1;
            }
        }
        function onLoadingChanged() {
            if (root.projects.loading) {
                return;
            }
            root.selectFirstResult();
            if (root.openWhenReady) {
                root.openWhenReady = false;
                root.openRow(root.view.currentIndex);
            }
        }
    }

    header: PlasmaExtras.PlasmoidHeading {
        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing

            PlasmaExtras.SearchField {
                id: searchField

                // Left and Right belong to the text, unless its end is reached.
                readonly property bool sideways: root.grid && root.view !== null && cursorPosition === text.length

                Layout.fillWidth: true
                placeholderText: i18n("Search projects…")
                onTextChanged: {
                    root.openWhenReady = false;
                    root.projects.query = text;
                }
                onAccepted: {
                    if (root.projects.loading) {
                        root.openWhenReady = true;
                    } else {
                        root.openRow(root.view.currentIndex);
                    }
                }

                Keys.onDownPressed: {
                    if (!root.grid) {
                        root.view.incrementCurrentIndex();
                    } else if (root.view.currentIndex < 0) {
                        root.view.currentIndex = root.projects.count > 0 ? 0 : -1;
                    } else {
                        root.view.moveCurrentIndexDown();
                    }
                }
                Keys.onUpPressed: {
                    if (root.grid) {
                        root.view.moveCurrentIndexUp();
                    } else {
                        root.view.decrementCurrentIndex();
                    }
                }
                Keys.onRightPressed: event => {
                    event.accepted = sideways && root.view.currentIndex >= 0;
                    if (event.accepted) {
                        root.view.moveCurrentIndexRight();
                    }
                }
                Keys.onLeftPressed: event => {
                    event.accepted = sideways && root.view.currentIndex > 0;
                    if (event.accepted) {
                        root.view.moveCurrentIndexLeft();
                    }
                }
                Keys.onEscapePressed: event => {
                    // With an empty field, Escape closes the popup as usual.
                    event.accepted = text.length > 0;
                    clear();
                }

                Connections {
                    target: root.projects
                    function onQueryChanged() {
                        if (root.projects.query.length === 0 && searchField.text.trim().length > 0) {
                            searchField.clear();
                        }
                    }
                }
            }

            PlasmaComponents.ToolButton {
                // The arrow keys stay with the search field.
                focusPolicy: Qt.TabFocus
                display: PlasmaComponents.AbstractButton.IconOnly
                icon.name: root.grid ? "view-list-details" : "view-list-icons"
                text: root.grid ? i18nc("@action:button", "Show as List") : i18nc("@action:button", "Show as Grid")
                onClicked: {
                    root.gridToggled();
                    searchField.forceActiveFocus();
                }

                PlasmaComponents.ToolTip {
                    text: parent.text
                }
            }
        }
    }

    contentItem: Item {
        Loader {
            id: viewLoader
            anchors.fill: parent
            sourceComponent: root.grid ? gridComponent : listComponent
            onLoaded: root.selectFirstResult()
        }

        PlasmaExtras.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 2
            visible: root.projects.count === 0 && !root.projects.loading
            iconName: root.projects.query.length > 0 ? "edit-none" : "document-open-recent"
            text: root.projects.query.length > 0 ? i18n("No matching projects") : i18n("No projects found")
            explanation: root.projects.query.length > 0 ? "" : i18n("Check in the settings where projects are read from.")
            helpfulAction: Kirigami.Action {
                enabled: root.projects.query.length === 0
                icon.name: "configure"
                text: i18nc("@action:button", "Configure…")
                onTriggered: root.configureRequested()
            }
        }
    }

    component RevealButton: PlasmaComponents.ToolButton {
        required property int row

        display: PlasmaComponents.AbstractButton.IconOnly
        icon.name: "folder-open"
        text: i18n("Show in File Manager")
        onClicked: root.projects.reveal(row)

        PlasmaComponents.ToolTip {
            text: parent.text
        }
    }

    Component {
        id: listComponent

        PlasmaComponents.ScrollView {
            PlasmaComponents.ScrollBar.horizontal.policy: PlasmaComponents.ScrollBar.AlwaysOff

            contentItem: ListView {
                id: list

                clip: true
                model: root.projects
                currentIndex: -1
                keyNavigationEnabled: true
                highlight: PlasmaExtras.Highlight {}
                highlightMoveDuration: 0
                highlightResizeDuration: 0

                section.property: "kind"
                section.delegate: PlasmaExtras.ListSectionHeader {
                    required property string section

                    width: ListView.view.width
                    leftPadding: Kirigami.Units.largeSpacing
                    text: {
                        switch (section) {
                        case "favorite":
                            return i18nc("@title:group", "Favorites");
                        case "recent":
                            return i18nc("@title:group", "Recent");
                        default:
                            return i18nc("@title:group", "File Index");
                        }
                    }
                }

                delegate: PlasmaComponents.ItemDelegate {
                    id: listItem

                    required property int index
                    required property string name
                    required property string path
                    required property var projectIcon
                    required property bool exists

                    width: ListView.view.width
                    highlighted: ListView.isCurrentItem
                    opacity: exists ? 1 : 0.6
                    text: name
                    Accessible.description: path

                    onHoveredChanged: if (hovered) {
                        list.currentIndex = index;
                    }
                    onClicked: root.openRow(index)

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing * 2

                        Kirigami.Icon {
                            Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                            Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                            source: listItem.projectIcon
                        }
                        ColumnLayout {
                            spacing: 0

                            PlasmaComponents.Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: listItem.name
                                textFormat: Text.PlainText
                            }
                            PlasmaComponents.Label {
                                Layout.fillWidth: true
                                elide: Text.ElideMiddle
                                font: Kirigami.Theme.smallFont
                                opacity: 0.7
                                text: listItem.path
                                textFormat: Text.PlainText
                            }
                        }
                        RevealButton {
                            row: listItem.index
                            // Keeps its place, so the text does not move on hover.
                            opacity: listItem.highlighted ? 1 : 0
                            enabled: listItem.highlighted
                        }
                    }
                }
            }
        }
    }

    // The badges of the icons tell the groups apart here.
    Component {
        id: gridComponent

        PlasmaComponents.ScrollView {
            PlasmaComponents.ScrollBar.horizontal.policy: PlasmaComponents.ScrollBar.AlwaysOff

            contentItem: GridView {
                id: gridView

                readonly property int columns: Math.max(1, Math.floor(width / (Kirigami.Units.gridUnit * 6)))

                clip: true
                model: root.projects
                currentIndex: -1
                keyNavigationEnabled: true
                cellWidth: Math.floor(width / columns)
                cellHeight: Kirigami.Units.iconSizes.large + metrics.height * 2 + Kirigami.Units.largeSpacing * 3
                highlight: PlasmaExtras.Highlight {}
                highlightMoveDuration: 0

                FontMetrics {
                    id: metrics
                    font: Kirigami.Theme.defaultFont
                }

                delegate: PlasmaComponents.ItemDelegate {
                    id: gridItem

                    required property int index
                    required property string name
                    required property string path
                    required property var projectIcon
                    required property bool exists

                    width: GridView.view.cellWidth
                    height: GridView.view.cellHeight
                    padding: Kirigami.Units.largeSpacing
                    highlighted: GridView.isCurrentItem
                    opacity: exists ? 1 : 0.6
                    text: name
                    Accessible.description: path

                    onHoveredChanged: if (hovered) {
                        gridView.currentIndex = index;
                    }
                    onClicked: root.openRow(index)

                    PlasmaComponents.ToolTip {
                        visible: gridItem.hovered && !revealButton.hovered
                        text: gridItem.name + "\n" + gridItem.path
                    }

                    contentItem: ColumnLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Kirigami.Icon {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: Kirigami.Units.iconSizes.large
                            Layout.preferredHeight: Kirigami.Units.iconSizes.large
                            source: gridItem.projectIcon
                        }
                        PlasmaComponents.Label {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignTop
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            text: gridItem.name
                            textFormat: Text.PlainText
                        }
                    }

                    RevealButton {
                        id: revealButton
                        row: gridItem.index
                        anchors {
                            top: parent.top
                            right: parent.right
                        }
                        visible: gridItem.highlighted
                    }
                }
            }
        }
    }
}
