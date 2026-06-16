#include "MainWindow.h"
#include "InstallerDialog.h"
#include "SessionTabWidget.h"
#include "SettingsDialog.h"
#include "TerminalWidget.h"
#include "core/InstallManager.h"
#include "core/PlatformUtils.h"
#include "core/SessionManager.h"
#include "core/SettingsManager.h"
#include "core/ThemeManager.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QIcon>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>

// ─────────────────────────────────────────────────────────────────

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_sessionMgr  = new SessionManager(this);
    m_settingsMgr = new SettingsManager(this);
    m_installMgr  = new InstallManager(this);

    setupUi();
    setupToolbar();
    setupMenus();
    setupConnections();
    restoreGeometry();

    // Init status bar immediately
    statusBar()->showMessage("就绪");

    // Defer session creation until window is fully laid out and painted.
    // This ensures the terminal viewport has its final size, so the grid
    // is calculated correctly and the TUI displays without truncation.
    QTimer::singleShot(500, this, &MainWindow::onNewSession);
}

MainWindow::~MainWindow()
{
    saveGeometry();
    m_sessionMgr->closeAllSessions();
}

// ── UI Setup ──────────────────────────────────────────────────────

void MainWindow::setupUi()
{
    setWindowTitle("Caosj AI AGENT");
    setWindowIcon(QIcon(":/icons/app-icon.png"));
    resize(1360, 900);
    setMinimumSize(920, 600);

    // Central widget: tabbed terminal container
    m_tabWidget = new SessionTabWidget(m_sessionMgr, this);
    setCentralWidget(m_tabWidget);
}

void MainWindow::setupToolbar()
{
    m_toolBar = addToolBar("Main");
    m_toolBar->setMovable(false);
    m_toolBar->setIconSize(QSize(22, 22));
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);

    // ── Open Folder ──
    m_openFolderAction = m_toolBar->addAction(
        QIcon(":/icons/folder.svg"), "选择工作目录");
    m_openFolderAction->setToolTip("选择文件夹并在其中启动 Claude Code");

    // ── Auto Confirm ──
    m_autoConfirmAction = m_toolBar->addAction(
        QIcon(":/icons/auto-confirm.svg"), "自动确认");
    m_autoConfirmAction->setCheckable(true);
    m_autoConfirmAction->setToolTip("自动确认 yes/no 提示（无需手动点击）");
    m_autoConfirmAction->setChecked(false);

    // ── New Session ──
    m_newSessionAction = m_toolBar->addAction(
        QIcon(":/icons/plus.svg"), "新建会话 (Ctrl+T)");
    m_newSessionAction->setShortcut(QKeySequence("Ctrl+T"));
    m_newSessionAction->setToolTip("新建 Claude Code 会话");

    // ── Download / Install ──
    m_downloadAction = m_toolBar->addAction(
        QIcon(":/icons/download.svg"), "下载安装 Claude Code");
    m_downloadAction->setToolTip("下载并安装 Claude Code");

    // ── Stop ──
    m_stopAction = m_toolBar->addAction(
        QIcon(":/icons/stop.svg"), "停止当前会话 (Ctrl+C)");
    m_stopAction->setShortcut(QKeySequence("Ctrl+Shift+C"));
    m_stopAction->setToolTip("终止当前运行的 Claude Code 进程");

    // ── Clear ──
    m_clearAction = m_toolBar->addAction(
        QIcon(":/icons/trash.svg"), "清屏 (Ctrl+L)");
    m_clearAction->setShortcut(QKeySequence("Ctrl+L"));
    m_clearAction->setToolTip("清除终端输出");

    m_toolBar->addSeparator();

    // ── Settings ──
    m_settingsAction = m_toolBar->addAction(
        QIcon(":/icons/gear.svg"), "配置 (Ctrl+,)");
    m_settingsAction->setShortcut(QKeySequence("Ctrl+,"));
    m_settingsAction->setToolTip("配置 Claude Code 设置和主题");

    // ── Theme switcher (dropdown button) ──
    QAction *themeAction = m_toolBar->addAction("主题");
    themeAction->setToolTip("切换 UI 主题");
    QToolButton *themeBtn = qobject_cast<QToolButton *>(
        m_toolBar->widgetForAction(themeAction));
    if (themeBtn) {
        themeBtn->setPopupMode(QToolButton::InstantPopup);
        m_themeMenu = new QMenu(this);
        themeBtn->setMenu(m_themeMenu);
        themeBtn->setIcon(QIcon(":/icons/gear.svg"));

        auto addThemeEntry = [this](const QString &name, const QString &key) {
            QAction *a = m_themeMenu->addAction(name);
            a->setData(key);
            connect(a, &QAction::triggered, this, [this, key]() {
                onChangeTheme(key);
            });
        };
        addThemeEntry("☀️ 暖白 iOS", "warm-white");
        addThemeEntry("☁️ 极简白 iOS", "minimal-white");
        addThemeEntry("🌙 暗黑 iOS", "dark-ios");
    }
}

