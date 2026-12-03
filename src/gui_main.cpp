#include <QApplication>
#include <QFile>
#include <QFontDatabase>
#include <QIcon>
#include <QTextStream>

#include "interface/qt/MainWindow.hpp"
#include "interface/qt/TerminalHandoff.hpp"

int main(int argc, char* argv[])
{
    int exitCode = 0;

    {
        QApplication app(argc, argv);

        QIcon appIcon("assets/branding/dinotofu.ico");
        if (appIcon.isNull())
        {
            appIcon = QIcon("assets/branding/dinotofu_site_logo_512.png");
        }
        if (!appIcon.isNull())
        {
            app.setWindowIcon(appIcon);
        }

        QFontDatabase::addApplicationFont(
            "assets/fonts/CinzelDecorative-Black.ttf"
        );

        QFile styleFile("styles/dinotofu.qss");
        if (styleFile.open(QFile::ReadOnly))
        {
            QTextStream stream(&styleFile);
            app.setStyleSheet(stream.readAll());
        }

        MainWindow window;
        window.show();

        exitCode = app.exec();
    }

    if (exitCode == TerminalHandoff::kSwitchToTerminalExitCode)
    {
        if (TerminalHandoff::isLaunchedByLauncher())
        {
            return TerminalHandoff::kSwitchToTerminalExitCode;
        }
        return TerminalHandoff::performStandaloneHandoff(argc, argv);
    }

    return exitCode;
}
