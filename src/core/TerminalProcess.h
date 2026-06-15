#pragma once

#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSize>

#include <atomic>
#include <thread>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

/// Manages a child process connected via Windows ConPTY (pseudo-terminal).
/// Falls back to QProcess with redirected stdio if ConPTY unavailable.
class TerminalProcess : public QObject
{
    Q_OBJECT
public:
    explicit TerminalProcess(QObject *parent = nullptr);
    ~TerminalProcess() override;

    /// Start a command with arguments in the given working directory
    bool start(const QString &command, const QStringList &args = {},
               const QString &workingDir = QString(),
               const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment());

    /// Stop the process (graceful then forceful)
    void stop();

    /// Check if the process is running
    bool isRunning() const;

    /// Send input to the process stdin
    void writeInput(const QByteArray &data);

    /// Resize the terminal dimensions
    void resizeTerminal(int cols, int rows);

    /// Current terminal size
    QSize terminalSize() const;

    /// Process exit code (-1 if still running)
    int exitCode() const;

signals:
    void outputReady(const QByteArray &data);
    void processFinished(int exitCode);
    void errorOccurred(const QString &message);

private:
    // ── ConPTY backend ──
#ifdef Q_OS_WIN
    bool startConPty(const QString &command, const QStringList &args,
                     const QString &workingDir,
                     const QProcessEnvironment &env);
    void setupPseudoConsole(int cols, int rows);
    void closePseudoConsole();
    void readConPtyLoop();

    HPCON m_conPtyHandle = nullptr;
    HANDLE m_outputReadSide = nullptr;
    HANDLE m_outputWriteSide = nullptr;
    HANDLE m_inputReadSide = nullptr;
    HANDLE m_inputWriteSide = nullptr;
    PROCESS_INFORMATION m_procInfo = {};
    STARTUPINFOEXW m_startupInfo = {};
#endif

    // ── QProcess fallback ──
    bool startQProcess(const QString &command, const QStringList &args,
                       const QString &workingDir,
                       const QProcessEnvironment &env);

    QProcess *m_fallbackProcess = nullptr;

    // ── Shared ──
    bool m_useConPty = false;
    std::atomic<bool> m_running{false};
    std::thread m_readThread;
    COORD m_termSize = {120, 40};
    int m_exitCode = -1;
};
