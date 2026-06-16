#include "AnsiParser.h"

#include <QFont>

// ── AnsiRenderState ──────────────────────────────────────────────

void AnsiRenderState::reset()
{
    foreground = QColor("#1C1C1E");
    background = QColor("#FFFFFF");
    defaultBg  = QColor("#FFFFFF");
    bold = italic = underline = dim = inverse = concealed = false;
}

void AnsiRenderState::resetToColors(const QColor &fg, const QColor &bg)
{
    foreground = fg;
    background = bg;
    defaultBg  = bg;
    bold = italic = underline = dim = inverse = concealed = false;
}

QTextCharFormat AnsiRenderState::toCharFormat(int defaultFontSize) const
{
    QTextCharFormat fmt;
    QColor fg = foreground;
    QColor bg = background;

    if (inverse) std::swap(fg, bg);
    if (concealed) fg = bg;

    fmt.setForeground(fg);
    // Only set background if it differs from terminal default —
    // avoids white blocks behind characters in dark themes
    if (bg != defaultBg && bg.alpha() > 0)
        fmt.setBackground(bg);

    QFont font("Cascadia Code", defaultFontSize);
    font.setStyleHint(QFont::Monospace);
    font.setBold(bold);
    font.setItalic(italic);
    font.setUnderline(underline);
    fmt.setFont(font);

    return fmt;
}

// ── AnsiParser ───────────────────────────────────────────────────

AnsiParser::AnsiParser(QObject *parent)
    : QObject(parent)
{
    m_renderState.resetToColors(QColor("#1C1C1E"), QColor("#FFFFFF"));
}

void AnsiParser::feed(const QByteArray &data)
{
    for (char c : data)
        processNormalChar(c);
}

void AnsiParser::feedUtf8(const QByteArray &data)
{
    // Mixed-mode processing: the byte stream contains both
    //   (a) ANSI escape sequences (all ASCII bytes, starting with 0x1B)
    //   (b) UTF-8 encoded display text
    // We accumulate UTF-8 text bytes until we hit an ESC, then flush
    // the text as properly decoded Unicode before processing the ANSI sequence.

    QByteArray textBuf;
    int i = 0;

    while (i < data.size()) {
        unsigned char c = static_cast<unsigned char>(data[i]);

        if (c == 0x1B && m_state == StateNormal) {
            // Flush accumulated text as UTF-8 before the ANSI sequence
            if (!textBuf.isEmpty()) {
                QString decoded = QString::fromUtf8(textBuf);
                for (const QChar &qch : decoded) {
                    AnsiChunk chunk;
                    chunk.text = QString(qch);
                    chunk.state = m_renderState;
                    m_chunks.append(chunk);
                }
                textBuf.clear();
            }
            // Process the ESC byte through the state machine
            processNormalChar(static_cast<char>(c));
            ++i;
        } else if (m_state == StateNormal && c >= 0x20) {
            // Printable byte — could be ASCII or part of UTF-8; accumulate
            textBuf.append(static_cast<char>(c));
            ++i;
        } else if (m_state != StateNormal) {
            // Inside an ANSI sequence — process byte-by-byte
            processNormalChar(static_cast<char>(c));
            ++i;
        } else {
            // Control character (CR, LF, TAB, BEL etc.) while in Normal state
            // Flush text first, then process control char
            if (!textBuf.isEmpty()) {
                QString decoded = QString::fromUtf8(textBuf);
                for (const QChar &qch : decoded) {
                    AnsiChunk chunk;
                    chunk.text = QString(qch);
                    chunk.state = m_renderState;
                    m_chunks.append(chunk);
                }
                textBuf.clear();
            }
            processNormalChar(static_cast<char>(c));
            ++i;
        }
    }

    // Flush any remaining text
    if (!textBuf.isEmpty()) {
        QString decoded = QString::fromUtf8(textBuf);
        for (const QChar &qch : decoded) {
            AnsiChunk chunk;
            chunk.text = QString(qch);
            chunk.state = m_renderState;
            m_chunks.append(chunk);
        }
    }
}

