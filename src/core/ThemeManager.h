#pragma once

#include <QObject>
#include <QString>

class QApplication;

/// Three iOS-style themes
enum class AppTheme {
    WarmWhite = 0,    ///< Warm white iOS (default) — 暖白色 iOS 简约
    MinimalWhite,     ///< Minimal white iOS — 极简白 iOS 简约
    DarkIos           ///< Dark iOS — 黑暗 iOS 简约
};

/// Singleton manager for loading, switching, and persisting themes
class ThemeManager : public QObject
{
    Q_OBJECT
public:
    static ThemeManager &instance();

    /// Apply a theme to the given application (applies QSS + palette)
    void applyTheme(AppTheme theme);
    void applyThemeToApp(AppTheme theme, QApplication *app);

    /// Current theme
    AppTheme currentTheme() const;

    /// Theme name in Chinese
    static QString themeName(AppTheme theme);

    /// Theme key for persistence
    static QString themeKey(AppTheme theme);

    /// Resolve theme from persistence key
    static AppTheme themeFromKey(const QString &key);

    /// Path to QSS file for a theme
    static QString themeQssPath(AppTheme theme);

    /// Load theme from saved settings, default to WarmWhite
    void loadSavedTheme();

    /// Persist current theme choice
    void saveTheme(AppTheme theme);

signals:
    void themeChanged(AppTheme newTheme);

private:
    ThemeManager();
    ~ThemeManager() override = default;
    Q_DISABLE_COPY(ThemeManager)

    AppTheme m_currentTheme = AppTheme::WarmWhite;
};
