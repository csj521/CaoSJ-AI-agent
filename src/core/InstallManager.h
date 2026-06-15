#pragma once

#include <QObject>
#include <QProcess>

/// Manages downloading and installing Claude Code via npm, winget, or native script
class InstallManager : public QObject
{
    Q_OBJECT
public:
    /// Supported installation methods
    enum InstallMethod {
        Npm,          ///< npm install -g @anthropic-ai/claude-code
        Winget,       ///< winget install --id Anthropic.ClaudeCode
        NativeScript  ///< Download and run native install script
    };

    /// Which prerequisites are missing for a given install method
    struct PrerequisiteStatus {
        bool nodeOk     = false;
        bool npmOk      = false;
        bool wingetOk   = false;
        bool powershellOk = false;  ///< always true on modern Windows
        QString nodeVersion;
        QString npmVersion;

        /// All clear for the selected method
        bool allOk(InstallMethod method) const;
    };

    explicit InstallManager(QObject *parent = nullptr);

    /// Check prerequisites for all methods
    static PrerequisiteStatus checkPrerequisites();

    /// Start the installation process
    void startInstall(InstallMethod method);

    /// Cancel an in-progress installation
    void cancelInstall();

    /// Check if Claude Code is already installed
    static bool isInstalled();

    /// Get the install command string for a method
    static QString installCommand(InstallMethod method);

signals:
    void progressChanged(int percent, const QString &statusText);
    void installFinished(bool success, const QString &message);
    void logOutput(const QString &line);

private slots:
    void onProcessReadyRead();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);

private:
    QProcess *m_process = nullptr;
    bool m_installing = false;
    InstallMethod m_method = Npm;
};
