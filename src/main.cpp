#include "app/AppController.h"
#include "cli/CliRunner.h"
#include "core/Models.h"

#include <QCommandLineParser>
#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#ifdef Q_OS_ANDROID
#include <QColor>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>
#else
#include <QApplication>
#endif

#include <cstring>

#ifdef Q_OS_ANDROID
namespace {

QPalette makeBreezePalette(bool dark)
{
    QPalette pal;
    if (dark) {
        const QColor window(QStringLiteral("#1b1e20"));
        const QColor base(QStringLiteral("#232629"));
        const QColor altBase(QStringLiteral("#2a2e32"));
        const QColor button(QStringLiteral("#2a2e32"));
        const QColor text(QStringLiteral("#fcfcfc"));
        const QColor disabledText(QStringLiteral("#7f8c8d"));
        const QColor highlight(QStringLiteral("#3daee9"));
        const QColor highlightedText(QStringLiteral("#fcfcfc"));
        const QColor link(QStringLiteral("#2980b9"));

        pal.setColor(QPalette::Window, window);
        pal.setColor(QPalette::WindowText, text);
        pal.setColor(QPalette::Base, base);
        pal.setColor(QPalette::AlternateBase, altBase);
        pal.setColor(QPalette::ToolTipBase, altBase);
        pal.setColor(QPalette::ToolTipText, text);
        pal.setColor(QPalette::Text, text);
        pal.setColor(QPalette::PlaceholderText, disabledText);
        pal.setColor(QPalette::Button, button);
        pal.setColor(QPalette::ButtonText, text);
        pal.setColor(QPalette::BrightText, Qt::white);
        pal.setColor(QPalette::Highlight, highlight);
        pal.setColor(QPalette::HighlightedText, highlightedText);
        pal.setColor(QPalette::Link, link);
        pal.setColor(QPalette::Mid, QColor(QStringLiteral("#3b4045")));
        pal.setColor(QPalette::Dark, QColor(QStringLiteral("#141719")));
        pal.setColor(QPalette::Light, QColor(QStringLiteral("#3b4045")));

        pal.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
        pal.setColor(QPalette::Disabled, QPalette::Text, disabledText);
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    } else {
        const QColor window(QStringLiteral("#eff0f1"));
        const QColor base(QStringLiteral("#fcfcfc"));
        const QColor altBase(QStringLiteral("#f7f7f7"));
        const QColor button(QStringLiteral("#fcfcfc"));
        const QColor text(QStringLiteral("#232629"));
        const QColor disabledText(QStringLiteral("#7f8c8d"));
        const QColor highlight(QStringLiteral("#3daee9"));
        const QColor highlightedText(QStringLiteral("#fcfcfc"));
        const QColor link(QStringLiteral("#2980b9"));

        pal.setColor(QPalette::Window, window);
        pal.setColor(QPalette::WindowText, text);
        pal.setColor(QPalette::Base, base);
        pal.setColor(QPalette::AlternateBase, altBase);
        pal.setColor(QPalette::ToolTipBase, base);
        pal.setColor(QPalette::ToolTipText, text);
        pal.setColor(QPalette::Text, text);
        pal.setColor(QPalette::PlaceholderText, disabledText);
        pal.setColor(QPalette::Button, button);
        pal.setColor(QPalette::ButtonText, text);
        pal.setColor(QPalette::BrightText, Qt::white);
        pal.setColor(QPalette::Highlight, highlight);
        pal.setColor(QPalette::HighlightedText, highlightedText);
        pal.setColor(QPalette::Link, link);
        pal.setColor(QPalette::Mid, QColor(QStringLiteral("#bdc3c7")));
        pal.setColor(QPalette::Dark, QColor(QStringLiteral("#95a5a6")));
        pal.setColor(QPalette::Light, Qt::white);

        pal.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
        pal.setColor(QPalette::Disabled, QPalette::Text, disabledText);
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);
    }
    return pal;
}

} // namespace
#endif

int main(int argc, char *argv[])
{
    // Handle --cli before creating a GUI application so headless terminals work cleanly.
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--cli") == 0) {
            return orbi::runCliMode(argc, argv);
        }
    }

#ifdef Q_OS_ANDROID
    QGuiApplication app(argc, argv);
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.breeze"));
    }
    auto applyAndroidPalette = [](Qt::ColorScheme scheme) {
        const bool dark = (scheme == Qt::ColorScheme::Dark);
        QGuiApplication::setPalette(makeBreezePalette(dark));
    };
    if (QStyleHints *hints = QGuiApplication::styleHints()) {
        applyAndroidPalette(hints->colorScheme());
        QObject::connect(hints, &QStyleHints::colorSchemeChanged, &app, applyAndroidPalette);
    }
#else
    // Prevent external key-logging or remote DevTools inspection of the login browser.
    qunsetenv("SSLKEYLOGFILE");
    if (!qEnvironmentVariableIsSet("OPENORBITAL_DEBUG_WEBLOGIN")) {
        qunsetenv("QTWEBENGINE_REMOTE_DEBUGGING");
    }
#ifdef OPENORBITAL_HAS_WEBENGINE
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
#endif
    QApplication app(argc, argv);
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    }
#endif
#endif

    QCoreApplication::setOrganizationName(QStringLiteral("openORBItal"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("openorbital.github.io"));
    QCoreApplication::setApplicationName(QStringLiteral("openORBItal"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.4.0"));
    QGuiApplication::setDesktopFileName(QStringLiteral("openorbital"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("내 orbi.kr 계정의 글을 목록으로 보고, 선택하여 백업하거나 삭제하는 도구."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({
        QStringLiteral("cli"),
        QStringLiteral("GUI 없이 목록만 출력 (스크레이퍼 점검용)"),
    });
    parser.process(app);

    {
        const QImage base = QImage(QStringLiteral(":/qt/qml/io/github/openorbital/resources/logo.png"))
                                .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (!base.isNull()) {
            QIcon appIcon;
            for (const int sz : {256, 128, 64, 48, 32, 24, 22, 16}) {
                appIcon.addPixmap(QPixmap::fromImage(
                    base.scaled(sz, sz, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            }
            app.setWindowIcon(appIcon);
        }
    }

    orbi::AppController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("appController"), &controller);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("io.github.openorbital"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

