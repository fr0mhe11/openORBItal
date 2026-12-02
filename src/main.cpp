#include "app/AppController.h"
#include "cli/CliRunner.h"
#include "core/Models.h"

#include <QCommandLineParser>
#include <QFile>
#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QResource>
#include <QUrl>
#include <QWindow>

#ifdef Q_OS_ANDROID
#include <QGuiApplication>
#else
#include <QApplication>
#endif

#ifdef OPENORBITAL_HAS_KICONTHEMES
#include <KIconTheme>
#endif

#include <cstring>

int main(int argc, char *argv[])
{
    // Handle --cli before creating a GUI application so headless terminals work cleanly.
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--cli") == 0) {
            return orbi::runCliMode(argc, argv);
        }
    }

#ifdef Q_OS_ANDROID
#ifdef OPENORBITAL_HAS_KICONTHEMES
    // Must be called before QGuiApplication so KIconEngine & KColorSchemeManager
    // hook into Qt's icon loader for automatic light/dark SVG recoloring.
    KIconTheme::initTheme();
#endif
    QGuiApplication app(argc, argv);
    QResource::registerResource(QStringLiteral("assets:/share/breeze-icons.rcc"));
    QIcon::setThemeName(QStringLiteral("breeze"));
    QIcon::setFallbackThemeName(QStringLiteral("breeze"));
#ifdef OPENORBITAL_HAS_KICONTHEMES
    KIconTheme::reconfigure();
#endif
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.breeze"));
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
#if defined(Q_OS_MACOS) && defined(OPENORBITAL_HAS_KICONTHEMES)
    // Must be called before QApplication so KIconEngine & KColorSchemeManager
    // hook into Qt's icon loader for automatic light/dark SVG recoloring.
    KIconTheme::initTheme();
#endif
    QApplication app(argc, argv);
#if defined(Q_OS_MACOS)
    {
        const QString rccPath = QCoreApplication::applicationDirPath()
            + QStringLiteral("/../Resources/breeze-icons.rcc");
        if (QFile::exists(rccPath)) {
            QResource::registerResource(rccPath);
        }
        QIcon::setThemeName(QStringLiteral("breeze"));
        QIcon::setFallbackThemeName(QStringLiteral("breeze"));
#ifdef OPENORBITAL_HAS_KICONTHEMES
        KIconTheme::reconfigure();
#endif
    }
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.breeze"));
    }
#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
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

    if (auto *rootWindow = qobject_cast<QWindow *>(engine.rootObjects().constFirst())) {
        controller.attachWindow(rootWindow);
    }

    return app.exec();
}