void AnsiParser::setDefaultColors(const QColor &fg, const QColor &bg)
{
    m_themeFg = fg;
    m_themeBg = bg;
    m_renderState.foreground = fg;
    m_renderState.background = bg;
    m_renderState.defaultBg  = bg;
}

QList<AnsiChunk> AnsiParser::flush()
{
    QList<AnsiChunk> result;
    result.swap(m_chunks);
    return result;
}

// ── State Machine ─────────────────────────────────────────────────

void AnsiParser::processNormalChar(char c)
{
    switch (m_state) {
    case StateNormal:
        if (c == '\x1B') {
            m_state = StateEscape;
        } else if (c == '\r') {
            emitAction(AnsiAction::CarriageReturn);
        } else if (c == '\n') {
            emitAction(AnsiAction::LineFeed);
        } else if (c == '\t') {
            emitAction(AnsiAction::Tab);
        } else if (c == '\a') {
            emitAction(AnsiAction::Bell);
        } else if (static_cast<unsigned char>(c) >= 0x20 || c == '\b') {
            // printable or backspace
            AnsiChunk chunk;
            chunk.text = QString(QChar::fromLatin1(c));
            chunk.state = m_renderState;
            chunk.action = (c == '\b') ? AnsiAction::CursorBack : AnsiAction::None;
            m_chunks.append(chunk);
        }
        break;

    case StateEscape:
        if (c == '[') {
            m_state = StateCSI;
            m_csiParams.clear();
            m_csiPrivateMarker = 0;
        } else if (c == ']') {
            m_state = StateOSC;
            m_oscString.clear();
        } else if (c == '7') {
            emitAction(AnsiAction::CursorSave);
            m_state = StateNormal;
        } else if (c == '8') {
            emitAction(AnsiAction::CursorRestore);
            m_state = StateNormal;
        } else if (c == 'c') {
            // Reset to initial state
            m_renderState.reset();
            m_state = StateNormal;
        } else if (c == 'D') {
            emitAction(AnsiAction::ScrollUp);
            m_state = StateNormal;
        } else if (c == 'M') {
            emitAction(AnsiAction::ScrollDown);
            m_state = StateNormal;
        } else {
            m_state = StateNormal; // unknown — ignore
        }
        break;

    case StateCSI:
        if (c == '?' || c == '>') {
            m_state = StateCsiQuestion;
            m_csiPrivateMarker = c;
        } else if (c >= '0' && c <= '9') {
            int val = c - '0';
            if (m_csiParams.isEmpty())
                m_csiParams.append(val);
            else
                m_csiParams.last() = m_csiParams.last() * 10 + val;
        } else if (c == ';') {
            m_csiParams.append(0);
        } else if (c == ' ') {
            // Space is a valid separator in ANSI CSI — skip it
        } else {
            processCsiFinal(c);
            m_state = StateNormal;
        }
        break;

    case StateCsiQuestion:
        if (c >= '0' && c <= '9') {
            int val = c - '0';
            if (m_csiParams.isEmpty())
                m_csiParams.append(val);
            else
                m_csiParams.last() = m_csiParams.last() * 10 + val;
        } else if (c == ';') {
            m_csiParams.append(0);
        } else if (c == ' ') {
            // Space sep — skip
        } else {
            processCsiQuestionFinal(c);
            m_state = StateNormal;
        }
        break;

    case StateOSC:
        if (c == '\x07') {
            // BEL terminates OSC
            processOscFinal();
            m_state = StateNormal;
        } else if (c == '\x1B') {
            // ST (ESC \) terminates; need to look for backslash
            // Simplified: just treat ESC in OSC as start of ST
            m_state = StateEscape; // go back, will catch `\` next
        } else {
            m_oscString.append(c);
        }
        break;

    case StateOscString:
        // Accumulating after seeing ESC inside OSC
        if (c == '\\') {
            processOscFinal();
            m_state = StateNormal;
        } else {
            m_oscString.append(c);
            m_state = StateOSC;
        }
        break;
    }
}