void MainWindow::setupMenus()
{
    // File menu
    QMenu *fileMenu = menuBar()->addMenu("文件(&F)");
    fileMenu->addAction(m_openFolderAction);
    fileMenu->addAction(m_newSessionAction);
    fileMenu->addAction(m_clearAction);
    fileMenu->addSeparator();
    fileMenu->addAction("退出(&Q)", this, &QWidget::close, QKeySequence("Alt+F4"));

    // Session menu
    QMenu *sessionMenu = menuBar()->addMenu("会话(&S)");
    sessionMenu->addAction(m_stopAction);
    sessionMenu->addSeparator();
    sessionMenu->addAction("关闭当前标签(&W)", this, &MainWindow::onCloseCurrentTab,
                           QKeySequence("Ctrl+W"));

    // Tools menu
    QMenu *toolsMenu = menuBar()->addMenu("工具(&T)");
    toolsMenu->addAction(m_downloadAction);
    toolsMenu->addAction(m_settingsAction);

    // Help menu
    QMenu *helpMenu = menuBar()->addMenu("帮助(&H)");
    helpMenu->addAction("关于 Caosj AI AGENT", this, [this]() {
        QMessageBox::about(this, "关于 Caosj AI AGENT",
            "<h3>Caosj AI AGENT v1.0.0</h3>"
            "<p>Claude Code 桌面终端 — 基于 Qt 6.8.3</p>"
            "<p>支持一键下载配置 Claude Code<br>"
            "三套 iOS 简约风格主题可选</p>");
    });
}

void MainWindow::setupConnections()
{
    // Session manager -> tab widget
    connect(m_sessionMgr, &SessionManager::sessionCreated,
            this, [this](const QString &id, TerminalWidget *widget) {
        QString title = m_sessionMgr->infoForSession(id).title;
        applyThemeToTerminal(widget);
        widget->setAutoConfirm(m_autoConfirmAction->isChecked());
        m_tabWidget->addSessionTab(widget, title);
        onUpdateStatusBar();
    });

    connect(m_sessionMgr, &SessionManager::sessionClosed,
            this, [this](const QString &) {
        onUpdateStatusBar();
    });

    connect(m_sessionMgr, &SessionManager::sessionTitleChanged,
            m_tabWidget, &SessionTabWidget::onSessionTitleChanged);

    // Toolbar actions
    connect(m_openFolderAction, &QAction::triggered,
            this, &MainWindow::onOpenFolder);
    connect(m_autoConfirmAction, &QAction::toggled,
            this, &MainWindow::onAutoConfirmToggled);
    connect(m_newSessionAction, &QAction::triggered,
            this, &MainWindow::onNewSession);
    connect(m_downloadAction, &QAction::triggered,
            this, &MainWindow::onShowInstaller);
    connect(m_settingsAction, &QAction::triggered,
            this, &MainWindow::onShowSettings);
    connect(m_stopAction, &QAction::triggered,
            this, &MainWindow::onStopProcess);
    connect(m_clearAction, &QAction::triggered,
            this, &MainWindow::onClearTerminal);
}

// ── Slots ─────────────────────────────────────────────────────────

void MainWindow::onAutoConfirmToggled(bool checked)
{
    for (const QString &id : m_sessionMgr->sessionIds()) {
        TerminalWidget *tw = m_sessionMgr->widgetForSession(id);
        if (tw) tw->setAutoConfirm(checked);
    }
    if (checked) {
        statusBar()->setStyleSheet(
            "QStatusBar {"
            "  background: #E8853B;"
            "  color: #FFFFFF;"
            "  font-weight: 700;"
            "  font-size: 13px;"
            "}");
        statusBar()->showMessage("⚡ 全自动 AI 接管模式已开启 — 将自动确认所有提示");
    } else {
        statusBar()->setStyleSheet(QString());
        statusBar()->showMessage("自动确认已关闭", 2000);
    }
}

