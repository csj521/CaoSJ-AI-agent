#pragma once

#include <QString>
#include <QStringList>

namespace PlatformUtils {

/// Check if Windows 10 build 17763+ (ConPTY available)
bool isConPtyAvailable();

/// Check Windows 10 October 2018 Update or later
bool isWindows10OrLater();

/// Find the claude binary on PATH
QString findClaudeCodeBinary();

/// Find node binary on PATH
QString findNodeBinary();

/// Check if Node.js is installed and on PATH
bool isNodeInstalled();

/// Get Node.js version string (empty if not installed)
QString nodeVersion();

/// Check if npm is available (bundled with Node.js or stand-alone npm.cmd)
bool isNpmAvailable();

/// Get npm version string (empty if not available)
QString npmVersion();

/// Official Node.js download URL for Windows
QString nodeDownloadUrl();

/// Return the ~/.claude directory path (resolved for current user)
QString claudeCodeSettingsDir();

/// Return the ~/.claude/settings.json path
QString claudeCodeSettingsPath();

/// Return true if Claude Code is installed (native or npm)
bool isClaudeCodeInstalled();

/// Get Claude Code version string
QString claudeCodeVersion();

/// Get the default working directory
QString defaultWorkingDir();

/// Get the user's home directory
QString homeDir();

} // namespace PlatformUtils