void AnsiParser::processCsiFinal(char c)
{
    switch (c) {
    case 'A': emitAction(AnsiAction::CursorUp,    m_csiParams); break;
    case 'B': emitAction(AnsiAction::CursorDown,  m_csiParams); break;
    case 'C': emitAction(AnsiAction::CursorForward, m_csiParams); break;
    case 'D': emitAction(AnsiAction::CursorBack,  m_csiParams); break;
    case 'H':
    case 'f': emitAction(AnsiAction::CursorPosition, m_csiParams); break;
    case 'J': emitAction(AnsiAction::EraseDisplay, m_csiParams); break;
    case 'K': emitAction(AnsiAction::EraseLine,   m_csiParams); break;
    case 'P': emitAction(AnsiAction::DeleteChars, m_csiParams); break;
    case 'm':
        if (m_csiParams.isEmpty())
            applySgrCode(0); // empty = reset
        else
            for (int code : m_csiParams)
                applySgrCode(code);
        break;
    case 's':
        // Save cursor position — no-op for now
        break;
    case 'u':
        // Restore cursor position — no-op
        break;
    default:
        break; // unknown CSI — ignore
    }
}

void AnsiParser::processCsiQuestionFinal(char c)
{
    // Private modes — most are not needed for Claude Code output
    // Just consume and ignore
    Q_UNUSED(c);
}

void AnsiParser::processOscFinal()
{
    // OSC sequences: ESC ] <code> ; <string> BEL (or ST)
    // OSC 0 / 1 / 2: set window/icon title
    QString str = QString::fromUtf8(m_oscString);
    int semi = str.indexOf(';');
    if (semi >= 0) {
        int code = str.left(semi).toInt();
        if (code == 0 || code == 1 || code == 2) {
            QString title = str.mid(semi + 1);
            emitAction(AnsiAction::SetTitle, {code, 0});
            // Store title in chunk text
            if (!m_chunks.isEmpty())
                m_chunks.last().text = title;
        }
    }
    m_oscString.clear();
}

// ── SGR ───────────────────────────────────────────────────────────

void AnsiParser::applySgrCode(int code)
{
    // Track true-color parameters across calls
    if (m_sgrCount > 0 && code >= 0 && code <= 255) {
        m_sgrParams[m_sgrCount++] = code;
        // Check if we have enough for a full sequence
        if (m_sgrParams[0] == 38 && m_sgrParams[1] == 5 && m_sgrCount >= 3) {
            m_renderState.foreground = xterm256ToColor(m_sgrParams[2]);
            m_sgrCount = 0;
            return;
        }
        if (m_sgrParams[0] == 48 && m_sgrParams[1] == 5 && m_sgrCount >= 3) {
            QColor c = xterm256ToColor(m_sgrParams[2]);
            if (c.lightness() < 20) c = m_themeBg;
            m_renderState.background = c;
            m_sgrCount = 0;
            return;
        }
        if (m_sgrParams[0] == 38 && m_sgrParams[1] == 2 && m_sgrCount >= 5) {
            m_renderState.foreground = QColor(m_sgrParams[2], m_sgrParams[3], m_sgrParams[4]);
            m_sgrCount = 0;
            return;
        }
        if (m_sgrParams[0] == 48 && m_sgrParams[1] == 2 && m_sgrCount >= 5) {
            QColor c(m_sgrParams[2], m_sgrParams[3], m_sgrParams[4]);
            if (c.lightness() < 20) c = m_themeBg;
            m_renderState.background = c;
            m_sgrCount = 0;
            return;
        }
        if (m_sgrCount >= MaxSgrParams) m_sgrCount = 0; // overflow guard
        return;
    }
    m_sgrCount = 0;

    switch (code) {
    case 0:  {
        m_renderState.reset();
        m_renderState.foreground = m_themeFg;
        m_renderState.background = m_themeBg;
        m_renderState.defaultBg  = m_themeBg;
        break;
    }
    case 1:  m_renderState.bold = true; break;
    case 2:  m_renderState.dim = true; break;
    case 3:  m_renderState.italic = true; break;
    case 4:  m_renderState.underline = true; break;
    case 7:  m_renderState.inverse = true; break;
    case 8:  m_renderState.concealed = true; break;
    case 22: m_renderState.bold = m_renderState.dim = false; break;
    case 23: m_renderState.italic = false; break;
    case 24: m_renderState.underline = false; break;
    case 27: m_renderState.inverse = false; break;
    case 28: m_renderState.concealed = false; break;

    // Standard foreground colors
    case 30: case 31: case 32: case 33:
    case 34: case 35: case 36: case 37:
        m_renderState.foreground = ansiToQColor(code - 30, false);
        break;
    case 38:
        // Start of extended foreground: 38;5;N or 38;2;R;G;B
        m_sgrParams[0] = 38;
        m_sgrCount = 1;
        break;
    case 39:
        m_renderState.foreground = Qt::white;
        break;

    // Standard background colors
    case 40: case 41: case 42: case 43:
    case 44: case 45: case 46: case 47:
        {
            QColor c = ansiToQColor(code - 40, false);
            // Map "pure black" background to theme background
            if (c == QColor(0, 0, 0))
                c = m_themeBg;
            m_renderState.background = c;
        }
        break;
    case 48:
        // Start of extended background: 48;5;N or 48;2;R;G;B
        m_sgrParams[0] = 48;
        m_sgrCount = 1;
        break;
    case 49:
        m_renderState.background = Qt::black;
        break;

    // Bright foreground colors
    case 90: case 91: case 92: case 93:
    case 94: case 95: case 96: case 97:
        m_renderState.foreground = ansiToQColor(code - 90, true);
        break;

    // Bright background colors
    case 100: case 101: case 102: case 103:
    case 104: case 105: case 106: case 107:
        {
            QColor c = ansiToQColor(code - 100, true);
            // Map bright-black (gray) to theme background on light themes
            if (c.lightness() < 60 && m_themeBg.lightness() > 128)
                c = m_themeBg;
            m_renderState.background = c;
        }
        break;

    default:
        break; // unknown — ignore
    }
}