void MainWindow::onOpenFolder()
{
    QString startDir = QDir::homePath();
    if (m_sessionMgr->sessionCount() > 0) {
        QStringList ids = m_sessionMgr->sessionIds();
        if (!ids.isEmpty()) {
            TerminalWidget *tw = m_sessionMgr->widgetForSession(ids.first());
            if (tw)
                startDir = tw->workingDir();
        }
    }

    QString dir = QFileDialog::getExistingDirectory(
        this, "选择 Claude Code 工作目录", startDir);
    if (!dir.isEmpty()) {
        m_sessionMgr->createSession(dir);
        statusBar()->showMessage(QString("已在新目录打开: %1").arg(dir), 5000);
    }
}

void MainWindow::onNewSession()
{
    m_sessionMgr->createSession();
}

void MainWindow::onShowInstaller()
{
    InstallerDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        statusBar()->showMessage("Claude Code 安装完成！", 5000);
    }
}

void MainWindow::onShowSettings()
{
    SettingsDialog dlg(m_settingsMgr, this);
    dlg.exec();
}

void MainWindow::onCloseCurrentTab()
{
    QString id = m_tabWidget->currentSessionId();
    if (!id.isEmpty())
        m_tabWidget->removeSessionTab(id);
}

void MainWindow::onClearTerminal()
{
    TerminalWidget *tw = m_tabWidget->currentTerminal();
    if (tw) tw->clearTerminal();
}

void MainWindow::onStopProcess()
{
    TerminalWidget *tw = m_tabWidget->currentTerminal();
    if (tw) tw->stopSession();
}

void MainWindow::applyThemeToTerminal(TerminalWidget *tw)
{
    if (!tw) return;
    AppTheme theme = ThemeManager::instance().currentTheme();
    switch (theme) {
    case AppTheme::WarmWhite:
        tw->applyThemeColors(QColor("#FEFCF8"), QColor("#3D3226"),
                             QColor(232, 133, 59, 50));
        break;
    case AppTheme::MinimalWhite:
        tw->applyThemeColors(QColor("#FAFAFA"), QColor("#1C1C1E"),
                             QColor(0, 122, 255, 45));
        break;
    case AppTheme::DarkIos:
        tw->applyThemeColors(QColor("#1A1A1C"), QColor("#E5E5EA"),
                             QColor(10, 132, 255, 70));
        break;
    }
}

void MainWindow::onChangeTheme(const QString &themeKey)
{
    AppTheme theme = ThemeManager::themeFromKey(themeKey);
    ThemeManager::instance().applyTheme(theme);
    ThemeManager::instance().saveTheme(theme);

    // Propagate to all open terminal widgets
    for (const QString &id : m_sessionMgr->sessionIds()) {
        TerminalWidget *tw = m_sessionMgr->widgetForSession(id);
        if (tw) applyThemeToTerminal(tw);
    }

    // Re-apply auto-confirm warning if active
    if (m_autoConfirmAction->isChecked()) {
        statusBar()->setStyleSheet(
            "QStatusBar { background: #E8853B; color: #FFFFFF; font-weight: 700; font-size: 13px; }");
        statusBar()->showMessage("⚡ 全自动 AI 接管模式已开启 — 将自动确认所有提示");
    } else {
        statusBar()->showMessage(
            QString("主题已切换为：%1").arg(ThemeManager::themeName(theme)), 3000);
    }
}

void MainWindow::onUpdateStatusBar()
{
    int count = m_sessionMgr->sessionCount();
    TerminalWidget *tw = m_tabWidget->currentTerminal();
    QString cwd = tw ? tw->workingDir() : QString();

    QString msg = QString("会话: %1").arg(count);
    if (!cwd.isEmpty())
        msg += QString("  |  目录: %1").arg(cwd);
    if (tw && tw->isRunning())
        msg += "  |  运行中";

    statusBar()->showMessage(msg);
}

// ── Window State ──────────────────────────────────────────────────

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_sessionMgr->sessionCount() > 1) {
        auto reply = QMessageBox::question(this, "退出",
            QString("有 %1 个活跃会话。确定退出吗？").arg(m_sessionMgr->sessionCount()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (reply != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }

    saveGeometry();
    m_sessionMgr->closeAllSessions();
    event->accept();
}

void MainWindow::restoreGeometry()
{
    QSettings settings("CaosjAI", "CaosjAI");
    QByteArray geo = settings.value("mainWindow/geometry").toByteArray();
    if (!geo.isEmpty())
        QMainWindow::restoreGeometry(geo);
}

void MainWindow::saveGeometry()
{
    QSettings settings("CaosjAI", "CaosjAI");
    settings.setValue("mainWindow/geometry", QMainWindow::saveGeometry());
}
