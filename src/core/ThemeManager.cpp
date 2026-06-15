#include "ThemeManager.h"
#include "PlatformUtils.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPalette>
#include <QSettings>
#include <QStyleFactory>
#include <QWidget>

static const char *SETTINGS_ORG   = "CaosjAI";
static const char *SETTINGS_APP   = "CaosjAI";
static const char *KEY_THEME      = "app/theme";

ThemeManager &ThemeManager::instance()
{
    static ThemeManager mgr;
    return mgr;
}

ThemeManager::ThemeManager()
    : QObject(nullptr)
    , m_currentTheme(AppTheme::WarmWhite)
{
}

void ThemeManager::applyTheme(AppTheme theme)
{
    m_currentTheme = theme;
    QApplication *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    if (app)
        applyThemeToApp(theme, app);
    emit themeChanged(theme);
}

void ThemeManager::applyThemeToApp(AppTheme theme, QApplication *app)
{
    // 1. Set palette FIRST (used by elements not covered by QSS)
    QPalette pal;
    switch (theme) {
    case AppTheme::WarmWhite:
        pal.setColor(QPalette::Window,     QColor("#F9F6F1"));
        pal.setColor(QPalette::WindowText, QColor("#2C2416"));
        pal.setColor(QPalette::Base,       QColor("#FFFFFF"));
        pal.setColor(QPalette::Text,       QColor("#3D3226"));
        pal.setColor(QPalette::Button,     QColor("#E8853B"));
        pal.setColor(QPalette::ButtonText, QColor("#FFFFFF"));
        pal.setColor(QPalette::Highlight,  QColor(232, 133, 59, 40));
        pal.setColor(QPalette::HighlightedText, QColor("#2C2416"));
        pal.setColor(QPalette::ToolTipBase, QColor("#FFFFFF"));
        pal.setColor(QPalette::ToolTipText, QColor("#2C2416"));
        pal.setColor(QPalette::Link,       QColor("#E8853B"));
        break;
    case AppTheme::MinimalWhite:
        pal.setColor(QPalette::Window,     QColor("#F2F2F7"));
        pal.setColor(QPalette::WindowText, QColor("#1C1C1E"));
        pal.setColor(QPalette::Base,       QColor("#FFFFFF"));
        pal.setColor(QPalette::Text,       QColor("#1C1C1E"));
        pal.setColor(QPalette::Button,     QColor("#007AFF"));
        pal.setColor(QPalette::ButtonText, QColor("#FFFFFF"));
        pal.setColor(QPalette::Highlight,  QColor(0, 122, 255, 40));
        pal.setColor(QPalette::HighlightedText, QColor("#1C1C1E"));
        pal.setColor(QPalette::ToolTipBase, QColor("#FFFFFF"));
        pal.setColor(QPalette::ToolTipText, QColor("#1C1C1E"));
        pal.setColor(QPalette::Link,       QColor("#007AFF"));
        break;
    case AppTheme::DarkIos:
        pal.setColor(QPalette::Window,     QColor("#1C1C1E"));
        pal.setColor(QPalette::WindowText, QColor("#F5F5F7"));
        pal.setColor(QPalette::Base,       QColor("#2C2C2E"));
        pal.setColor(QPalette::Text,       QColor("#E5E5EA"));
        pal.setColor(QPalette::Button,     QColor("#0A84FF"));
        pal.setColor(QPalette::ButtonText, QColor("#FFFFFF"));
        pal.setColor(QPalette::Highlight,  QColor(10, 132, 255, 60));
        pal.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
        pal.setColor(QPalette::ToolTipBase, QColor("#2C2C2E"));
        pal.setColor(QPalette::ToolTipText, QColor("#E5E5EA"));
        pal.setColor(QPalette::Link,       QColor("#0A84FF"));
        break;
    }
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#8E8E93"));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor("#8E8E93"));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#8E8E93"));

    app->setPalette(pal);

    // 2. Load and apply QSS (overrides palette for styled widgets)
    QString qssPath = themeQssPath(theme);
    QFile qssFile(qssPath);
    QString styleSheet;
    if (qssFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        styleSheet = QString::fromUtf8(qssFile.readAll());
        qssFile.close();
    }

    app->setStyle(QStyleFactory::create("Fusion"));
    app->setStyleSheet(styleSheet);

    // 3. Force full repaint — ensures all widgets pick up new palette + QSS
    app->setPalette(pal); // re-apply after stylesheet
    for (QWidget *w : app->allWidgets()) {
        w->setPalette(pal);
    }

    m_currentTheme = theme;
    emit themeChanged(theme);
}

AppTheme ThemeManager::currentTheme() const
{
    return m_currentTheme;
}

QString ThemeManager::themeName(AppTheme theme)
{
    switch (theme) {
    case AppTheme::WarmWhite:    return QStringLiteral("暖白 iOS");
    case AppTheme::MinimalWhite: return QStringLiteral("极简白 iOS");
    case AppTheme::DarkIos:      return QStringLiteral("暗黑 iOS");
    }
    return {};
}

QString ThemeManager::themeKey(AppTheme theme)
{
    switch (theme) {
    case AppTheme::WarmWhite:    return QStringLiteral("warm-white");
    case AppTheme::MinimalWhite: return QStringLiteral("minimal-white");
    case AppTheme::DarkIos:      return QStringLiteral("dark-ios");
    }
    return {};
}

AppTheme ThemeManager::themeFromKey(const QString &key)
{
    if (key == "warm-white")    return AppTheme::WarmWhite;
    if (key == "minimal-white") return AppTheme::MinimalWhite;
    if (key == "dark-ios")      return AppTheme::DarkIos;
    return AppTheme::WarmWhite;
}

QString ThemeManager::themeQssPath(AppTheme theme)
{
    QString name = themeKey(theme);
    if (name.startsWith(':'))
        return name;
    return QStringLiteral(":/themes/") + name + ".qss";
}

void ThemeManager::loadSavedTheme()
{
    QSettings settings(SETTINGS_ORG, SETTINGS_APP);
    QString key = settings.value(KEY_THEME, "warm-white").toString();
    applyTheme(themeFromKey(key));
}

void ThemeManager::saveTheme(AppTheme theme)
{
    QSettings settings(SETTINGS_ORG, SETTINGS_APP);
    settings.setValue(KEY_THEME, themeKey(theme));
    settings.sync();
}
