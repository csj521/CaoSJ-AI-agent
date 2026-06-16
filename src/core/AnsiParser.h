#pragma once

#include <QByteArray>
#include <QColor>
#include <QList>
#include <QObject>
#include <QString>
#include <QTextCharFormat>

/// Represents the current text rendering state for ANSI SGR
struct AnsiRenderState {
    QColor foreground = Qt::white;
    QColor background = Qt::black;
    QColor defaultBg  = Qt::black; // terminal default — don't emit bg if matches
    bool bold      = false;
    bool italic    = false;
    bool underline = false;
    bool dim       = false;
    bool inverse   = false;
    bool concealed = false;

    void reset();
    void resetToColors(const QColor &fg, const QColor &bg);
    QTextCharFormat toCharFormat(int defaultFontSize = 12) const;
};

/// ANSI control action types
enum class AnsiAction {
    None,
    CursorUp,
    CursorDown,
    CursorForward,
    CursorBack,
    CursorPosition,
    EraseDisplay,
    EraseLine,
    DeleteChars,
    ScrollUp,
    ScrollDown,
    SetTitle,
    Bell,
    CarriageReturn,
    CursorSave,
    CursorRestore,
    LineFeed,
    Tab,
};

/// A parsed chunk from the ANSI stream — either text to render or a control action
struct AnsiChunk {
    QString text;
    AnsiRenderState state;
    AnsiAction action = AnsiAction::None;
    QList<int> params; ///< numeric parameters for the action
};

/// ANSI / VT100 escape sequence parser
class AnsiParser : public QObject
{
    Q_OBJECT
public:
    explicit AnsiParser(QObject *parent = nullptr);

    /// Feed raw bytes from the terminal output stream
    void feed(const QByteArray &data);

    /// Feed a UTF-8 encoded byte array — converts to QString first,
    /// then processes. Use this for QProcess output to avoid
    /// splitting multi-byte Unicode sequences.
    void feedUtf8(const QByteArray &data);

    /// Set the default foreground/background colors (for ANSI reset / SGR 0)
    void setDefaultColors(const QColor &fg, const QColor &bg);

    /// Cached theme colors
    QColor m_themeFg;
    QColor m_themeBg;

    /// Drain all accumulated parsed chunks
    QList<AnsiChunk> flush();

signals:
    void chunksReady(const QList<AnsiChunk> &chunks);

private:
    enum State {
        StateNormal,
        StateEscape,      // saw ESC (0x1B)
        StateCSI,         // saw ESC [
        StateCsiQuestion, // saw ESC [ ?
        StateOSC,         // saw ESC ]
        StateOscString,   // accumulating OSC string content
    };

    void processNormalChar(char c);
    void processCsiFinal(char c);
    void processCsiQuestionFinal(char c);
    void processOscFinal();

    void emitText(const QString &text);
    void emitAction(AnsiAction action, const QList<int> &params = {});
    void applySgrCode(int code);

    /// Map 256-color index to QColor
    static QColor xterm256ToColor(int index);
    /// Map standard ANSI color code to QColor
    static QColor ansiToQColor(int ansiCode, bool bright);

    State m_state = StateNormal;
    AnsiRenderState m_renderState;
    QList<AnsiChunk> m_chunks;
    QByteArray m_oscString;
    QList<int> m_csiParams;
    int m_csiPrivateMarker = 0; // 0=none, '?'=private

    /// SGR color accumulators for true-color sequences
    enum { MaxSgrParams = 16 };
    int m_sgrParams[MaxSgrParams] = {};
    int m_sgrCount = 0;
};
