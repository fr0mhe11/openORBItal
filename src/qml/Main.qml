import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root

    // On Android, Kirigami's fallback BasicTheme does not follow QPalette or system
    // night mode automatically, so apply the Breeze Dark / Light palette explicitly
    // on the root window (all child pages and org.kde.breeze controls inherit it).
    Kirigami.Theme.inherit: !appController.isAndroid
    Kirigami.Theme.backgroundColor: appController.isAndroid
        ? (androidDarkMode ? "#1b1e20" : "#eff0f1")
        : undefined
    Kirigami.Theme.alternateBackgroundColor: appController.isAndroid
        ? (androidDarkMode ? "#232629" : "#fcfcfc")
        : undefined
    Kirigami.Theme.textColor: appController.isAndroid
        ? (androidDarkMode ? "#fcfcfc" : "#232629")
        : undefined
    Kirigami.Theme.disabledTextColor: appController.isAndroid
        ? "#7f8c8d"
        : undefined
    Kirigami.Theme.highlightColor: appController.isAndroid
        ? (androidDarkMode ? "#1abc9c" : "#16a085")
        : undefined
    Kirigami.Theme.highlightedTextColor: appController.isAndroid
        ? "#fcfcfc"
        : undefined
    Kirigami.Theme.hoverColor: appController.isAndroid
        ? (androidDarkMode ? "#2c3136" : "#dde1e4")
        : undefined
    Kirigami.Theme.focusColor: appController.isAndroid
        ? (androidDarkMode ? "#1abc9c" : "#16a085")
        : undefined
    Kirigami.Theme.linkColor: appController.isAndroid
        ? "#2980b9"
        : undefined
    Kirigami.Theme.positiveTextColor: appController.isAndroid
        ? "#27ae60"
        : undefined
    Kirigami.Theme.neutralTextColor: appController.isAndroid
        ? "#f67400"
        : undefined
    Kirigami.Theme.negativeTextColor: appController.isAndroid
        ? "#da4453"
        : undefined

    pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.None

    readonly property string iconBase: "qrc:/qt/qml/io/github/openorbital/resources/icons/"
    // Tracks whether the inline desktop sidebar is shown when wideScreen is true.
    property bool sidebarPinned: true

    function toggleSidebar() {
        if (root.wideScreen) {
            root.sidebarPinned = !root.sidebarPinned
        } else {
            drawer.drawerOpen = !drawer.drawerOpen
        }
    }

    title: "openORBItal"
    width: 1180
    height: 700
    minimumWidth: 360
    minimumHeight: 540

    onWideScreenChanged: {
        if (root.wideScreen && drawer.drawerOpen) {
            root.sidebarPinned = true
        }
    }

    globalDrawer: Kirigami.GlobalDrawer {
        id: drawer
        isMenu: false
        // Keep drawer non-modal ONLY while wideScreen AND pinned open.
        // Switching to modal=true when hiding on desktop avoids Kirigami OverlayDrawer's
        // upstream bug where closing a non-modal drawer resets position=1 while hidden,
        // leaving an empty left margin void.
        modal: !root.wideScreen || !root.sidebarPinned
        collapsible: false
        handleVisible: false
        drawerOpen: !modal
        width: Kirigami.Units.gridUnit * 16

        onModalChanged: {
            if (!modal) {
                Qt.callLater(function() {
                    if (!drawer.modal) {
                        drawer.open()
                        drawer.position = 1
                    }
                })
            } else {
                drawer.close()
                drawer.position = 0
            }
        }

        header: Controls.Control {
            leftPadding: Kirigami.Units.largeSpacing
            rightPadding: Kirigami.Units.largeSpacing
            topPadding: Kirigami.Units.largeSpacing
            bottomPadding: Kirigami.Units.smallSpacing

            contentItem: ColumnLayout {
                spacing: Kirigami.Units.mediumSpacing

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.mediumSpacing

                    Image {
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 34
                        source: "qrc:/qt/qml/io/github/openorbital/resources/logo.png"
                        sourceSize: Qt.size(68, 68)
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Kirigami.Heading {
                            Layout.fillWidth: true
                            text: "openORBItal"
                            level: 4
                            elide: Text.ElideRight
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Rectangle {
                                Layout.preferredWidth: 8
                                Layout.preferredHeight: 8
                                radius: 4
                                color: appController.loggedIn
                                    ? Kirigami.Theme.positiveTextColor
                                    : Kirigami.Theme.disabledTextColor
                            }
                            Controls.Label {
                                Layout.fillWidth: true
                                text: appController.statusText
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                                opacity: 0.78
                                elide: Text.ElideRight
                            }
                        }
                    }

                    Controls.ToolButton {
                        visible: !root.wideScreen
                        implicitWidth: 30
                        implicitHeight: 30
                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.text: "사이드바 닫기"
                        onClicked: drawer.drawerOpen = false
                        contentItem: Item {
                            Kirigami.Icon {
                                anchors.centerIn: parent
                                width: 16
                                height: 16
                                source: root.iconBase + "close-symbolic.svg"
                                isMask: true
                                color: Kirigami.Theme.textColor
                            }
                        }
                    }
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: "모드 선택"
                    font.bold: true
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                    opacity: 0.65
                }

                Repeater {
                    model: [
                        { modeIndex: 0, label: "읽기 전용", iconFile: "eye-symbolic.svg" },
                        { modeIndex: 1, label: "삭제 모드", iconFile: "trash-symbolic.svg" },
                        { modeIndex: 2, label: "백업 모드", iconFile: "download-symbolic.svg" }
                    ]

                    delegate: Controls.ItemDelegate {
                        id: modeDelegate
                        required property var modelData
                        readonly property bool isCurrent: appController.mode === modelData.modeIndex

                        Layout.fillWidth: true
                        highlighted: isCurrent
                        enabled: !appController.busy
                        leftPadding: Kirigami.Units.smallSpacing
                        rightPadding: Kirigami.Units.smallSpacing
                        topPadding: Kirigami.Units.smallSpacing
                        bottomPadding: Kirigami.Units.smallSpacing
                        onClicked: {
                            appController.mode = modelData.modeIndex
                            if (!root.wideScreen) drawer.close()
                        }

                        contentItem: RowLayout {
                            spacing: Kirigami.Units.mediumSpacing

                            Kirigami.Icon {
                                source: root.iconBase + modeDelegate.modelData.iconFile
                                isMask: true
                                color: modeDelegate.isCurrent
                                    ? Kirigami.Theme.highlightedTextColor
                                    : Kirigami.Theme.textColor
                                implicitWidth: 18
                                implicitHeight: 18
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                text: modeDelegate.modelData.label
                                color: modeDelegate.isCurrent
                                    ? Kirigami.Theme.highlightedTextColor
                                    : Kirigami.Theme.textColor
                                font.bold: modeDelegate.isCurrent
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }

        // Properly padded full-width sidebar footer with right-aligned controls
        footer: Controls.Control {
            leftPadding: Kirigami.Units.largeSpacing
            rightPadding: Kirigami.Units.largeSpacing
            topPadding: Kirigami.Units.smallSpacing
            bottomPadding: Kirigami.Units.largeSpacing

            contentItem: ColumnLayout {
                spacing: Kirigami.Units.mediumSpacing

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: "실행 설정"
                    font.bold: true
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                    opacity: 0.65
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: appController.destructiveMode
                    spacing: Kirigami.Units.smallSpacing

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Controls.Label {
                            Layout.fillWidth: true
                            text: "모의 실행"
                            elide: Text.ElideRight
                        }
                        Controls.Label {
                            Layout.fillWidth: true
                            text: "실제 삭제 안 함"
                            opacity: 0.65
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            elide: Text.ElideRight
                        }
                    }

                    Controls.Switch {
                        Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
                        checked: appController.dryRun
                        enabled: !appController.busy
                        onToggled: appController.dryRun = checked
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Controls.Label {
                            Layout.fillWidth: true
                            text: "안전 모드"
                            elide: Text.ElideRight
                        }
                        Controls.Label {
                            Layout.fillWidth: true
                            text: "느린 고정 간격"
                            opacity: 0.65
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            elide: Text.ElideRight
                        }
                    }

                    Controls.Switch {
                        Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
                        checked: appController.safeMode
                        enabled: !appController.busy
                        onToggled: appController.safeMode = checked
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: appController.destructiveMode
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: "429 대기(초)"
                        elide: Text.ElideRight
                    }

                    Controls.SpinBox {
                        Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
                        implicitWidth: Kirigami.Units.gridUnit * 5.8
                        from: appController.minCooldownSec
                        to: appController.maxUiCooldownSec
                        value: appController.cooldownSeconds
                        editable: true
                        enabled: !appController.busy
                        onValueModified: appController.cooldownSeconds = value
                    }
                }

                Controls.ItemDelegate {
                    Layout.fillWidth: true
                    visible: appController.mode === 2
                    enabled: !appController.busy
                    leftPadding: Kirigami.Units.smallSpacing
                    rightPadding: Kirigami.Units.smallSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    onClicked: folderDialog.open()

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.mediumSpacing

                        Kirigami.Icon {
                            source: root.iconBase + "folder-symbolic.svg"
                            isMask: true
                            color: Kirigami.Theme.textColor
                            implicitWidth: 18
                            implicitHeight: 18
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Controls.Label {
                                Layout.fillWidth: true
                                text: "백업 폴더 변경"
                            }
                            Controls.Label {
                                Layout.fillWidth: true
                                text: appController.backupDir
                                opacity: 0.65
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                                elide: Text.ElideMiddle
                            }
                        }
                    }
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                Controls.ItemDelegate {
                    Layout.fillWidth: true
                    leftPadding: Kirigami.Units.smallSpacing
                    rightPadding: Kirigami.Units.smallSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    onClicked: {
                        if (!root.wideScreen) drawer.close()
                        lockManagerDialog.open()
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.mediumSpacing

                        Kirigami.Icon {
                            source: root.iconBase + "lock-symbolic.svg"
                            isMask: true
                            color: appController.lockedCount > 0
                                ? Kirigami.Theme.neutralTextColor
                                : Kirigami.Theme.textColor
                            implicitWidth: 18
                            implicitHeight: 18
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: "삭제 잠금 관리"
                        }

                        Rectangle {
                            visible: appController.lockedCount > 0
                            implicitWidth: Math.max(24, lockBadgeLabel.implicitWidth + 12)
                            implicitHeight: 20
                            radius: 10
                            color: Qt.alpha(Kirigami.Theme.neutralTextColor, 0.2)

                            Controls.Label {
                                id: lockBadgeLabel
                                anchors.centerIn: parent
                                text: String(appController.lockedCount)
                                color: Kirigami.Theme.neutralTextColor
                                font.bold: true
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                            }
                        }
                    }
                }

                Controls.ItemDelegate {
                    Layout.fillWidth: true
                    leftPadding: Kirigami.Units.smallSpacing
                    rightPadding: Kirigami.Units.smallSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    onClicked: {
                        if (!root.wideScreen) drawer.close()
                        logDrawer.open()
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.mediumSpacing

                        Kirigami.Icon {
                            source: root.iconBase + "log-symbolic.svg"
                            isMask: true
                            color: Kirigami.Theme.textColor
                            implicitWidth: 18
                            implicitHeight: 18
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: "활동 로그"
                        }

                        Rectangle {
                            visible: appController.logModel.count > 0
                            implicitWidth: Math.max(24, logBadgeLabel.implicitWidth + 12)
                            implicitHeight: 20
                            radius: 10
                            color: Kirigami.Theme.alternateBackgroundColor

                            Controls.Label {
                                id: logBadgeLabel
                                anchors.centerIn: parent
                                text: String(appController.logModel.count)
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                            }
                        }
                    }
                }
            }
        }
    }

    // Mobile-native bottom tab bar on narrow screens / Android
    footer: Rectangle {
        visible: !root.wideScreen && appController.loggedIn
        implicitHeight: visible ? Kirigami.Units.gridUnit * 3.2 : 0
        color: Kirigami.Theme.alternateBackgroundColor

        Kirigami.Separator {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Kirigami.Units.smallSpacing
            anchors.rightMargin: Kirigami.Units.smallSpacing
            anchors.topMargin: 4
            anchors.bottomMargin: 4
            spacing: Kirigami.Units.smallSpacing

            Repeater {
                model: [
                    { modeIndex: 0, label: "읽기 전용", iconFile: "eye-symbolic.svg" },
                    { modeIndex: 1, label: "삭제", iconFile: "trash-symbolic.svg" },
                    { modeIndex: 2, label: "백업", iconFile: "download-symbolic.svg" }
                ]

                delegate: Controls.AbstractButton {
                    id: tabBtn
                    required property var modelData
                    readonly property bool isCurrent: appController.mode === modelData.modeIndex

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    enabled: !appController.busy
                    onClicked: appController.mode = modelData.modeIndex

                    background: Rectangle {
                        radius: 8
                        color: tabBtn.isCurrent
                            ? Qt.alpha(Kirigami.Theme.highlightColor, 0.2)
                            : (tabBtn.hovered ? Qt.alpha(Kirigami.Theme.textColor, 0.06) : "transparent")
                    }

                    contentItem: ColumnLayout {
                        spacing: 2

                        Kirigami.Icon {
                            Layout.alignment: Qt.AlignHCenter
                            implicitWidth: 20
                            implicitHeight: 20
                            source: root.iconBase + tabBtn.modelData.iconFile
                            isMask: true
                            color: tabBtn.isCurrent
                                ? Kirigami.Theme.highlightColor
                                : Kirigami.Theme.textColor
                            opacity: tabBtn.isCurrent ? 1.0 : 0.72
                        }

                        Controls.Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: tabBtn.modelData.label
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            font.bold: tabBtn.isCurrent
                            color: tabBtn.isCurrent
                                ? Kirigami.Theme.highlightColor
                                : Kirigami.Theme.textColor
                            opacity: tabBtn.isCurrent ? 1.0 : 0.78
                        }
                    }
                }
            }
        }
    }

    pageStack.initialPage: loginPageComponent

    Component {
        id: loginPageComponent
        LoginPage {
            sidebarOpen: root.wideScreen ? root.sidebarPinned : drawer.drawerOpen
            onToggleSidebarRequested: root.toggleSidebar()
        }
    }

    Component {
        id: postsPageComponent
        PostsPage {
            sidebarOpen: root.wideScreen ? root.sidebarPinned : drawer.drawerOpen
            onToggleSidebarRequested: root.toggleSidebar()
            onOpenLogRequested: logDrawer.open()
            onConfirmDeleteRequested: function(count) {
                confirmDeleteDialog.openForCount(count)
            }
        }
    }

    FolderDialog {
        id: folderDialog
        title: "백업 폴더 선택"
        onAccepted: appController.setBackupDir(selectedFolder.toString())
    }

    LogDrawer {
        id: logDrawer
    }

    LockManagerDialog {
        id: lockManagerDialog
    }

    ConfirmDeleteDialog {
        id: confirmDeleteDialog
        onConfirmed: appController.startDelete()
        onCancelled: appController.logMessage("삭제 취소됨")
    }

    Kirigami.PromptDialog {
        id: errorDialog
        standardButtons: Kirigami.Dialog.Ok
    }

    Connections {
        target: appController

        function onLoggedInChanged() {
            if (appController.loggedIn) {
                root.pageStack.replace(postsPageComponent)
            }
        }

        function onErrorOccurred(title, message) {
            errorDialog.title = title
            errorDialog.subtitle = message
            errorDialog.open()
        }

        function onInfoToast(message) {
            root.showPassiveNotification(message, 3200)
        }
    }
}
