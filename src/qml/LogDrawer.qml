import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.OverlayDrawer {
    id: drawer

    readonly property string iconBase: "qrc:/qt/qml/io/github/openorbital/resources/icons/"

    edge: Qt.BottomEdge
    height: Math.min(parent.height * 0.55, Kirigami.Units.gridUnit * 20) + appController.safeBottom
    modal: true

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.smallSpacing

            Kirigami.Heading {
                Layout.fillWidth: true
                text: "활동 로그"
                level: 3
            }

            Controls.ToolButton {
                id: copyLogBtn
                enabled: appController.logModel.count > 0
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: "로그 복사"
                onClicked: appController.copyAllLogs()
                contentItem: Kirigami.Icon {
                    source: drawer.iconBase + "copy-symbolic.svg"
                    isMask: true
                    color: copyLogBtn.enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
                    implicitWidth: 18
                    implicitHeight: 18
                }
            }

            Controls.ToolButton {
                id: clearLogBtn
                enabled: appController.logModel.count > 0
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: "로그 비우기"
                onClicked: appController.logModel.clear()
                contentItem: Kirigami.Icon {
                    source: drawer.iconBase + "trash-symbolic.svg"
                    isMask: true
                    color: clearLogBtn.enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
                    implicitWidth: 18
                    implicitHeight: 18
                }
            }

            Controls.ToolButton {
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: "닫기"
                onClicked: drawer.close()
                contentItem: Kirigami.Icon {
                    source: drawer.iconBase + "close-symbolic.svg"
                    isMask: true
                    color: Kirigami.Theme.textColor
                    implicitWidth: 18
                    implicitHeight: 18
                }
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        ListView {
            id: logView
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: Kirigami.Units.mediumSpacing + appController.safeLeft
            Layout.rightMargin: Kirigami.Units.mediumSpacing + appController.safeRight
            Layout.bottomMargin: Kirigami.Units.smallSpacing + appController.safeBottom
            clip: true
            model: appController.logModel

            onCountChanged: {
                if (count > 0) {
                    positionViewAtEnd()
                }
            }

            Controls.ScrollBar.vertical: Controls.ScrollBar {}

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                visible: logView.count === 0
                text: "진행 상황이 여기에 표시됩니다."
            }

            delegate: Controls.Label {
                required property string line
                width: logView.width
                text: line
                font.family: "monospace"
                font.pointSize: Kirigami.Theme.smallFont.pointSize
                wrapMode: Text.WrapAnywhere
                padding: 2
            }
        }
    }
}
