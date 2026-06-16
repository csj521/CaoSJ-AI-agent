#include "InstallerDialog.h"
#include "core/InstallManager.h"
#include "core/PlatformUtils.h"

#include <QButtonGroup>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

// ─────────────────────────────────────────────────────────────────

InstallerDialog::InstallerDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("一键安装 Claude Code");
    resize(520, 560);
    setMinimumSize(460, 480);

    m_installMgr = new InstallManager(this);

    setupUi();
    refreshPrerequisites();

    connect(m_installMgr, &InstallManager::progressChanged,
            this, &InstallerDialog::onProgressChanged);
    connect(m_installMgr, &InstallManager::installFinished,
            this, &InstallerDialog::onInstallFinished);
    connect(m_installMgr, &InstallManager::logOutput,
            this, &InstallerDialog::onLogOutput);
}

void InstallerDialog::refreshPrerequisites()
{
    m_prereq = InstallManager::checkPrerequisites();

    if (m_prereq.nodeOk) {
        m_nodeStatus->setText(
            QString("✅ Node.js %1  |  npm %2")
                .arg(m_prereq.nodeVersion, m_prereq.npmVersion));
        m_nodeStatus->setStyleSheet(
            "QLabel { color: #5B9A5B; font-weight: 600; padding: 6px 8px; }");
        m_downloadNodeBtn->setVisible(false);
    } else {
        m_nodeStatus->setText("⚠️ 未检测到 Node.js — npm 安装方式不可用");
        m_nodeStatus->setStyleSheet(
            "QLabel { color: #C47F3A; font-weight: 600; padding: 6px 8px; }");
        m_downloadNodeBtn->setVisible(true);
    }

    // Disable npm option when Node.js is missing
    m_npmRadio->setEnabled(m_prereq.nodeOk && m_prereq.npmOk);
    if (!m_prereq.nodeOk && m_methodGroup->checkedId() == 0) {
        // Auto-switch to native script when npm is unavailable
        m_scriptRadio->setChecked(true);
    }

    // Update radio tooltips to reflect actual status
    if (m_prereq.nodeOk) {
        m_npmRadio->setToolTip(
            QString("npm %1 可用 — 通过 npm 全局安装").arg(m_prereq.npmVersion));
    } else {
        m_npmRadio->setToolTip("需要 Node.js — 请先下载安装 Node.js");
    }
}

void InstallerDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);

    auto *heading = new QLabel("下载并安装 Claude Code");
    heading->setObjectName("heading");
    mainLayout->addWidget(heading);

    auto *subheading = new QLabel("选择安装方式，一键完成下载与配置");
    subheading->setObjectName("subheading");
    mainLayout->addWidget(subheading);

    mainLayout->addSpacing(8);

    // ── Already installed check ──
    if (PlatformUtils::isClaudeCodeInstalled()) {
        QString ver = PlatformUtils::claudeCodeVersion();
        auto *installedLabel = new QLabel(
            QString("✅ Claude Code 已安装 (%1)").arg(ver));
        installedLabel->setStyleSheet(
            "QLabel { color: #5B9A5B; font-weight: 600; padding: 8px; }");
        mainLayout->addWidget(installedLabel);
    }

    // ── Prerequisites ──
    auto *prereqGroup = new QGroupBox("环境检测");
    auto *prereqLayout = new QVBoxLayout(prereqGroup);

    m_nodeStatus = new QLabel("检测中...");
    m_nodeStatus->setStyleSheet("QLabel { padding: 6px 8px; }");
    prereqLayout->addWidget(m_nodeStatus);

    m_downloadNodeBtn = new QPushButton("📥 下载安装 Node.js (LTS)");
    m_downloadNodeBtn->setToolTip(
        "打开浏览器前往 Node.js 官方下载页面 (v22 LTS)");
    m_downloadNodeBtn->setStyleSheet(
        "QPushButton { padding: 6px 14px; }");
    m_downloadNodeBtn->setVisible(false);
    prereqLayout->addWidget(m_downloadNodeBtn);

    connect(m_downloadNodeBtn, &QPushButton::clicked,
            this, &InstallerDialog::onDownloadNodeClicked);

    mainLayout->addWidget(prereqGroup);

    // ── Method selection ──
    auto *methodGroup = new QGroupBox("安装方式");
    auto *methodLayout = new QVBoxLayout(methodGroup);

    m_methodGroup = new QButtonGroup(this);

    m_npmRadio = new QRadioButton("📦 npm 全局安装 — npm install -g @anthropic-ai/claude-code");
    m_npmRadio->setToolTip("需要已安装 Node.js 和 npm");
    m_methodGroup->addButton(m_npmRadio, 0);
    methodLayout->addWidget(m_npmRadio);

    m_wingetRadio = new QRadioButton("🪟 WinGet 安装 — winget install Anthropic.ClaudeCode");
    m_wingetRadio->setToolTip("Windows 包管理器，无需 Node.js");
    m_methodGroup->addButton(m_wingetRadio, 1);
    methodLayout->addWidget(m_wingetRadio);

    m_scriptRadio = new QRadioButton("⚡ 原生安装脚本 — 一键安装，零依赖 (推荐)");
    m_scriptRadio->setToolTip("官方推荐方式，自动更新，无需 Node.js");
    m_methodGroup->addButton(m_scriptRadio, 2);
    methodLayout->addWidget(m_scriptRadio);

    // Default to npm — native script needs direct internet to downloads.claude.ai
    if (m_prereq.nodeOk && m_prereq.npmOk)
        m_npmRadio->setChecked(true);
    else
        m_scriptRadio->setChecked(true);

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_methodGroup, &QButtonGroup::idClicked,
            this, &InstallerDialog::onMethodChanged);
