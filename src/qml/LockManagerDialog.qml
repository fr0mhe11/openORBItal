import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: dialog

    readonly property string iconBase: "qrc:/qt/qml/io/github/openorbital/resources/icons/"
    property bool confirmClearPending: false

    title: "삭제 잠금 관리"
    padding: Kirigami.Units.largeSpacing
    preferredWidth: Math.min(parent ? parent.width - Kirigami.Units.largeSpacing * 2 : 520, Kirigami.Units.gridUnit * 28)
    preferredHeight: Math.min(parent ? parent.height - Kirigami.Units.largeSpacing * 2 : 620, Kirigami.Units.gridUnit * 34)
    standardButtons: Kirigami.Dialog.Close

    onOpened: {
        confirmClearPending = false
        searchField.text = ""
        appController.lockModel.filterText = ""
    }

    onClosed: {
        confirmClearPending = false
    }

    ColumnLayout {
        spacing: Kirigami.Units.mediumSpacing

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: true
            type: Kirigami.MessageType.Information
            text: "잠금 목록은 메모리에만 유지되며 앱을 닫으면 사라집니다. 보관이 필요하면 '내보내기'로 저장하고 다음 실행 시 '파일 불러오기'로 불러오세요. (개수 제한 없음)"
        }

        // Bulk multi-line input
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Controls.Label {
                text: "글 번호 또는 링크 추가 (여러 줄·쉼표·공백 구분 가능)"
                font.bold: true
                font.pointSize: Kirigami.Theme.smallFont.pointSize
                opacity: 0.8
            }

            Controls.ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: Kirigami.Units.gridUnit * 4.5
                clip: true

                Controls.TextArea {
                    id: bulkInput
                    placeholderText: "예:\n00080577654\n80577655\nhttps://orbi.kr/00080577656/..."
                    wrapMode: TextEdit.WrapAnywhere
                    enabled: !appController.busy
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Controls.Button {
                    id: addBtn
                    highlighted: true
                    enabled: !appController.busy && bulkInput.text.trim().length > 0
                    leftPadding: Kirigami.Units.largeSpacing
                    rightPadding: Kirigami.Units.largeSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    onClicked: {
                        appController.addLockedIds(bulkInput.text)
                        bulkInput.text = ""
                    }
                    contentItem: RowLayout {
                        spacing: 6
                        Kirigami.Icon {
                            implicitWidth: 16
                            implicitHeight: 16
                            source: dialog.iconBase + "lock-symbolic.svg"
                            isMask: true
                            color: addBtn.enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
                        }
                        Controls.Label {
                            text: "잠금 추가"
                            font.bold: true
                            color: addBtn.enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
                        }
                    }
                }

                Controls.Button {
                    id: importBtn
                    enabled: !appController.busy
                    leftPadding: Kirigami.Units.largeSpacing
                    rightPadding: Kirigami.Units.largeSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.text: "txt / csv / json 백업 파일에서 글 번호 일괄 잠금"
                    onClicked: importFileDialog.open()
                    contentItem: RowLayout {
                        spacing: 6
                        Kirigami.Icon {
                            implicitWidth: 15
                            implicitHeight: 15
                            source: dialog.iconBase + "folder-symbolic.svg"
                            isMask: true
                            color: Kirigami.Theme.textColor
                        }
                        Controls.Label {
                            text: "파일 불러오기"
                        }
                    }
                }

                Controls.Button {
                    id: exportBtn
                    enabled: appController.lockedCount > 0
                    leftPadding: Kirigami.Units.largeSpacing
                    rightPadding: Kirigami.Units.largeSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.text: "잠금 목록을 텍스트 파일로 저장"
                    onClicked: exportFileDialog.open()
                    contentItem: RowLayout {
                        spacing: 6
                        Kirigami.Icon {
                            implicitWidth: 15
                            implicitHeight: 15
                            source: dialog.iconBase + "download-symbolic.svg"
                            isMask: true
                            color: exportBtn.enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
                        }
                        Controls.Label {
                            text: "내보내기"
                            color: exportBtn.enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
                        }
                    }
                }
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        // Search & summary bar
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Controls.TextField {
                id: searchField
                Layout.fillWidth: true
                placeholderText: "잠긴 글 번호 검색 (총 " + appController.lockedCount + "건)"
                onTextChanged: appController.lockModel.filterText = text
            }

            Controls.ToolButton {
                id: copyLocksBtn
                implicitWidth: 34
                implicitHeight: 34
                enabled: appController.lockedCount > 0
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: "잠금 번호 전체 복사"
                onClicked: appController.copyAllLockedIds()
                contentItem: Item {
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        width: 17
                        height: 17
                        source: dialog.iconBase + "copy-symbolic.svg"
                        isMask: true
                        color: copyLocksBtn.enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
                    }
                }
            }

            Controls.Button {
                visible: appController.lockedCount > 0
                enabled: !appController.busy
                text: dialog.confirmClearPending ? "정말 전체 해제?" : "전체 해제"
                onClicked: {
                    if (!dialog.confirmClearPending) {
                        dialog.confirmClearPending = true
                        return
                    }
                    dialog.confirmClearPending = false
                    appController.clearLockedIds()
                }
            }
        }

        // Virtualized list (smooth 60fps even with 1,000+ locked posts)
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: Kirigami.Units.gridUnit * 10
            radius: 10
            color: Kirigami.Theme.alternateBackgroundColor
            border.width: 1
            border.color: Qt.alpha(Kirigami.Theme.textColor, 0.1)

            ListView {
                id: lockListView
                anchors.fill: parent
                anchors.margins: 4
                clip: true
                model: appController.lockModel
                reuseItems: true

                Controls.ScrollBar.vertical: Controls.ScrollBar {
                    id: lockScrollBar
                    implicitWidth: 10
                    padding: 2
                    policy: lockListView.contentHeight > lockListView.height
                        ? Controls.ScrollBar.AlwaysOn
                        : Controls.ScrollBar.AsNeeded
                    background: Item {}
                    contentItem: Rectangle {
                        implicitWidth: 6
                        implicitHeight: 32
                        radius: 3
                        color: Qt.alpha(
                            Kirigami.Theme.textColor,
                            lockScrollBar.pressed ? 0.58 : (lockScrollBar.hovered ? 0.44 : 0.30))
                    }
                }

                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: parent.width - Kirigami.Units.largeSpacing * 2
                    visible: lockListView.count === 0
                    text: appController.lockedCount === 0
                        ? "잠긴 글이 없습니다"
                        : "검색 결과가 없습니다"
                    explanation: appController.lockedCount === 0
                        ? "위 입력창에 글 번호나 링크를 넣거나 백업 파일을 불러오세요."
                        : ""
                }

                delegate: Rectangle {
                    id: lockRow
                    required property string lockId
                    required property int index

                    width: lockListView.width - (lockScrollBar.size < 1.0 ? lockScrollBar.width + 12 : 0)
                    height: 38
                    radius: 6
                    color: (index % 2 === 1) ? Qt.alpha(Kirigami.Theme.textColor, 0.03) : "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 8
                        spacing: 8

                        Kirigami.Icon {
                            implicitWidth: 16
                            implicitHeight: 16
                            source: dialog.iconBase + "lock-symbolic.svg"
                            isMask: true
                            color: Kirigami.Theme.neutralTextColor
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: lockRow.lockId
                            font.family: "monospace"
                            elide: Text.ElideRight
                        }

                        Controls.Label {
                            text: "orbi.kr/" + lockRow.lockId
                            opacity: 0.55
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            visible: lockRow.width > 300
                        }

                        Controls.ToolButton {
                            implicitWidth: 30
                            implicitHeight: 30
                            enabled: !appController.busy
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: "잠금 해제"
                            onClicked: appController.removeLockedId(lockRow.lockId)
                            contentItem: Item {
                                Kirigami.Icon {
                                    anchors.centerIn: parent
                                    width: 14
                                    height: 14
                                    source: dialog.iconBase + "close-symbolic.svg"
                                    isMask: true
                                    color: Kirigami.Theme.textColor
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: importFileDialog
        title: "잠금 목록 파일 불러오기"
        fileMode: FileDialog.OpenFile
        nameFilters: ["지원 파일 (*.txt *.csv *.json)", "모든 파일 (*)"]
        onAccepted: appController.importLockedIdsFromFile(selectedFile.toString())
    }

    FileDialog {
        id: exportFileDialog
        title: "잠금 목록 내보내기"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "txt"
        nameFilters: ["텍스트 파일 (*.txt)", "모든 파일 (*)"]
        onAccepted: appController.exportLockedIdsToFile(selectedFile.toString())
    }
}

