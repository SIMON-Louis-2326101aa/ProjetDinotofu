// EN: Entry point for the native Qt6 desktop interface of Dinotofu.
// FR: Point d'entrée de l'interface graphique desktop native Qt6 de Dinotofu.

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QIcon>
#include <QRegularExpression>
#include <QTextStream>

#include "interface/qt/MainWindow.hpp"
#include "interface/qt/TerminalHandoff.hpp"

namespace
{
    // EN: Finds the project/install root from the executable directory so double-clicking works on Windows, Linux and macOS.
    // FR: Trouve la racine du projet/installation depuis le dossier de l'exécutable afin que le double-clic fonctionne sur Windows, Linux et macOS.
    QString resolveProjectRoot(const QString& appDirPath)
    {
        QDir dir(appDirPath);
        for (int depth = 0; depth < 5; ++depth)
        {
            if (dir.exists("assets") || dir.exists("styles"))
            {
                return dir.absolutePath();
            }
            if (dir.exists("data/assets") || dir.exists("data/styles"))
            {
                return dir.filePath("data");
            }
            if (!dir.cdUp())
            {
                break;
            }
        }
        return appDirPath;
    }

    // EN: Rewrites relative url(assets/...) entries in QSS to absolute paths so styles load regardless of platform or theme.
    // FR: Réécrit les entrées relatives url(assets/...) du QSS en chemins absolus pour un chargement fiable sur tous les OS et thèmes.
    QString resolveStylesheetUrls(QString qss, const QString& projectRoot)
    {
        const QString normalizedRoot = QDir::fromNativeSeparators(projectRoot);
        const QRegularExpression urlRe(R"(url\(\s*['"]?(assets/[^'")]+)['"]?\s*\))");
        QRegularExpressionMatchIterator it = urlRe.globalMatch(qss);

        QString result;
        qsizetype lastPos = 0;
        while (it.hasNext())
        {
            const QRegularExpressionMatch match = it.next();
            result += qss.mid(lastPos, match.capturedStart() - lastPos);
            result += QString("url(\"%1/%2\")").arg(normalizedRoot, match.captured(1));
            lastPos = match.capturedEnd();
        }
        result += qss.mid(lastPos);
        return result;
    }
}

int main(int argc, char* argv[])
{
    int exitCode = 0;

    {
        QApplication app(argc, argv);

        const QString projectRoot = resolveProjectRoot(QCoreApplication::applicationDirPath());
        QDir::setCurrent(projectRoot);

        QIcon appIcon(projectRoot + "/assets/branding/dinotofu.ico");
        if (appIcon.isNull())
        {
            appIcon = QIcon(projectRoot + "/assets/branding/dinotofu_site_logo_512.png");
        }
        if (!appIcon.isNull())
        {
            app.setWindowIcon(appIcon);
        }

        QFontDatabase::addApplicationFont(
            projectRoot + "/assets/fonts/CinzelDecorative-Black.ttf"
        );

        QFile styleFile(projectRoot + "/styles/dinotofu.qss");
        if (styleFile.open(QFile::ReadOnly | QFile::Text))
        {
            QTextStream stream(&styleFile);
            const QString rawStyle = stream.readAll();
            app.setStyleSheet(resolveStylesheetUrls(rawStyle, projectRoot));
        }

        bool startOnModeChoice = false;
        for (int i = 1; i < argc; ++i)
        {
            if (QString::fromUtf8(argv[i]) == "--choose-mode")
            {
                startOnModeChoice = true;
            }
        }

        MainWindow window(startOnModeChoice);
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
