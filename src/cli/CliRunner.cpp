#include "CliRunner.h"

#include "core/Config.h"
#include "core/OrbiClient.h"
#include "core/TimelineFetcher.h"

#include <QCoreApplication>
#include <QTextStream>

#include <iostream>
#include <string>

#ifdef Q_OS_UNIX
#include <termios.h>
#include <unistd.h>
#endif

namespace orbi {

namespace {

QString readPasswordFromTerminal()
{
    std::cout << "비밀번호: " << std::flush;
    std::string pw;

#ifdef Q_OS_UNIX
    termios oldt{};
    const bool isTty = ::isatty(STDIN_FILENO) != 0;
    if (isTty && ::tcgetattr(STDIN_FILENO, &oldt) == 0) {
        termios newt = oldt;
        newt.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        ::tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    }
    std::getline(std::cin, pw);
    if (isTty) {
        ::tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
        std::cout << '\n';
    }
#else
    std::getline(std::cin, pw);
#endif

    return QString::fromStdString(pw);
}

} // namespace

int runCliMode(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    std::cout << "아이디: " << std::flush;
    std::string rawId;
    std::getline(std::cin, rawId);
    const QString userId = QString::fromStdString(rawId).trimmed();
    const QString password = readPasswordFromTerminal();

    OrbiClient client;
    TimelineFetcher fetcher;
    int exitCode = 0;

    QObject::connect(&client, &OrbiClient::loginFailed, &app, [&](const QString &err) {
        std::cerr << "로그인 실패: " << err.toStdString() << '\n';
        exitCode = 1;
        app.quit();
    });

    QObject::connect(&client, &OrbiClient::loggedIn, &app, [&](const QString &) {
        fetcher.start(&client, config::kMaxFetchPosts, false);
    });

    QObject::connect(&fetcher, &TimelineFetcher::progress, &app, [](int rows, int page) {
        std::cout << "  " << page << "페이지 / " << rows << "건\n" << std::flush;
    });

    QObject::connect(&fetcher, &TimelineFetcher::finished, &app, [&](const QVector<Post> &posts, bool) {
        for (int i = 0; i < posts.size(); ++i) {
            const QString title = posts[i].title.left(60);
            std::cout << QStringLiteral("%1  %2  %3")
                             .arg(i + 1, 4)
                             .arg(posts[i].id, title)
                             .toStdString()
                      << '\n';
        }
        std::cout << "총 " << posts.size() << "건\n";
        exitCode = 0;
        app.quit();
    });

    QObject::connect(&fetcher, &TimelineFetcher::failed, &app, [&](const QString &err) {
        std::cerr << "실패: " << err.toStdString() << '\n';
        exitCode = 1;
        app.quit();
    });

    client.login(userId, password);
    app.exec();
    return exitCode;
}

} // namespace orbi

