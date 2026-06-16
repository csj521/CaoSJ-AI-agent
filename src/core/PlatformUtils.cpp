#include "PlatformUtils.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QVersionNumber>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace PlatformUtils {

bool isConPtyAvailable()
{
#ifdef Q_OS_WIN
    // Windows 10 build 17763+ (October 2018 Update)
    return QSysInfo::kernelVersion().toInt() >= 10;
#else
    return false;
#endif
}

bool isWindows10OrLater()
{
#ifdef Q_OS_WIN
    return QSysInfo::productVersion().toInt() >= 10;
#else
    return false;
#endif
}

QString findClaudeCodeBinary()
{
    QStringList searchPaths;

    // Native Claude Code exe (bundled by npm)
    searchPaths << QDir::homePath() + "/AppData/Roaming/npm/node_modules/@anthropic-ai/claude-code/bin";

    // Native installer paths (install.ps1 / winget)
    searchPaths << QDir::homePath() + "/AppData/Local/AnthropicClaude";
    searchPaths << QDir::homePath() + "/AppData/Local/AnthropicClaude/bin";
    searchPaths << QDir::homePath() + "/AppData/Local/Programs/Claude Code";
    searchPaths << "C:/Program Files/Claude Code";
    searchPaths << QDir::homePath() + "/.local/bin";

    // npm global paths
    searchPaths << QDir::homePath() + "/AppData/Roaming/npm";
    searchPaths << QDir::homePath() + "/AppData/Roaming/npm/node_modules/.bin";
    searchPaths << QDir::homePath() + "/AppData/Roaming/npm/node_modules/@anthropic-ai/claude-code/dist";

    // System PATH
    QStringList pathDirs = QProcessEnvironment::systemEnvironment().value("PATH").split(';');
    searchPaths.append(pathDirs);

    QStringList exeNames = {"claude.cmd", "claude.bat", "claude.exe", "claude"};

    for (const QString &dir : searchPaths) {
        for (const QString &name : exeNames) {
            QString fullPath = QDir(dir).filePath(name);
            if (QFileInfo::exists(fullPath)) {
                return QDir::toNativeSeparators(fullPath);
            }
        }
    }

    return {};
}

QString findNodeBinary()
{
    QStringList searchDirs;
    searchDirs << "C:/Program Files/nodejs";
    searchDirs << QDir::homePath() + "/AppData/Roaming/nvm";

    QStringList pathDirs = QProcessEnvironment::systemEnvironment().value("PATH").split(';');
    searchDirs.append(pathDirs);

    for (const QString &dir : searchDirs) {
        QString fullPath = QDir(dir).filePath("node.exe");
        if (QFileInfo::exists(fullPath))
            return QDir::toNativeSeparators(fullPath);
    }

    return {};
}

QString claudeCodeSettingsDir()
{
    return QDir::homePath() + "/.claude";
}

QString claudeCodeSettingsPath()
{
    return claudeCodeSettingsDir() + "/settings.json";
}

bool isNodeInstalled()
{
    return !findNodeBinary().isEmpty();
}

QString nodeVersion()
{
    QString nodeBin = findNodeBinary();
    if (nodeBin.isEmpty())
        return {};

    QProcess proc;
    proc.start(nodeBin, {"--version"}, QIODevice::ReadOnly);
    proc.waitForFinished(5000);
    return QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
}

bool isNpmAvailable()
{
    // npm is bundled with Node.js; check both npm.cmd and the bundled npm-cli
    QStringList searchDirs;
    QString nodeDir = findNodeBinary();
    if (!nodeDir.isEmpty()) {
        // npm.cmd lives alongside node.exe
        QFileInfo nodeInfo(nodeDir);
        searchDirs << nodeInfo.absolutePath();
    }

    QStringList pathDirs = QProcessEnvironment::systemEnvironment().value("PATH").split(';');
    searchDirs.append(pathDirs);

    for (const QString &dir : searchDirs) {
        if (QFileInfo::exists(QDir(dir).filePath("npm.cmd")))
            return true;
        if (QFileInfo::exists(QDir(dir).filePath("npm")))
            return true;
    }
    return false;
}

QString npmVersion()
{
    QString npmBin;
    QString nodeDir = findNodeBinary();
    if (!nodeDir.isEmpty()) {
        QFileInfo nodeInfo(nodeDir);
        QString candidate = QDir(nodeInfo.absolutePath()).filePath("npm.cmd");
        if (QFileInfo::exists(candidate))
            npmBin = candidate;
    }
    if (npmBin.isEmpty()) {
        // fallback to PATH
        npmBin = "npm";
    }

    QProcess proc;
    proc.start(npmBin, {"--version"}, QIODevice::ReadOnly);
    proc.waitForFinished(5000);
    return QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
}

QString nodeDownloadUrl()
{
    return "https://nodejs.org/dist/v22.19.0/node-v22.19.0-x64.msi";
}

bool isClaudeCodeInstalled()
{
    return !findClaudeCodeBinary().isEmpty();
}

QString claudeCodeVersion()
{
    QProcess proc;
    QString claudeBin = findClaudeCodeBinary();
    if (claudeBin.isEmpty())
        return {};

    proc.start(claudeBin, {"--version"}, QIODevice::ReadOnly);
    proc.waitForFinished(5000);
    return QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
}

QString defaultWorkingDir()
{
    return QDir::homePath();
}

QString homeDir()
{
    return QDir::homePath();
}

} // namespace PlatformUtils
