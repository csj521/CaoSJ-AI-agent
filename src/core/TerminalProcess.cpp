#include "TerminalProcess.h"
#include "PlatformUtils.h"

#include <QDebug>
#include <QDir>

#ifdef Q_OS_WIN
#include <Userenv.h>
#include <WinCon.h>

#ifndef PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
#define PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE 0x00020016
#endif

using CreatePseudoConsoleFunc = HRESULT (WINAPI *)(
    COORD size, HANDLE hInput, HANDLE hOutput, DWORD dwFlags, HPCON *phPC);
using ResizePseudoConsoleFunc = HRESULT (WINAPI *)(HPCON hPC, COORD size);
using ClosePseudoConsoleFunc = VOID (WINAPI *)(HPCON hPC);

static CreatePseudoConsoleFunc pCreatePseudoConsole = nullptr;
static ResizePseudoConsoleFunc pResizePseudoConsole = nullptr;
static ClosePseudoConsoleFunc  pClosePseudoConsole  = nullptr;
static bool                    sConPtyLoaded         = false;

static void loadConPty()
{
    if (sConPtyLoaded) return;
    sConPtyLoaded = true;
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    if (!k32) return;
    pCreatePseudoConsole  = (CreatePseudoConsoleFunc) GetProcAddress(k32, "CreatePseudoConsole");
    pResizePseudoConsole  = (ResizePseudoConsoleFunc) GetProcAddress(k32, "ResizePseudoConsole");
    pClosePseudoConsole   = (ClosePseudoConsoleFunc)  GetProcAddress(k32, "ClosePseudoConsole");
}
#endif

// ─────────────────────────────────────────────────────────────────

TerminalProcess::TerminalProcess(QObject *parent)
    : QObject(parent)
{
#ifdef Q_OS_WIN
    loadConPty();
    m_useConPty = (pCreatePseudoConsole && pResizePseudoConsole && pClosePseudoConsole);
#endif
    ZeroMemory(&m_termSize, sizeof(m_termSize));
    m_termSize.X = 140;
    m_termSize.Y = 50;
}

TerminalProcess::~TerminalProcess()
{
    stop();
#ifdef Q_OS_WIN
    closePseudoConsole();
#endif
    if (m_fallbackProcess && m_fallbackProcess->state() != QProcess::NotRunning) {
        m_fallbackProcess->kill();
        m_fallbackProcess->waitForFinished(2000);
    }
}

// ── Start ────────────────────────────────────────────────────────

bool TerminalProcess::start(const QString &command, const QStringList &args,
                            const QString &workingDir,
                            const QProcessEnvironment &env)
{
    if (m_running) stop();

    QString wd = workingDir.isEmpty() ? QDir::homePath() : workingDir;

#ifdef Q_OS_WIN
    if (m_useConPty) {
        // For .cmd/.bat, wrap with cmd.exe /c for ConPTY
        QString actualCmd = command;
        QStringList actualArgs = args;
        if (command.endsWith(".cmd", Qt::CaseInsensitive) ||
            command.endsWith(".bat", Qt::CaseInsensitive)) {
            actualCmd = "cmd.exe";
            actualArgs.clear();
            actualArgs << "/c" << command;
            actualArgs.append(args);
        } else if (!command.endsWith(".exe", Qt::CaseInsensitive)) {
            // No extension — try as-is, may be a native binary
        }
        bool ok = startConPty(actualCmd, actualArgs, wd, env);
        if (ok) {
            m_running = true;
            return true;
        }
    }
#endif

    return startQProcess(command, args, wd, env);
}

// ── Stop ─────────────────────────────────────────────────────────

