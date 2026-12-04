import QtQuick 2.13
import "../theme"

Item {
    id: maneuverSection
    property bool maneuversCollapsed: false

    ListView {
        id: maneuverList
        objectName: "maneuverList"
        anchors.fill: parent
        clip: true
        visible: !maneuversCollapsed
        spacing: Theme.spaceXs
        model: routingController.maneuvers
        currentIndex: routeNavigationController.active
                      ? routeNavigationController.currentManeuverIndex
                      : routingController.currentManeuverIndex
        activeFocusOnTab: true
        onCurrentIndexChanged: {
            if (currentIndex >= 0)
                positionViewAtIndex(currentIndex, ListView.Contain)
        }

        Keys.onDownPressed: {
            routingController.focusManeuver(
                        Math.min(count - 1, routingController.currentManeuverIndex + 1))
            event.accepted = true
        }
        Keys.onUpPressed: {
            routingController.focusManeuver(
                        Math.max(0, routingController.currentManeuverIndex - 1))
            event.accepted = true
        }

        delegate: ManeuverRow {
            width: maneuverList.width
            maneuverIndex: index
            maneuver: modelData
            selected: index === (routeNavigationController.active
                                 ? routeNavigationController.currentManeuverIndex
                                 : routingController.currentManeuverIndex)
            onActivated: {
                routingController.focusManeuver(maneuverIndex)
                maneuverList.forceActiveFocus()
            }
        }
    }

    Rectangle {
        id: maneuverScrollThumb
        objectName: "maneuverScrollThumb"
        readonly property real scrollableHeight: Math.max(1, maneuverList.contentHeight - maneuverList.height)
        visible: maneuverList.visible && maneuverList.contentHeight > maneuverList.height
        x: maneuverList.x + maneuverList.width - width - Theme.spaceXs
        y: maneuverList.y + (maneuverList.height - height)
           * Math.max(0, Math.min(1, maneuverList.contentY / scrollableHeight))
        width: 4
        height: Math.max(24, maneuverList.height * maneuverList.height
                         / Math.max(1, maneuverList.contentHeight))
        radius: width / 2
        color: Theme.accent
        opacity: 0.9
        z: 2
    }
}