// ── Helpers ───────────────────────────────────────────────────────

void AnsiParser::emitText(const QString &text)
{
    AnsiChunk chunk;
    chunk.text = text;
    chunk.state = m_renderState;
    m_chunks.append(chunk);
}

void AnsiParser::emitAction(AnsiAction action, const QList<int> &params)
{
    AnsiChunk chunk;
    chunk.action = action;
    if (!params.isEmpty()) chunk.params = params;
    chunk.state = m_renderState;
    m_chunks.append(chunk);
}

QColor AnsiParser::xterm256ToColor(int index)
{
    if (index < 16) {
        return ansiToQColor(index, index > 7);
    }
    if (index < 232) {
        // 6×6×6 color cube
        int i = index - 16;
        int r = (i / 36) * 51;
        int g = ((i / 6) % 6) * 51;
        int b = (i % 6) * 51;
        return QColor(r, g, b);
    }
    // Grayscale 232-255
    int gray = (index - 232) * 10 + 8;
    return QColor(gray, gray, gray);
}

QColor AnsiParser::ansiToQColor(int ansiCode, bool bright)
{
    static const QColor dark[] = {
        QColor(0, 0, 0),       // 0 Black
        QColor(194, 54, 33),   // 1 Red
        QColor(37, 188, 36),   // 2 Green
        QColor(173, 173, 39),  // 3 Yellow
        QColor(73, 46, 225),   // 4 Blue
        QColor(211, 56, 211),  // 5 Magenta
        QColor(51, 187, 200),  // 6 Cyan
        QColor(203, 204, 205), // 7 White
    };
    static const QColor brightColors[] = {
        QColor(129, 131, 131), // 0 Bright Black (Gray)
        QColor(252, 57, 31),   // 1 Bright Red
        QColor(49, 231, 34),   // 2 Bright Green
        QColor(234, 236, 35),  // 3 Bright Yellow
        QColor(88, 51, 255),   // 4 Bright Blue
        QColor(249, 53, 248),  // 5 Bright Magenta
        QColor(20, 240, 240),  // 6 Bright Cyan
        QColor(242, 242, 242), // 7 Bright White
    };

    if (ansiCode < 0 || ansiCode > 7)
        return Qt::white;
    return bright ? brightColors[ansiCode] : dark[ansiCode];
}