void TerminalProcess::stop()
{
    if (!m_running.exchange(false)) return;

#ifdef Q_OS_WIN
    // Kill child process
    if (m_procInfo.hProcess) {
        TerminateProcess(m_procInfo.hProcess, 1);
        WaitForSingleObject(m_procInfo.hProcess, 500);
        DWORD code = 0;
        GetExitCodeProcess(m_procInfo.hProcess, &code);
        m_exitCode = static_cast<int>(code);
        CloseHandle(m_procInfo.hProcess);
        CloseHandle(m_procInfo.hThread);
        m_procInfo = {};
    }

    // Cancel any pending ReadFile in the reader thread
    if (m_readThread.joinable()) {
        DWORD tid = GetThreadId(m_readThread.native_handle());
        HANDLE hThread = OpenThread(THREAD_TERMINATE, FALSE, tid);
        if (hThread) {
            CancelSynchronousIo(hThread);
            CloseHandle(hThread);
        }
    }

    // Close ConPTY pipes
    closePseudoConsole();

    // Join reader thread — should return immediately now
    if (m_readThread.joinable()) {
        m_readThread.join();
    }
#endif

    if (m_fallbackProcess && m_fallbackProcess->state() != QProcess::NotRunning) {
        m_fallbackProcess->terminate();
    }

    emit processFinished(m_exitCode);
}

bool TerminalProcess::isRunning() const { return m_running; }

void TerminalProcess::writeInput(const QByteArray &data)
{
#ifdef Q_OS_WIN
    if (m_inputWriteSide) {
        DWORD written = 0;
        WriteFile(m_inputWriteSide, data.constData(),
                  static_cast<DWORD>(data.size()), &written, nullptr);
        return;
    }
#endif
    if (m_fallbackProcess && m_fallbackProcess->state() == QProcess::Running)
        m_fallbackProcess->write(data);
}

void TerminalProcess::resizeTerminal(int cols, int rows)
{
    m_termSize.X = static_cast<SHORT>(cols);
    m_termSize.Y = static_cast<SHORT>(rows);
#ifdef Q_OS_WIN
    if (m_conPtyHandle && pResizePseudoConsole)
        pResizePseudoConsole(m_conPtyHandle, m_termSize);
#endif
}

QSize TerminalProcess::terminalSize() const
{
    return QSize(m_termSize.X, m_termSize.Y);
}

int TerminalProcess::exitCode() const { return m_exitCode; }

// ── ConPTY ────────────────────────────────────────────────────────

#ifdef Q_OS_WIN

void TerminalProcess::setupPseudoConsole(int cols, int rows)
{
    closePseudoConsole();
    m_termSize = {static_cast<SHORT>(cols), static_cast<SHORT>(rows)};

    HANDLE inRead = nullptr, inWrite = nullptr;
    HANDLE outRead = nullptr, outWrite = nullptr;
    SECURITY_ATTRIBUTES sa = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};

    CreatePipe(&inRead, &inWrite, &sa, 0);
    CreatePipe(&outRead, &outWrite, &sa, 0);

    HRESULT hr = pCreatePseudoConsole(m_termSize, inRead, outWrite, 0, &m_conPtyHandle);
    if (FAILED(hr)) {
        CloseHandle(inRead); CloseHandle(inWrite);
        CloseHandle(outRead); CloseHandle(outWrite);
        emit errorOccurred("Failed to create pseudo console");
        return;
    }

    m_inputWriteSide = inWrite;
    m_inputReadSide  = inRead;
    m_outputReadSide = outRead;
    m_outputWriteSide = outWrite;
}

void TerminalProcess::closePseudoConsole()
{
    if (m_conPtyHandle)      { pClosePseudoConsole(m_conPtyHandle); m_conPtyHandle = nullptr; }
    if (m_outputReadSide)    { CloseHandle(m_outputReadSide);       m_outputReadSide = nullptr; }
    if (m_outputWriteSide)   { CloseHandle(m_outputWriteSide);      m_outputWriteSide = nullptr; }
    if (m_inputReadSide)     { CloseHandle(m_inputReadSide);        m_inputReadSide = nullptr; }
    if (m_inputWriteSide)    { CloseHandle(m_inputWriteSide);       m_inputWriteSide = nullptr; }
}