#else
    connect(m_methodGroup,
            QOverload<int>::of(&QButtonGroup::buttonClicked),
            this, &InstallerDialog::onMethodChanged);
#endif

    mainLayout->addWidget(methodGroup);

    // ── Progress ──
    m_progressBar = new QProgressBar();
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(true);
    mainLayout->addWidget(m_progressBar);

    // ── Log output ──
    m_logOutput = new QTextEdit();
    m_logOutput->setReadOnly(true);
    m_logOutput->setMaximumHeight(160);
    m_logOutput->setPlaceholderText("安装日志将显示在这里...");
    mainLayout->addWidget(m_logOutput);

    // ── Buttons ──
    auto *btnLayout = new QHBoxLayout();
    m_installBtn = new QPushButton("开始安装");
    m_installBtn->setDefault(true);
    m_cancelBtn = new QPushButton("取消");
    m_cancelBtn->setFlat(true);

    btnLayout->addStretch();
    btnLayout->addWidget(m_cancelBtn);
    btnLayout->addWidget(m_installBtn);
    mainLayout->addLayout(btnLayout);

    connect(m_installBtn, &QPushButton::clicked,
            this, &InstallerDialog::onInstallClicked);
    connect(m_cancelBtn, &QPushButton::clicked,
            this, &InstallerDialog::onCancelClicked);
}

// ── Slots ─────────────────────────────────────────────────────────

void InstallerDialog::onInstallClicked()
{
    if (m_installing) return;

    int methodId = m_methodGroup->checkedId();
    InstallManager::InstallMethod method;
    switch (methodId) {
    case 0: method = InstallManager::Npm;          break;
    case 1: method = InstallManager::Winget;       break;
    case 2:
    default: method = InstallManager::NativeScript; break;
    }

    // Re-check prerequisites before starting
    m_prereq = InstallManager::checkPrerequisites();
    if (!m_prereq.allOk(method)) {
        m_logOutput->clear();
        if (method == InstallManager::Npm && !m_prereq.nodeOk) {
            m_logOutput->append("❌ 未检测到 Node.js，无法使用 npm 安装。");
            m_logOutput->append("请点击上方按钮下载安装 Node.js 后重试。");
        } else if (method == InstallManager::Npm && !m_prereq.npmOk) {
            m_logOutput->append("❌ 未检测到 npm，请确认 Node.js 安装完整。");
        } else {
            m_logOutput->append("❌ 当前安装方式的前置条件不满足，请尝试其他方式。");
        }
        return;
    }

    m_installing = true;
    m_installBtn->setEnabled(false);
    m_npmRadio->setEnabled(false);
    m_wingetRadio->setEnabled(false);
    m_scriptRadio->setEnabled(false);
    m_downloadNodeBtn->setEnabled(false);
    m_logOutput->clear();
    m_progressBar->setValue(0);

    m_installMgr->startInstall(method);
}

void InstallerDialog::onCancelClicked()
{
    if (m_installing) {
        m_installMgr->cancelInstall();
        m_installing = false;
        m_installBtn->setEnabled(true);
        m_downloadNodeBtn->setEnabled(true);
    } else {
        reject();
    }
}

void InstallerDialog::onDownloadNodeClicked()
{
    QDesktopServices::openUrl(QUrl(PlatformUtils::nodeDownloadUrl()));
}

void InstallerDialog::onMethodChanged(int id)
{
    Q_UNUSED(id);
    // Refresh the tooltip hints when user switches methods
    refreshPrerequisites();
}

void InstallerDialog::onProgressChanged(int percent, const QString &status)
{
    m_progressBar->setValue(percent);
    m_progressBar->setFormat(status.isEmpty()
        ? QString("%1%").arg(percent)
        : QString("%1% — %2").arg(percent).arg(status));
}

void InstallerDialog::onInstallFinished(bool success, const QString &message)
{
    m_installing = false;
    m_installBtn->setEnabled(true);

    if (success) {
        m_progressBar->setValue(100);
        m_logOutput->append("✅ " + message);
        // Auto-accept after a short delay
        QTimer::singleShot(1500, this, &QDialog::accept);
    } else {
        m_logOutput->append("❌ " + message);
        m_npmRadio->setEnabled(true);
        m_wingetRadio->setEnabled(true);
        m_scriptRadio->setEnabled(true);
    }
}

void InstallerDialog::onLogOutput(const QString &line)
{
    m_logOutput->append(line.trimmed());
}
