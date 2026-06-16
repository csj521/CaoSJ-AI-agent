#pragma once

#include <QMainWindow>
#include <QHash>

class SessionManager;
class SessionTabWidget;
class SettingsManager;
class InstallManager;
class TerminalWidget;
class QToolBar;
class QMenu;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onNewSession();
    void onOpenFolder();
    void onAutoConfirmToggled(bool checked);
    void onShowInstaller();
    void onShowSettings();
    void onCloseCurrentTab();
    void onClearTerminal();
    void onStopProcess();
    void onChangeTheme(const QString &themeKey);
    void onUpdateStatusBar();
    void applyThemeToTerminal(TerminalWidget *tw);

private:
    void setupUi();
    void setupToolbar();
    void setupMenus();
    void setupConnections();
    void restoreGeometry();
    void saveGeometry();

    SessionManager   *m_sessionMgr   = nullptr;
    SessionTabWidget *m_tabWidget    = nullptr;
    SettingsManager  *m_settingsMgr  = nullptr;
    InstallManager   *m_installMgr   = nullptr;

    QToolBar *m_toolBar = nullptr;
    QMenu    *m_themeMenu = nullptr;

    // Actions
    QAction *m_openFolderAction   = nullptr;
    QAction *m_autoConfirmAction  = nullptr;
    QAction *m_newSessionAction   = nullptr;
    QAction *m_downloadAction     = nullptr;
    QAction *m_settingsAction     = nullptr;
    QAction *m_stopAction         = nullptr;
    QAction *m_clearAction        = nullptr;
};