bool TerminalProcess::startConPty(const QString &command, const QStringList &args,
                                  const QString &workingDir,
                                  const QProcessEnvironment &env)
{
    setupPseudoConsole(m_termSize.X, m_termSize.Y);
    if (!m_conPtyHandle) return false;

    QString cmdLine = "\"" + QDir::toNativeSeparators(command) + "\"";
    for (const QString &a : args) cmdLine += " " + a;

    STARTUPINFOEXW siEx = {};
    siEx.StartupInfo.cb = sizeof(STARTUPINFOEXW);
    siEx.StartupInfo.hStdInput  = m_inputReadSide;
    siEx.StartupInfo.hStdOutput = m_outputWriteSide;
    siEx.StartupInfo.hStdError  = m_outputWriteSide;
    siEx.StartupInfo.dwFlags |= STARTF_USESTDHANDLES;

    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attrSize);
    siEx.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)HeapAlloc(GetProcessHeap(), 0, attrSize);
    if (!siEx.lpAttributeList || !InitializeProcThreadAttributeList(siEx.lpAttributeList, 1, 0, &attrSize)) {
        if (siEx.lpAttributeList) HeapFree(GetProcessHeap(), 0, siEx.lpAttributeList);
        closePseudoConsole(); return false;
    }
    if (!UpdateProcThreadAttribute(siEx.lpAttributeList, 0,
           PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, m_conPtyHandle, sizeof(HPCON), nullptr, nullptr)) {
        DeleteProcThreadAttributeList(siEx.lpAttributeList);
        HeapFree(GetProcessHeap(), 0, siEx.lpAttributeList);
        closePseudoConsole(); return false;
    }

    std::wstring wCmdLine = cmdLine.toStdWString();
    std::wstring wWorkingDir = QDir::toNativeSeparators(workingDir).toStdWString();
    std::vector<wchar_t> cmdBuf(wCmdLine.size() + 1);
    wcscpy_s(cmdBuf.data(), cmdBuf.size(), wCmdLine.c_str());

    BOOL ok = CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE,
                             EXTENDED_STARTUPINFO_PRESENT,
                             nullptr, wWorkingDir.c_str(),
                             (LPSTARTUPINFOW)&siEx.StartupInfo, &m_procInfo);

    DeleteProcThreadAttributeList(siEx.lpAttributeList);
    HeapFree(GetProcessHeap(), 0, siEx.lpAttributeList);

    if (!ok) {
        emit errorOccurred(QString("CreateProcess failed: %1").arg(GetLastError()));
        closePseudoConsole();
        return false;
    }

    // Start std::thread reader — clean, no Qt event loop
    HANDLE hRead = m_outputReadSide;
    m_readThread = std::thread([this, hRead]() {
        constexpr DWORD BUF = 4096;
        char buf[BUF];
        while (m_running) {
            DWORD n = 0;
            if (!ReadFile(hRead, buf, BUF - 1, &n, nullptr) || n == 0)
                break;
            QByteArray data(buf, static_cast<int>(n));
            // Thread-safe: post to main thread via QMetaObject
            QMetaObject::invokeMethod(this, [this, data]() {
                if (m_running) emit outputReady(data);
            }, Qt::QueuedConnection);
        }
    });

    return true;
}

#endif // Q_OS_WIN

// ── QProcess Fallback ─────────────────────────────────────────────

bool TerminalProcess::startQProcess(const QString &command, const QStringList &args,
                                    const QString &workingDir,
                                    const QProcessEnvironment &env)
{
    if (!m_fallbackProcess) {
        m_fallbackProcess = new QProcess(this);
        m_fallbackProcess->setProcessChannelMode(QProcess::SeparateChannels);

        connect(m_fallbackProcess, &QProcess::readyReadStandardOutput, this, [this]() {
            QByteArray d = m_fallbackProcess->readAllStandardOutput();
            if (!d.isEmpty()) emit outputReady(d);
        });
        connect(m_fallbackProcess, &QProcess::readyReadStandardError, this, [this]() {
            QByteArray d = m_fallbackProcess->readAllStandardError();
            if (!d.isEmpty()) emit outputReady(d);
        });
        connect(m_fallbackProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus) {
            m_running = false;
            m_exitCode = code;
            emit processFinished(code);
        });
        connect(m_fallbackProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
            Q_UNUSED(e);
            emit errorOccurred(m_fallbackProcess->errorString());
        });
    }

    m_fallbackProcess->setWorkingDirectory(workingDir);
    m_fallbackProcess->setProcessEnvironment(env);
    m_fallbackProcess->start(command, args);

    if (!m_fallbackProcess->waitForStarted(500)) {
        if (m_fallbackProcess->state() == QProcess::NotRunning) {
            emit errorOccurred("Failed to start: " + m_fallbackProcess->errorString());
            return false;
        }
    }

    m_running = true;
    return true;
}
