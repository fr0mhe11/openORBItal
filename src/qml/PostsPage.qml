import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    readonly property string iconBase: "qrc:/qt/qml/io/github/openorbital/resources/icons/"
    readonly property bool wideLayout: width >= Kirigami.Units.gridUnit * 44
    readonly property bool selectionMode: appController.mode !== 0
    property bool sidebarOpen: false
    property real footerSafeBottom: 0

    signal toggleSidebarRequested()
    signal openLogRequested()
    signal confirmDeleteRequested(int count)

    title: appController.mode === 0
        ? "읽기 전용"
        : (appController.mode === 1 ? "삭제 모드" : "백업 모드")

    // We draw our own compact app bar inside `header` (no Kirigami global toolbar,
    // no bottom "page actions" strip on mobile).
    globalToolBarStyle: Kirigami.ApplicationHeaderStyle.None


    header: ColumnLayout {
        width: page.width
        spacing: 0

        // App bar: menu, title and page actions (icon-only, touch sized)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: appController.safeTop + Math.max(48, appBarRow.implicitHeight + Kirigami.Units.smallSpacing * 2)
            color: Kirigami.Theme.backgroundColor

            RowLayout {
                id: appBarRow
                anchors.fill: parent
                anchors.topMargin: appController.safeTop
                anchors.leftMargin: Kirigami.Units.smallSpacing + appController.safeLeft
                anchors.rightMargin: Kirigami.Units.smallSpacing + appController.safeRight
                spacing: 0

                component BarButton: Controls.ToolButton {
                    id: barBtn
                    property string iconFile
                    property string tip
                    implicitWidth: 44
                    implicitHeight: 44
                    Controls.ToolTip.visible: hovered && tip.length > 0
                    Controls.ToolTip.text: tip
                    contentItem: Item {
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: 22
                            height: 22
                            source: page.iconBase + barBtn.iconFile
                            isMask: true
                            color: barBtn.enabled
                                ? Kirigami.Theme.textColor
                                : Kirigami.Theme.disabledTextColor
                        }
                    }
                }

                BarButton {
                    iconFile: "menu-symbolic.svg"
                    tip: page.sidebarOpen ? "사이드바 숨기기" : "사이드바 열기"
                    onClicked: page.toggleSidebarRequested()
                }

                Kirigami.Heading {
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.smallSpacing
                    text: page.title
                    level: 2
                    elide: Text.ElideRight
                }

                BarButton {
                    visible: appController.busy && appController.cancellable
                    enabled: !appController.stopRequested
                    iconFile: "stop-symbolic.svg"
                    tip: "중단"
                    onClicked: appController.requestStop()
                }
                BarButton {
                    iconFile: "refresh-symbolic.svg"
                    tip: "불러오기"
                    enabled: appController.loggedIn && !appController.busy
                    onClicked: appController.fetchPosts()
                }
                BarButton {
                    visible: page.selectionMode
                    iconFile: "check-all-symbolic.svg"
                    tip: appController.postModel.allSelected ? "선택 해제" : "모두 선택"
                    enabled: appController.postModel.count > 0 && !appController.busy
                    onClicked: appController.postModel.setAllChecked(!appController.postModel.allSelected)
                }
                BarButton {
                    iconFile: "log-symbolic.svg"
                    tip: "활동 로그"
                    onClicked: page.openLogRequested()
                }
            }

            Kirigami.Separator {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
            }
        }

        // Compact status / mode hints strip
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: infoRow.implicitHeight + Kirigami.Units.smallSpacing * 2
            color: Kirigami.Theme.alternateBackgroundColor

            RowLayout {
                id: infoRow
                anchors.fill: parent
                anchors.leftMargin: Kirigami.Units.largeSpacing
                anchors.rightMargin: Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.smallSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: appController.mode === 1
                        ? "최대 " + appController.maxFetchPosts + "건 조회 · 삭제는 되돌릴 수 없습니다"
                        : (appController.mode === 2
                            ? "백업할 글을 선택하세요 (JSON + CSV)"
                            : "최대 " + appController.maxFetchPosts + "건 조회 · 읽기 전용 모드")
                    opacity: 0.78
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                    elide: Text.ElideRight
                }

                Rectangle {
                    visible: appController.destructiveMode && appController.dryRun
                    implicitWidth: dryLabel.implicitWidth + 14
                    implicitHeight: 22
                    radius: 11
                    color: Qt.alpha(Kirigami.Theme.neutralTextColor, 0.18)

                    Controls.Label {
                        id: dryLabel
                        anchors.centerIn: parent
                        text: "모의 실행"
                        color: Kirigami.Theme.neutralTextColor
                        font.bold: true
                        font.pointSize: Kirigami.Theme.smallFont.pointSize - 1
                    }
                }

                Rectangle {
                    visible: appController.safeMode
                    implicitWidth: safeLabel.implicitWidth + 14
                    implicitHeight: 22
                    radius: 11
                    color: Qt.alpha(Kirigami.Theme.positiveTextColor, 0.16)

                    Controls.Label {
                        id: safeLabel
                        anchors.centerIn: parent
                        text: "안전 모드"
                        color: Kirigami.Theme.positiveTextColor
                        font.bold: true
                        font.pointSize: Kirigami.Theme.smallFont.pointSize - 1
                    }
                }
            }
        }

        Controls.ProgressBar {
            Layout.fillWidth: true
            visible: appController.busy
            indeterminate: appController.progressIndeterminate
            from: 0
            to: Math.max(1, appController.progressMax)
            value: appController.progressValue
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.smallSpacing
            visible: appController.cooldownText.length > 0
            type: Kirigami.MessageType.Warning
            text: appController.cooldownText
        }

        // Table column header on wide desktop screens
        Rectangle {
            Layout.fillWidth: true
            visible: page.wideLayout && appController.postModel.count > 0
            implicitHeight: headerRow.implicitHeight + Kirigami.Units.smallSpacing * 2
            color: Kirigami.Theme.backgroundColor

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.leftMargin: Kirigami.Units.largeSpacing
                anchors.rightMargin: Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.smallSpacing

                Controls.Label {
                    visible: page.selectionMode
                    Layout.preferredWidth: 36
                    text: "선택"
                    opacity: 0.7
                    font.bold: true
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                }
                Controls.Label {
                    Layout.preferredWidth: 96
                    text: "No."
                    opacity: 0.7
                    font.bold: true
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                }
                Controls.Label {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 320
                    text: "제목"
                    opacity: 0.7
                    font.bold: true
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                }
                Controls.Label {
                    Layout.preferredWidth: 145
                    text: "작성일"
                    opacity: 0.7
                    font.bold: true
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                }
                Controls.Label {
                    Layout.preferredWidth: 210
                    text: "링크"
                    opacity: 0.7
                    font.bold: true
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                }
                Controls.Label {
                    Layout.preferredWidth: 84
                    text: "잠금 / 복사"
                    horizontalAlignment: Text.AlignHCenter
                    opacity: 0.7
                    font.bold: true
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                }
            }

            Kirigami.Separator {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
            }
        }
    }

    ListView {
        id: listView
        model: appController.postModel
        clip: true
        reuseItems: true
        spacing: page.wideLayout ? 0 : Kirigami.Units.smallSpacing
        topMargin: page.wideLayout ? 0 : Kirigami.Units.smallSpacing
        bottomMargin: Kirigami.Units.largeSpacing

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - (Kirigami.Units.largeSpacing * 4)
            visible: listView.count === 0 && !appController.busy
            icon.name: "view-refresh-symbolic"
            icon.color: Kirigami.Theme.textColor
            text: "불러온 글이 없습니다"
            explanation: "아래 버튼을 눌러 내 orbi.kr 글을 불러오세요."
            helpfulAction: Kirigami.Action {
                text: "불러오기"
                icon.name: "view-refresh-symbolic"
                icon.color: Kirigami.Theme.textColor
                enabled: appController.loggedIn && !appController.busy
                onTriggered: appController.fetchPosts()
            }
        }

        delegate: Item {
            id: rowDelegate
            required property int index
            required property string postId
            required property string title
            required property string url
            required property string createdAt
            required property bool isChecked
            required property int status
            required property string statusText
            required property bool isDeleted
            required property bool isLocked
            required property int rowNumber

            readonly property bool deleteProtected: appController.destructiveMode && rowDelegate.isLocked
            readonly property bool canSelectRow: page.selectionMode && !rowDelegate.isDeleted && !rowDelegate.deleteProtected

            width: listView.width
            implicitHeight: page.wideLayout
                ? desktopRowLoader.implicitHeight
                : mobileCardLoader.implicitHeight

            Loader {
                id: desktopRowLoader
                active: page.wideLayout
                visible: active
                anchors.left: parent.left
                anchors.right: parent.right

                sourceComponent: Controls.ItemDelegate {
                    width: rowDelegate.width
                    enabled: !rowDelegate.isDeleted
                    highlighted: page.selectionMode && rowDelegate.isChecked
                    padding: Kirigami.Units.smallSpacing
                    leftPadding: Kirigami.Units.largeSpacing
                    rightPadding: Kirigami.Units.largeSpacing
                    onClicked: {
                        if (rowDelegate.canSelectRow && !appController.busy) {
                            appController.postModel.toggleChecked(rowDelegate.index)
                        }
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Controls.CheckBox {
                            id: desktopCheck
                            visible: page.selectionMode
                            Layout.preferredWidth: 36
                            checked: rowDelegate.isChecked
                            enabled: rowDelegate.canSelectRow && !appController.busy
                            onToggled: appController.postModel.setRowChecked(rowDelegate.index, checked)
                            indicator: Rectangle {
                                implicitWidth: 18
                                implicitHeight: 18
                                x: desktopCheck.leftPadding
                                y: (desktopCheck.height - height) / 2
                                radius: 4
                                color: desktopCheck.checked
                                    ? Kirigami.Theme.highlightColor
                                    : "transparent"
                                border.width: 1.5
                                border.color: desktopCheck.checked
                                    ? Kirigami.Theme.highlightColor
                                    : Qt.alpha(Kirigami.Theme.textColor, desktopCheck.enabled ? 0.5 : 0.22)

                                Controls.Label {
                                    anchors.centerIn: parent
                                    visible: desktopCheck.checked
                                    text: "✓"
                                    color: Kirigami.Theme.highlightedTextColor
                                    font.bold: true
                                    font.pixelSize: 12
                                }
                            }
                        }

                        RowLayout {
                            Layout.preferredWidth: 96
                            spacing: 4

                            Controls.Label {
                                text: String(rowDelegate.rowNumber)
                                opacity: 0.7
                                font.strikeout: rowDelegate.isDeleted
                            }

                            Rectangle {
                                visible: rowDelegate.isLocked
                                implicitWidth: lockPillDesktop.implicitWidth + 10
                                implicitHeight: 20
                                radius: 10
                                color: Qt.alpha(Kirigami.Theme.neutralTextColor, 0.18)

                                Controls.Label {
                                    id: lockPillDesktop
                                    anchors.centerIn: parent
                                    text: "잠금"
                                    color: Kirigami.Theme.neutralTextColor
                                    font.bold: true
                                    font.pointSize: Kirigami.Theme.smallFont.pointSize - 1
                                }
                            }

                            Rectangle {
                                visible: page.shortStatus(rowDelegate.status).length > 0
                                implicitWidth: statusPillDesktop.implicitWidth + 10
                                implicitHeight: 20
                                radius: 10
                                color: Qt.alpha(page.statusColor(rowDelegate.status), 0.16)

                                Controls.Label {
                                    id: statusPillDesktop
                                    anchors.centerIn: parent
                                    text: page.shortStatus(rowDelegate.status)
                                    color: page.statusColor(rowDelegate.status)
                                    font.bold: true
                                    font.pointSize: Kirigami.Theme.smallFont.pointSize - 1
                                }
                            }
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 320
                            text: rowDelegate.title
                            font.strikeout: rowDelegate.isDeleted
                            elide: Text.ElideRight
                        }

                        Controls.Label {
                            Layout.preferredWidth: 145
                            text: rowDelegate.createdAt
                            font.strikeout: rowDelegate.isDeleted
                            opacity: 0.75
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            elide: Text.ElideRight
                        }

                        Controls.Label {
                            Layout.preferredWidth: 210
                            text: rowDelegate.url
                            font.strikeout: rowDelegate.isDeleted
                            opacity: 0.65
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            elide: Text.ElideRight
                        }

                        RowLayout {
                            Layout.preferredWidth: 84
                            spacing: 2

                            Controls.ToolButton {
                                implicitWidth: 34
                                implicitHeight: 34
                                enabled: !appController.busy && !rowDelegate.isDeleted
                                Controls.ToolTip.visible: hovered
                                Controls.ToolTip.text: rowDelegate.isLocked ? "삭제 잠금 해제" : "삭제 잠금"
                                onClicked: appController.toggleLock(rowDelegate.postId)
                                contentItem: Item {
                                    Kirigami.Icon {
                                        anchors.centerIn: parent
                                        width: 16
                                        height: 16
                                        source: page.iconBase + (rowDelegate.isLocked ? "lock-symbolic.svg" : "unlock-symbolic.svg")
                                        isMask: true
                                        color: rowDelegate.isLocked
                                            ? Kirigami.Theme.neutralTextColor
                                            : Qt.alpha(Kirigami.Theme.textColor, 0.55)
                                    }
                                }
                            }

                            Controls.ToolButton {
                                implicitWidth: 34
                                implicitHeight: 34
                                Controls.ToolTip.visible: hovered
                                Controls.ToolTip.text: "링크 복사"
                                onClicked: appController.copyUrl(rowDelegate.index)
                                contentItem: Item {
                                    Kirigami.Icon {
                                        anchors.centerIn: parent
                                        width: 16
                                        height: 16
                                        source: page.iconBase + "copy-symbolic.svg"
                                        isMask: true
                                        color: Kirigami.Theme.textColor
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Mobile-native rounded card delegate (shows title, date/badges, and URL)
            Loader {
                id: mobileCardLoader
                active: !page.wideLayout
                visible: active
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: Kirigami.Units.mediumSpacing
                anchors.rightMargin: Kirigami.Units.mediumSpacing

                sourceComponent: Rectangle {
                    width: rowDelegate.width - Kirigami.Units.mediumSpacing * 2
                    implicitHeight: Math.max(Kirigami.Units.gridUnit * 4.2, mobileContent.implicitHeight + Kirigami.Units.mediumSpacing * 2)
                    radius: 12
                    opacity: rowDelegate.isDeleted ? 0.55 : 1.0
                    color: (page.selectionMode && rowDelegate.isChecked)
                        ? Qt.alpha(Kirigami.Theme.highlightColor, 0.13)
                        : (rowDelegate.deleteProtected
                            ? Qt.alpha(Kirigami.Theme.neutralTextColor, 0.08)
                            : Kirigami.Theme.alternateBackgroundColor)
                    border.width: (page.selectionMode && rowDelegate.isChecked) || rowDelegate.deleteProtected ? 1.5 : 1
                    border.color: (page.selectionMode && rowDelegate.isChecked)
                        ? Kirigami.Theme.highlightColor
                        : (rowDelegate.deleteProtected
                            ? Qt.alpha(Kirigami.Theme.neutralTextColor, 0.45)
                            : Qt.alpha(Kirigami.Theme.textColor, 0.08))

                    MouseArea {
                        anchors.fill: parent
                        enabled: rowDelegate.canSelectRow && !appController.busy
                        onClicked: appController.postModel.toggleChecked(rowDelegate.index)
                    }

                    RowLayout {
                        id: mobileContent
                        anchors.fill: parent
                        anchors.margins: Kirigami.Units.mediumSpacing
                        spacing: Kirigami.Units.smallSpacing

                        Controls.CheckBox {
                            id: mobileCheck
                            visible: page.selectionMode
                            checked: rowDelegate.isChecked
                            enabled: rowDelegate.canSelectRow && !appController.busy
                            onToggled: appController.postModel.setRowChecked(rowDelegate.index, checked)
                            indicator: Rectangle {
                                implicitWidth: 20
                                implicitHeight: 20
                                x: mobileCheck.leftPadding
                                y: (mobileCheck.height - height) / 2
                                radius: 5
                                color: mobileCheck.checked
                                    ? Kirigami.Theme.highlightColor
                                    : "transparent"
                                border.width: 1.5
                                border.color: mobileCheck.checked
                                    ? Kirigami.Theme.highlightColor
                                    : Qt.alpha(Kirigami.Theme.textColor, mobileCheck.enabled ? 0.5 : 0.22)

                                Controls.Label {
                                    anchors.centerIn: parent
                                    visible: mobileCheck.checked
                                    text: "✓"
                                    color: Kirigami.Theme.highlightedTextColor
                                    font.bold: true
                                    font.pixelSize: 13
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3

                            Controls.Label {
                                Layout.fillWidth: true
                                text: rowDelegate.title
                                font.bold: true
                                font.strikeout: rowDelegate.isDeleted
                                elide: Text.ElideRight
                                maximumLineCount: 2
                                wrapMode: Text.WordWrap
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Controls.Label {
                                    text: "#" + rowDelegate.rowNumber
                                        + (rowDelegate.createdAt.length > 0 ? " · " + rowDelegate.createdAt : "")
                                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                                    opacity: 0.72
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                Rectangle {
                                    visible: rowDelegate.isLocked
                                    implicitWidth: lockPillMobile.implicitWidth + 12
                                    implicitHeight: 20
                                    radius: 10
                                    color: Qt.alpha(Kirigami.Theme.neutralTextColor, 0.2)

                                    Controls.Label {
                                        id: lockPillMobile
                                        anchors.centerIn: parent
                                        text: "잠금"
                                        color: Kirigami.Theme.neutralTextColor
                                        font.bold: true
                                        font.pointSize: Kirigami.Theme.smallFont.pointSize - 1
                                    }
                                }

                                Rectangle {
                                    visible: page.shortStatus(rowDelegate.status).length > 0
                                    implicitWidth: statusPillMobile.implicitWidth + 12
                                    implicitHeight: 20
                                    radius: 10
                                    color: Qt.alpha(page.statusColor(rowDelegate.status), 0.18)

                                    Controls.Label {
                                        id: statusPillMobile
                                        anchors.centerIn: parent
                                        text: page.shortStatus(rowDelegate.status)
                                        color: page.statusColor(rowDelegate.status)
                                        font.bold: true
                                        font.pointSize: Kirigami.Theme.smallFont.pointSize - 1
                                    }
                                }
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                visible: rowDelegate.url.length > 0
                                text: rowDelegate.url
                                font.pointSize: Kirigami.Theme.smallFont.pointSize - 1
                                opacity: 0.58
                                elide: Text.ElideRight
                            }
                        }

                        RowLayout {
                            spacing: 2

                            Controls.ToolButton {
                                implicitWidth: 34
                                implicitHeight: 34
                                enabled: !appController.busy && !rowDelegate.isDeleted
                                Controls.ToolTip.visible: hovered
                                Controls.ToolTip.text: rowDelegate.isLocked ? "삭제 잠금 해제" : "삭제 잠금"
                                onClicked: appController.toggleLock(rowDelegate.postId)
                                contentItem: Item {
                                    Kirigami.Icon {
                                        anchors.centerIn: parent
                                        width: 18
                                        height: 18
                                        source: page.iconBase + (rowDelegate.isLocked ? "lock-symbolic.svg" : "unlock-symbolic.svg")
                                        isMask: true
                                        color: rowDelegate.isLocked
                                            ? Kirigami.Theme.neutralTextColor
                                            : Qt.alpha(Kirigami.Theme.textColor, 0.55)
                                    }
                                }
                            }

                            Controls.ToolButton {
                                implicitWidth: 34
                                implicitHeight: 34
                                Controls.ToolTip.visible: hovered
                                Controls.ToolTip.text: "링크 복사"
                                onClicked: appController.copyUrl(rowDelegate.index)
                                contentItem: Item {
                                    Kirigami.Icon {
                                        anchors.centerIn: parent
                                        width: 18
                                        height: 18
                                        source: page.iconBase + "copy-symbolic.svg"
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
    }

    // Bottom contextual action bar (thumb-friendly on mobile, crisp on desktop)
    footer: Rectangle {
        visible: appController.postModel.count > 0
        implicitHeight: footerRow.implicitHeight + Kirigami.Units.mediumSpacing * 2 + page.footerSafeBottom
        color: Kirigami.Theme.alternateBackgroundColor

        Kirigami.Separator {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
        }

        RowLayout {
            id: footerRow
            anchors.fill: parent
            anchors.leftMargin: Kirigami.Units.largeSpacing + appController.safeLeft
            anchors.rightMargin: Kirigami.Units.largeSpacing + appController.safeRight
            anchors.topMargin: Kirigami.Units.mediumSpacing
            anchors.bottomMargin: Kirigami.Units.mediumSpacing + page.footerSafeBottom
            spacing: Kirigami.Units.mediumSpacing

            Controls.Label {
                Layout.fillWidth: true
                text: page.selectionMode
                    ? ("선택 " + appController.postModel.selectedCount + "개 / 총 " + appController.postModel.count + "건")
                    : ("총 " + appController.postModel.count + "건")
                font.bold: true
            }

            Controls.Button {
                id: primaryActionBtn
                visible: page.selectionMode
                enabled: appController.canRunAction
                implicitHeight: Kirigami.Units.gridUnit * 2.2
                leftPadding: Kirigami.Units.largeSpacing
                rightPadding: Kirigami.Units.largeSpacing
                highlighted: true
                Kirigami.Theme.inherit: !appController.destructiveMode
                Kirigami.Theme.highlightColor: Kirigami.Theme.negativeTextColor
                onClicked: page.triggerPrimaryAction()

                contentItem: RowLayout {
                    spacing: Kirigami.Units.smallSpacing

                    Kirigami.Icon {
                        source: appController.destructiveMode
                            ? (page.iconBase + "trash-symbolic.svg")
                            : (page.iconBase + "download-symbolic.svg")
                        isMask: true
                        color: primaryActionBtn.enabled
                            ? Kirigami.Theme.textColor
                            : Kirigami.Theme.disabledTextColor
                        implicitWidth: 16
                        implicitHeight: 16
                    }

                    Controls.Label {
                        text: appController.actionLabel
                            + (appController.postModel.selectedCount > 0
                                ? " (" + appController.postModel.selectedCount + ")"
                                : "")
                        color: primaryActionBtn.enabled
                            ? Kirigami.Theme.textColor
                            : Kirigami.Theme.disabledTextColor
                        font.bold: true
                    }
                }
            }
        }
    }

    function statusColor(statusInt) {
        if (statusInt === 1) return Kirigami.Theme.positiveTextColor
        if (statusInt === 4) return Kirigami.Theme.negativeTextColor
        if (statusInt === 5 || statusInt === 3) return Kirigami.Theme.neutralTextColor
        return Kirigami.Theme.textColor
    }

    function shortStatus(statusInt) {
        if (statusInt === 1) return "삭제됨"
        if (statusInt === 2) return ""
        if (statusInt === 3) return "건너뜀"
        if (statusInt === 4) return "실패"
        if (statusInt === 5) return "429 제한"
        return ""
    }

    function triggerPrimaryAction() {
        const count = appController.postModel.selectedCount
        if (count <= 0) {
            return
        }
        if (!appController.destructiveMode) {
            appController.exportSelected()
            return
        }
        if (appController.dryRun) {
            appController.startDelete()
            return
        }
        page.confirmDeleteRequested(count)
    }
}
