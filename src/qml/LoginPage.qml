import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    readonly property string iconBase: "qrc:/qt/qml/io/github/openorbital/resources/icons/"
    property bool sidebarOpen: false
    signal toggleSidebarRequested()

    title: "로그인"

    header: Rectangle {
        width: page.width
        implicitHeight: appController.safeTop + Math.max(48, loginBarRow.implicitHeight + Kirigami.Units.smallSpacing * 2)
        color: Kirigami.Theme.backgroundColor

        RowLayout {
            id: loginBarRow
            anchors.fill: parent
            anchors.topMargin: appController.safeTop
            anchors.leftMargin: Kirigami.Units.smallSpacing + appController.safeLeft
            anchors.rightMargin: Kirigami.Units.smallSpacing + appController.safeRight
            spacing: 0

            Controls.ToolButton {
                implicitWidth: 44
                implicitHeight: 44
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: page.sidebarOpen ? "사이드바 숨기기" : "사이드바 열기"
                onClicked: page.toggleSidebarRequested()
                contentItem: Item {
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        width: 22
                        height: 22
                        source: page.iconBase + "menu-symbolic.svg"
                        isMask: true
                        color: Kirigami.Theme.textColor
                    }
                }
            }

            Kirigami.Heading {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.smallSpacing
                text: page.title
                level: 2
                elide: Text.ElideRight
            }
        }

        Kirigami.Separator {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 24
        Layout.alignment: Qt.AlignHCenter
        spacing: Kirigami.Units.largeSpacing

        Item {
            Layout.preferredHeight: Kirigami.Units.largeSpacing
        }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 88
            Layout.preferredHeight: 88
            radius: 22
            color: Kirigami.Theme.alternateBackgroundColor

            Image {
                anchors.centerIn: parent
                width: 68
                height: 68
                source: "qrc:/qt/qml/io/github/openorbital/resources/logo.png"
                sourceSize: Qt.size(136, 136)
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
                Layout.alignment: Qt.AlignHCenter
                text: "openORBItal"
                level: 1
            }

            Controls.Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                opacity: 0.72
                text: "내 orbi.kr 글을 한 곳에서 조회·백업·삭제"
            }
        }

        Rectangle {
            Layout.fillWidth: true
            radius: 14
            color: Kirigami.Theme.alternateBackgroundColor
            implicitHeight: formCol.implicitHeight + Kirigami.Units.largeSpacing * 2

            ColumnLayout {
                id: formCol
                anchors.fill: parent
                anchors.margins: Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.mediumSpacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Controls.Label {
                        text: "아이디"
                        font.bold: true
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                        opacity: 0.8
                    }

                    Controls.TextField {
                        id: idField
                        Layout.fillWidth: true
                        implicitHeight: Kirigami.Units.gridUnit * 2.4
                        placeholderText: "orbi.kr 아이디 입력"
                        enabled: !appController.loggingIn && !appController.loggedIn && !appController.webLoginOpen
                        onAccepted: pwField.forceActiveFocus()
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Controls.Label {
                        text: "비밀번호"
                        font.bold: true
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                        opacity: 0.8
                    }

                    Kirigami.PasswordField {
                        id: pwField
                        Layout.fillWidth: true
                        implicitHeight: Kirigami.Units.gridUnit * 2.4
                        placeholderText: "비밀번호 입력"
                        enabled: !appController.loggingIn && !appController.loggedIn && !appController.webLoginOpen
                        onAccepted: page.submitLogin()
                    }
                }

                Controls.Button {
                    id: loginBtn
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    implicitHeight: Kirigami.Units.gridUnit * 2.6
                    leftPadding: Kirigami.Units.largeSpacing
                    rightPadding: Kirigami.Units.largeSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    highlighted: true
                    enabled: !appController.loggingIn && !appController.loggedIn && !appController.webLoginOpen
                    onClicked: page.submitLogin()

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Item { Layout.fillWidth: true }

                        Kirigami.Icon {
                            source: page.iconBase + "login-symbolic.svg"
                            isMask: true
                            color: loginBtn.enabled
                                ? Kirigami.Theme.textColor
                                : Kirigami.Theme.disabledTextColor
                            implicitWidth: 18
                            implicitHeight: 18
                        }

                        Controls.Label {
                            text: appController.loggingIn ? "로그인 중..." : "로그인"
                            color: loginBtn.enabled
                                ? Kirigami.Theme.textColor
                                : Kirigami.Theme.disabledTextColor
                            font.bold: true
                        }

                        Item { Layout.fillWidth: true }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing

                    Kirigami.Separator {
                        Layout.fillWidth: true
                    }

                    Controls.Label {
                        text: "또는"
                        opacity: 0.65
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                    }

                    Kirigami.Separator {
                        Layout.fillWidth: true
                    }
                }

                Controls.Button {
                    id: webLoginBtn
                    Layout.fillWidth: true
                    implicitHeight: Kirigami.Units.gridUnit * 2.6
                    leftPadding: Kirigami.Units.largeSpacing
                    rightPadding: Kirigami.Units.largeSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    enabled: appController.webLoginAvailable
                        && !appController.loggingIn
                        && !appController.loggedIn
                        && !appController.webLoginOpen
                    onClicked: {
                        pwField.text = ""
                        appController.startWebLogin()
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Item { Layout.fillWidth: true }

                        Kirigami.Icon {
                            source: page.iconBase + "login-symbolic.svg"
                            isMask: true
                            color: webLoginBtn.enabled
                                ? Kirigami.Theme.textColor
                                : Kirigami.Theme.disabledTextColor
                            implicitWidth: 18
                            implicitHeight: 18
                        }

                        Controls.Label {
                            text: appController.webLoginOpen
                                ? "웹 로그인 창 열림..."
                                : "소셜 / 웹 로그인 (Apple · 카카오 · 네이버)"
                            color: webLoginBtn.enabled
                                ? Kirigami.Theme.textColor
                                : Kirigami.Theme.disabledTextColor
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Item { Layout.fillWidth: true }
                    }
                }

                Kirigami.InlineMessage {
                    Layout.fillWidth: true
                    visible: !appController.webLoginAvailable
                    type: Kirigami.MessageType.Warning
                    text: "이 빌드에 Qt6WebEngineWidgets가 없어 데스크톱 웹 로그인이 비활성화되었습니다. cmake(Qt6WebEngineWidgets)를 설치 후 다시 빌드하세요."
                }

                Controls.BusyIndicator {
                    Layout.alignment: Qt.AlignHCenter
                    running: appController.loggingIn
                    visible: running
                }
            }
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: true
            type: Kirigami.MessageType.Information
            text: "아이디/비밀번호 및 세션 쿠키는 디스크나 서버에 저장되지 않습니다. 앱을 닫으면 로그인 상태가 즉시 파기됩니다."
        }

        Controls.Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            opacity: 0.65
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            text: "Apple·카카오·네이버 소셜 로그인과 캡차·2단계 인증 계정은 '소셜 / 웹 로그인'을 사용하세요. (Google 로그인은 정책상 앱 내 브라우저에서 차단될 수 있습니다.)"
        }

        Item {
            Layout.preferredHeight: appController.safeBottom + Kirigami.Units.largeSpacing
        }
    }

    function submitLogin() {
        const uid = idField.text
        const pw = pwField.text
        pwField.text = ""
        appController.login(uid, pw)
    }
}
