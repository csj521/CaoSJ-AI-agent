#include "InstallManager.h"
#include "PlatformUtils.h"

#include <QRegularExpression>

InstallManager::InstallManager(QObject *parent)
    : QObject(parent)
{
}

InstallManager::PrerequisiteStatus InstallManager::checkPrerequisites()
{
    PrerequisiteStatus s;
    s.nodeOk      = PlatformUtils::isNodeInstalled();
    s.nodeVersion = PlatformUtils::nodeVersion();
    s.npmOk       = PlatformUtils::isNpmAvailable();
    s.npmVersion  = PlatformUtils::npmVersion();
    s.powershellOk = PlatformUtils::isWindows10OrLater(); // PowerShell always present on Win10+
    s.wingetOk    = PlatformUtils::isWindows10OrLater();   // winget ships with Win10 1809+ App Installer

    return s;
}

bool InstallManager::PrerequisiteStatus::allOk(InstallMethod method) const
{
    switch (method) {
    case Npm:
        return nodeOk && npmOk;
    case Winget:
        return wingetOk;
    case NativeScript:
        return powershellOk;
    }
    return false;
}

bool InstallManager::isInstalled()
{
    return PlatformUtils::isClaudeCodeInstalled();
}

QString InstallManager::installCommand(InstallMethod method)
{
    switch (method) {
    case Npm:
        return "npm install -g @anthropic-ai/claude-code";
    case Winget:
        return "winget install --id Anthropic.ClaudeCode -e --accept-source-agreements";
    case NativeScript:
        return "powershell -Command \"irm https://claude.ai/install.ps1 | iex\"";
    }
    return {};
}

void InstallManager::startInstall(InstallMethod method)
{
    if (m_installing) return;

    m_method = method;
    m_installing = true;

    if (!m_process) {
        m_process = new QProcess(this);
        m_process->setProcessChannelMode(QProcess::MergedChannels);
        connect(m_process, &QProcess::readyRead,
                this, &InstallManager::onProcessReadyRead);
        connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, &InstallManager::onProcessFinished);
    }

    QString cmd;
    QStringList args;

    switch (method) {
    case Npm: {
        QString npmBin = PlatformUtils::findNodeBinary();
        if (npmBin.isEmpty()) {
            npmBin = "npm"; // hope it's on PATH
        } else {
            // Use npm.cmd / npm from the same directory as node
            npmBin.replace("node.exe", "npm.cmd");
        }
        cmd = npmBin;
        args = {"install", "-g", "@anthropic-ai/claude-code"};
        break;
    }
    case Winget:
        cmd = "winget";
        args = {"install", "--id", "Anthropic.ClaudeCode", "-e",
                "--accept-source-agreements", "--silent"};
        break;
    case NativeScript:
        cmd = "powershell";
        args = {"-Command",
                "Invoke-RestMethod -Uri https://claude.ai/install.ps1 | Invoke-Expression"};
        break;
    }

    emit progressChanged(5, QString("启动安装: %1").arg(installCommand(method)));
    m_process->start(cmd, args);
}

void InstallManager::cancelInstall()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(3000);
    }
    m_installing = false;
    emit installFinished(false, "安装已取消");
}

void InstallManager::onProcessReadyRead()
{
    QByteArray data = m_process->readAll();
    QString text = QString::fromUtf8(data);
    emit logOutput(text);

    // Try to parse progress from npm/winget output
    // npm outputs progress lines like "extract:foo:info  ..."
    static QRegularExpression pctRx(R"((\d+)%)");
    QRegularExpressionMatch match = pctRx.match(text);
    if (match.hasMatch()) {
        int pct = match.captured(1).toInt();
        emit progressChanged(pct, text.trimmed());
    }
}

void InstallManager::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    m_installing = false;

    bool success = (exitCode == 0 && status == QProcess::NormalExit);
    QString msg;
    if (success) {
        msg = QString("Claude Code 安装成功! 版本: %1")
                  .arg(PlatformUtils::claudeCodeVersion());
        emit progressChanged(100, "安装完成");
    } else {
        msg = QString("安装失败，退出码: %1").arg(exitCode);
        emit progressChanged(0, "安装失败");
    }

    emit installFinished(success, msg);
}
