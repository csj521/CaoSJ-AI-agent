#pragma once

#include <QWidget>
#include <QUuid>

class TerminalProcess;
class AnsiParser;
class InputPanel;
class TerminalGrid;
class QPlainTextEdit;
class QTimer;
class QVBoxLayout;
struct AnsiChunk;

/// Terminal widget: QPlainTextEdit display + bottom input bar
class TerminalWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TerminalWidget(const QString &workingDir = QString(),
                            QWidget *parent = nullptr);
    ~TerminalWidget() override;

    void startSession(const QString &workingDir = QString());
    void stopSession();
    bool isRunning() const;

    QString sessionId() const { return m_sessionId; }
    QString workingDir() const { return m_workingDir; }

    void clearTerminal();
    void scheduleRender();
    void applyThemeColors(const QColor &bg, const QColor &fg,
                          const QColor &selection);
    void setAutoConfirm(bool enabled) { m_autoConfirm = enabled; }
    bool autoConfirm() const { return m_autoConfirm; }

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

signals:
    void processStarted();
    void processFinished(int exitCode);
    void sessionTitleChanged(const QString &title);

private slots:
    void onProcessOutput(const QByteArray &data);
    void onProcessFinished(int exitCode);
    void onUserInput(const QString &text);
    void onInterrupt();
    void onAttachFile();
    void onAddContext();
    void onSlashAction();

private:
    void setupUi();
    void processChunks(const QList<AnsiChunk> &chunks);
    void checkAutoConfirm();

    TerminalProcess  *m_process   = nullptr;
    AnsiParser       *m_ansiParser = nullptr;
    InputPanel       *m_inputPanel = nullptr;
    TerminalGrid     *m_grid        = nullptr;
    QPlainTextEdit   *m_display     = nullptr;
    QTimer           *m_renderTimer = nullptr;
    QVBoxLayout      *m_layout      = nullptr;

    QString m_sessionId;
    QString m_workingDir;
    QFont   m_monoFont;

    QColor m_termBg = QColor("#FEFCF8");
    QColor m_termFg = QColor("#3D3226");
    bool m_firstOutput = true;
    bool m_dirty = false;
    bool m_autoConfirm = false;
};
