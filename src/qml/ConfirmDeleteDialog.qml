import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: dialog

    readonly property string iconBase: "qrc:/qt/qml/io/github/openorbital/resources/icons/"

    property int deleteCount: 0
    signal confirmed()
    signal cancelled()

    title: "삭제 확인"
    padding: Kirigami.Units.largeSpacing
    preferredWidth: Kirigami.Units.gridUnit * 22
    standardButtons: Kirigami.Dialog.Cancel

    customFooterActions: [
        Kirigami.Action {
            text: "삭제"
            icon.name: appController.isAndroid ? "" : "edit-delete-symbolic"
            icon.source: appController.isAndroid ? (dialog.iconBase + "trash-symbolic.svg") : ""
            icon.color: Kirigami.Theme.textColor
            enabled: countField.text.trim() === String(dialog.deleteCount) && dialog.deleteCount > 0
            onTriggered: {
                dialog.close()
                dialog.confirmed()
            }
        }
    ]

    onRejected: dialog.cancelled()

    function openForCount(count) {
        deleteCount = count
        countField.text = ""
        open()
        countField.forceActiveFocus()
    }

    ColumnLayout {
        spacing: Kirigami.Units.mediumSpacing

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: true
            type: Kirigami.MessageType.Warning
            text: "<b>" + dialog.deleteCount + "개</b>를 삭제합니다. 이 작업은 되돌릴 수 없습니다."
        }

        Controls.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "확인하려면 숫자 <b>" + dialog.deleteCount + "</b>를 입력하세요:"
        }

        Controls.TextField {
            id: countField
            Layout.fillWidth: true
            implicitHeight: Kirigami.Units.gridUnit * 2.4
            placeholderText: String(dialog.deleteCount)
            inputMethodHints: Qt.ImhDigitsOnly
            onAccepted: {
                if (text.trim() === String(dialog.deleteCount) && dialog.deleteCount > 0) {
                    dialog.close()
                    dialog.confirmed()
                }
            }
        }
    }
}
