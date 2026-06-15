#include "Application.h"
#include "core/ThemeManager.h"

#include <QIcon>
#include <QTimer>

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
    setApplicationName("CaosjAI");
    setApplicationVersion("1.0.0");
    setOrganizationName("CaosjAI");
    setOrganizationDomain("caosj.ai.local");
    setWindowIcon(QIcon(":/icons/app-icon.png"));

    // Apply saved theme before the main window appears
    ThemeManager::instance().loadSavedTheme();

    // Defer until the event loop starts
    QTimer::singleShot(0, this, &Application::onStartup);
}

void Application::onStartup()
{
    emit ready();
}
