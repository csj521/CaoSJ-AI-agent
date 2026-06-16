#include "TerminalWidget.h"
#include "InputPanel.h"
#include "core/AnsiParser.h"
#include "core/PlatformUtils.h"
#include "core/TerminalProcess.h"

#include <QApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QListWidget>
#include <QFile>
#include <QFileDialog>
#include <QFontMetrics>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QProcessEnvironment>
#include <QScrollBar>
#include <QSet>
#include <QSettings>
#include <QTextBlock>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>

// ── Cell & Grid ───────────────────────────────────────────────────

struct Cell {
    QChar ch = ' ';
    QTextCharFormat fmt;
};

class TerminalGrid
{
public:
    TerminalGrid(int cols = 120, int rows = 80)
        : m_cols(cols), m_rows(rows) { resizeGrid(); }

    /// Adjust visible columns without shrinking content rows
    void resizeCols(int newCols) {
        if (newCols == m_cols) return;
        QVector<QVector<Cell>> old = m_grid;
        int oldCols = m_cols;
        m_cols = newCols;
        for (auto &row : m_grid) row.resize(m_cols);
        // Copy old content column-wise
        for (int r = 0; r < qMin((int)old.size(), m_rows); ++r)
            for (int c = 0; c < qMin(oldCols, newCols); ++c)
                if (c < (int)old[r].size())
                    m_grid[r][c] = old[r][c];
        m_cursorCol = qMin(m_cursorCol, newCols - 1);
    }

    int totalRows() const { return m_rows; }

    int cols() const { return m_cols; }
    int rows() const { return m_rows; }

    void clear() {
        m_cursorRow = m_cursorCol = 0;
        for (auto &row : m_grid)
            for (auto &cell : row) cell = Cell();
    }

    void putChar(QChar ch, const QTextCharFormat &fmt) {
        if (ch == '\n')      { m_cursorRow++; m_cursorCol = 0; growIfNeeded(); return; }
        if (ch == '\r')      { m_cursorCol = 0; return; }
        if (ch == '\t')      { int n = 4 - (m_cursorCol % 4); for (int i=0;i<n;++i) putChar(' ',fmt); return; }
        if (m_cursorRow >= m_rows) growRows();
        if (m_cursorCol >= m_cols) { m_cursorRow++; m_cursorCol = 0; growIfNeeded(); }
        if (m_cursorRow < m_rows && m_cursorCol < m_cols) {
            Cell &c = m_grid[m_cursorRow][m_cursorCol];
            c.ch = ch; c.fmt = fmt;
        }
        m_cursorCol++;
    }

    void moveCursor(int row, int col) { m_cursorRow = qBound(0,row,m_rows-1); m_cursorCol = qBound(0,col,m_cols-1); }
    void cursorUp(int n=1)    { m_cursorRow = qMax(0, m_cursorRow - n); }
    void cursorDown(int n=1)  { m_cursorRow = qMin(m_rows-1, m_cursorRow + n); }
    void cursorBack(int n=1)  { m_cursorCol = qMax(0, m_cursorCol - n); }
    void cursorForward(int n=1){ m_cursorCol = qMin(m_cols-1, m_cursorCol + n); }
    void saveCursor()    { m_savedRow = m_cursorRow; m_savedCol = m_cursorCol; }
    void restoreCursor() { m_cursorRow = qBound(0, m_savedRow, m_rows-1);
                           m_cursorCol = qBound(0, m_savedCol, m_cols-1); }

    void eraseLine(int mode) {
        growIfNeeded();
        if (m_cursorRow >= m_rows) return;
        int s = 0, e = m_cols;
        if (mode == 0) s = m_cursorCol; else if (mode == 1) e = m_cursorCol + 1;
        for (int c = s; c < e && c < m_cols; ++c) m_grid[m_cursorRow][c] = Cell();
    }

    void eraseDisplay(int mode) {
        if (mode == 2) { clear(); return; }
        int sr = (mode == 0) ? m_cursorRow : 0, sc = (mode == 0) ? m_cursorCol : 0;
        for (int r = sr; r < m_rows; ++r)
            for (int c = (r==sr) ? sc : 0; c < m_cols; ++c) m_grid[r][c] = Cell();
    }

    void deleteChars(int n) {
        growIfNeeded();
        if (m_cursorRow >= m_rows) return;
        int col = m_cursorCol;
        for (int c = col; c + n < m_cols; ++c) m_grid[m_cursorRow][c] = m_grid[m_cursorRow][c+n];
        for (int c = qMax(0,m_cols-n); c < m_cols; ++c) m_grid[m_cursorRow][c] = Cell();
    }

    void render(QPlainTextEdit *edit, bool forceScroll = false) {
        int lastRow = -1;
        for (int r = m_rows-1; r >= 0; --r) {
            for (int c = 0; c < m_cols; ++c)
                if (m_grid[r][c].ch != ' ') { lastRow = r; break; }
            if (lastRow >= 0) break;
        }
        if (lastRow < 0) lastRow = 0;

        // Auto-scroll only when user is at bottom; stops when they scroll up
        QScrollBar *sb = edit->verticalScrollBar();
        bool atBottom = sb ? (sb->value() >= sb->maximum() - 50) : true;
        bool shouldScroll = forceScroll || atBottom;

        edit->setUpdatesEnabled(false);
        edit->document()->clear();
        QTextCursor cursor = edit->textCursor();
        cursor.movePosition(QTextCursor::Start);

        for (int r = 0; r <= lastRow; ++r) {
            int ec = m_cols - 1;
            while (ec >= 0 && m_grid[r][ec].ch == ' ') --ec;
            if (ec >= 0) {
                for (int c = 0; c <= ec; ++c)
                    cursor.insertText(QString(m_grid[r][c].ch), m_grid[r][c].fmt);
            }
            if (r < lastRow) cursor.insertBlock();
        }

        edit->setUpdatesEnabled(true);

        if (shouldScroll && sb) sb->setValue(sb->maximum());
    }

    void setDefaultFormat(const QTextCharFormat &fmt) { m_defaultFmt = fmt; }

    /// Check if a char is a Unicode block element (U+2580-U+259F)
    static bool isBlockChar(QChar ch) {
        ushort u = ch.unicode();
        return u >= 0x2580 && u <= 0x259F;
    }

    /// Update cells whose foreground/background match old theme colors
    void recolor(const QColor &oldFg, const QColor &oldBg,
                 const QColor &newFg, const QColor &newBg) {
        auto isDefaultBg = [&](const QColor &c) -> bool {
            if (!c.isValid() || c.alpha() == 0) return true;
            if (c == oldBg) return true;
            if (c == QColor(Qt::black)) return true;
            if (c.lightness() < 20) return true;
            return false;
        };

        bool isLightTheme = newBg.lightness() > 128;

        for (auto &row : m_grid)
            for (auto &cell : row) {
                QColor fg = cell.fmt.foreground().color();
                QColor bg = cell.fmt.background().color();

                // Foreground recolor
                bool fgIsDefault = (fg == oldFg || fg == QColor(Qt::black) ||
                                    (fg.lightness() < 20 && !isLightTheme));
                // Block chars on light themes: force to a visible dark tone
                bool blockOnLight = isBlockChar(cell.ch) && isLightTheme &&
                                    fg.lightness() < 60;
                if (fgIsDefault || blockOnLight)
                    cell.fmt.setForeground(newFg);

                // Background recolor
                if (isDefaultBg(bg))
                    cell.fmt.setBackground(newBg);
                // Block chars with inverted bg on light themes
                if (blockOnLight && !isDefaultBg(bg) && bg.lightness() < 60)
                    cell.fmt.setBackground(newBg);
            }
    }

private:
    void resizeGrid() { m_grid.resize(m_rows); for (auto &r : m_grid) r.resize(m_cols); }
    void growRows(int n=20) { int old=m_rows; m_rows+=n; resizeGrid(); }
    void growIfNeeded() { if (m_cursorRow >= m_rows) growRows(); }

    QVector<QVector<Cell>> m_grid;
    int m_cols, m_rows;
    int m_cursorRow = 0, m_cursorCol = 0;
    int m_savedRow = 0, m_savedCol = 0;
    QTextCharFormat m_defaultFmt;
};

// ─────────────────────────────────────────────────────────────────

TerminalWidget::TerminalWidget(const QString &workingDir, QWidget *parent)
    : QWidget(parent)
    , m_sessionId(QUuid::createUuid().toString(QUuid::WithoutBraces))
    , m_workingDir(workingDir.isEmpty() ? PlatformUtils::defaultWorkingDir() : workingDir)
{
    m_grid = new TerminalGrid(140, 80);
    setupUi();

    m_process = new TerminalProcess(this);
    m_ansiParser = new AnsiParser(this);

    connect(m_process, &TerminalProcess::outputReady,
            this, &TerminalWidget::onProcessOutput);
    connect(m_process, &TerminalProcess::processFinished,
            this, &TerminalWidget::onProcessFinished);
    connect(m_process, &TerminalProcess::errorOccurred,
            this, [this](const QString &msg) {
        m_grid->putChar('\n', QTextCharFormat());
        for (const QChar &c : QString("[错误] " + msg + "\n"))
            m_grid->putChar(c, QTextCharFormat());
        scheduleRender();
    });

    connect(m_inputPanel, &InputPanel::inputSubmitted,
            this, &TerminalWidget::onUserInput);
    connect(m_inputPanel, &InputPanel::interruptRequested,
            this, &TerminalWidget::onInterrupt);
    connect(m_inputPanel, &InputPanel::attachFileClicked,
            this, &TerminalWidget::onAttachFile);
    connect(m_inputPanel, &InputPanel::contextClicked,
            this, &TerminalWidget::onAddContext);
    connect(m_inputPanel, &InputPanel::slashClicked,
            this, &TerminalWidget::onSlashAction);

    // Repeating render timer at 60fps — grid updated in memory,
    // display refreshed on every tick for real-time thinking feedback
    m_renderTimer = new QTimer(this);
    m_renderTimer->setInterval(33); // 30fps — smoother UX during thinking
    connect(m_renderTimer, &QTimer::timeout, this, [this]() {
        if (m_dirty && m_grid && m_display) {
            m_dirty = false;
            m_grid->recolor(QColor(), QColor(Qt::black), m_termFg, m_termBg);
            m_grid->recolor(QColor(), QColor(0,0,0),    m_termFg, m_termBg);
            m_grid->render(m_display);
            // Auto-confirm: scan for prompts and auto-respond
            if (m_autoConfirm && m_process && m_process->isRunning())
                checkAutoConfirm();
        }
    });
    m_renderTimer->start();

    m_grid->render(m_display);
}

TerminalWidget::~TerminalWidget()
{
    stopSession();
    delete m_grid;
}

void TerminalWidget::scheduleRender()
{
    m_dirty = true;
}

void TerminalWidget::checkAutoConfirm()
{
    // Only auto-respond if we haven't sent anything recently (debounce 2s)
    static qint64 lastAutoSend = 0;
    if (QDateTime::currentMSecsSinceEpoch() - lastAutoSend < 2000)
        return;

    // Scan the LAST 10 rendered lines only — prompts are always at the bottom
    QTextBlock block = m_display->document()->lastBlock();
    for (int i = 0; i < 10 && block.isValid(); ++i, block = block.previous()) {
        QString line = block.text().trimmed();

        // Exact prompt patterns only (not code lines with "1.")
        if (line.startsWith("> 1.") || line == "1. Yes" ||
            line.startsWith("1. Yes,") || line.contains("Yes, I trust")) {
            m_process->writeInput("1\r\n");
            lastAutoSend = QDateTime::currentMSecsSinceEpoch();
            return;
        }
        if (line == "> 1. Yes, I trust this folder" ||
            line.contains("Enter to confirm", Qt::CaseInsensitive)) {
            m_process->writeInput("\r\n");
            lastAutoSend = QDateTime::currentMSecsSinceEpoch();
            return;
        }
    }
}

void TerminalWidget::setupUi()
{
    m_monoFont = QFont("Cascadia Code", 13);
    m_monoFont.setStyleHint(QFont::Monospace);
    QFontInfo fi(m_monoFont);
    if (!fi.fixedPitch()) {
        m_monoFont = QFont("Consolas", 13);
        m_monoFont.setStyleHint(QFont::Monospace);
    }

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);

    // ── Terminal display area ──
    m_display = new QPlainTextEdit();
    m_display->setReadOnly(true);
    m_display->setUndoRedoEnabled(false);
    m_display->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_display->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_display->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_display->setCursorWidth(0);
    m_display->setFrameShape(QFrame::NoFrame);
    m_display->setFont(m_monoFont);
    m_display->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // ── VS Code-style input panel at bottom ──
    m_inputPanel = new InputPanel();
    m_inputPanel->setVisible(false);

    m_display->viewport()->installEventFilter(this);
    m_display->viewport()->setMouseTracking(true);

    m_layout->addWidget(m_display, 4);   // takes most space
    m_layout->addWidget(m_inputPanel, 0); // prefer sizeHint, still resizes
}

void TerminalWidget::startSession(const QString &workingDir)
{
    QString wd = workingDir.isEmpty() ? m_workingDir : workingDir;
    if (!wd.isEmpty()) m_workingDir = wd;

    // Recalculate grid size from actual viewport dimensions before starting
    if (m_display && m_grid) {
        QFontMetrics fm(m_monoFont);
        int cellW = qMax(1, fm.horizontalAdvance('W'));
        int cellH = qMax(1, fm.height());
        int cols = qMax(80, m_display->viewport()->width() / cellW);
        int rows = qMax(40, m_display->viewport()->height() / cellH);
        m_grid->resizeCols(cols);
    }

    m_grid->clear();
    m_firstOutput = true;
    m_grid->render(m_display);

    QString claudeBin = PlatformUtils::findClaudeCodeBinary();
    if (claudeBin.isEmpty()) {
        for (const QChar &c : QString("\n[错误] 未找到 Claude Code。请先下载安装。\n"))
            m_grid->putChar(c, QTextCharFormat());
        m_grid->render(m_display);
        return;
    }

    QTextCharFormat infoFmt;
    infoFmt.setForeground(QColor("#8C8273"));
    for (const QChar &c : QString("启动 Claude Code...\n\n"))
        m_grid->putChar(c, infoFmt);
    m_grid->render(m_display);

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QFile sf(PlatformUtils::claudeCodeSettingsPath());
    if (sf.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(sf.readAll());
        sf.close();
        if (doc.isObject() && doc.object().contains("env")) {
            QJsonObject envObj = doc.object()["env"].toObject();
            for (auto it = envObj.begin(); it != envObj.end(); ++it)
                env.insert(it.key(), it.value().toString());
        }
    }

    bool ok = m_process->start(claudeBin, {},
                               m_workingDir, env);
    if (ok) {
        // Auto-answer the trust prompt — send "1" + Enter after a short delay
        QTimer::singleShot(800, this, [this]() {
            if (m_process && m_process->isRunning())
                m_process->writeInput("1\r\n");
        });
        m_inputPanel->setVisible(true);
        m_inputPanel->setFocus();
        emit processStarted();
    } else {
        for (const QChar &c : QString("[错误] 无法启动 Claude Code 进程\n"))
            m_grid->putChar(c, QTextCharFormat());
        m_grid->render(m_display);
    }
}

void TerminalWidget::stopSession()
{
    m_process->stop();
    m_inputPanel->setVisible(false);
}

bool TerminalWidget::isRunning() const { return m_process->isRunning(); }

void TerminalWidget::clearTerminal()
{
    m_grid->clear();
    m_firstOutput = true;
    m_grid->render(m_display);
}

void TerminalWidget::applyThemeColors(const QColor &bg, const QColor &fg,
                                      const QColor &selection)
{
    QColor oldBg = m_termBg;
    QColor oldFg = m_termFg;

    m_termBg = bg;
    m_termFg = fg;
    m_ansiParser->setDefaultColors(fg, bg);

    QTextCharFormat defFmt;
    defFmt.setForeground(fg);
    m_grid->setDefaultFormat(defFmt);

    // Update grid cells that use old theme colors
    m_grid->recolor(oldFg, oldBg, fg, bg);

    // Update input panel to match theme
    QColor accent = bg.lightness() < 128 ? QColor("#0A84FF") : QColor("#E8853B");
    m_inputPanel->applyThemeColors(bg, fg, accent);

    m_display->setStyleSheet(QString(
        "QPlainTextEdit {"
        "  background-color: %1;"
        "  color: %2;"
        "  border: none;"
        "  border-radius: 12px;"
        "  padding: 16px;"
        "  selection-background-color: %3;"
        "}"
    ).arg(bg.name(), fg.name(), selection.name()));

    m_grid->render(m_display);
}

// ── Output ────────────────────────────────────────────────────────

void TerminalWidget::onProcessOutput(const QByteArray &data)
{
    m_ansiParser->feedUtf8(data);
    QList<AnsiChunk> chunks = m_ansiParser->flush();
    if (!chunks.isEmpty()) {
        processChunks(chunks);
        scheduleRender();
    }
}

void TerminalWidget::onProcessFinished(int exitCode)
{
    m_inputPanel->setVisible(false);
    QTextCharFormat fmt;
    fmt.setForeground(QColor("#8C8273"));
    QString msg = (exitCode == 0)
        ? QString("\n[会话结束，退出码 %1]\n").arg(exitCode)
        : QString("\n[会话异常退出，退出码 %1]\n").arg(exitCode);
    for (const QChar &c : msg)
        m_grid->putChar(c, fmt);
    m_grid->render(m_display);
    emit processFinished(exitCode);
}

void TerminalWidget::onUserInput(const QString &text)
{
    if (!m_process->isRunning()) return;
    m_process->writeInput(text.toUtf8() + "\r\n");
}

void TerminalWidget::onInterrupt()
{
    if (m_process->isRunning())
        m_process->writeInput("\x03");
}

void TerminalWidget::onAttachFile()
{
    QStringList files = QFileDialog::getOpenFileNames(
        this, "选择文件添加到对话", QString(),
        "所有文件 (*.*);;图片 (*.png *.jpg *.jpeg *.gif *.bmp);;代码 (*.cpp *.h *.py *.js *.ts)");
    if (files.isEmpty()) return;

    for (const QString &f : files) {
        QString msg = QString("@%1 ").arg(QDir::toNativeSeparators(f));
        m_process->writeInput(msg.toUtf8());
    }
}

void TerminalWidget::onAddContext()
{
    // @ button — add context: file/folder or current working directory
    QMenu menu(this);
    QAction *addFile   = menu.addAction("📄 引用文件...");
    QAction *addFolder = menu.addAction("📁 引用文件夹...");
    QAction *addCwd    = menu.addAction(QString("📂 当前目录: %1").arg(m_workingDir));

    QAction *chosen = menu.exec(QCursor::pos());
    if (!chosen) return;

    if (chosen == addFile) {
        onAttachFile();
    } else if (chosen == addFolder) {
        QString dir = QFileDialog::getExistingDirectory(this, "选择上下文文件夹");
        if (!dir.isEmpty())
            m_process->writeInput(QString("@%1 ").arg(QDir::toNativeSeparators(dir)).toUtf8());
    } else if (chosen == addCwd) {
        m_process->writeInput(QString("@%1 ").arg(QDir::toNativeSeparators(m_workingDir)).toUtf8());
    }
}

void TerminalWidget::onSlashAction()
{
    struct Cmd { QString name; QString desc; };
    const QList<Cmd> cmds = {
        {"/init",         "创建 CLAUDE.md 项目配置文件"},
        {"/clear",        "清空当前对话历史"},
        {"/compact",      "压缩上下文以节省 token"},
        {"/context",      "查看当前上下文使用情况"},
        {"/cost",         "查看 API 费用统计"},
        {"/rename",       "重命名当前会话"},
        {"/color",        "设置会话标签颜色"},
        {"/resume",       "恢复之前的会话"},
        {"/model",        "切换 AI 模型"},
        {"/effort",       "调整推理努力程度 (low/medium/high/xhigh)"},
        {"/think",        "切换扩展思考模式"},
        {"/fast",         "快速输出模式"},
        {"/permissions",  "调整权限模式"},
        {"/statusline",   "配置状态栏显示"},
        {"/doctor",       "诊断环境和配置问题"},
        {"/release-notes","查看版本更新日志"},
        {"/help",         "显示帮助信息"},
        {"/config",       "打开配置面板"},
        {"/theme",        "切换 UI 主题"},
        {"/terminal-setup","配置终端行为"},
        {"/agents",       "管理自定义代理"},
        {"/memory",       "查看/编辑持久化记忆"},
        {"/mcp",          "管理 MCP 服务器"},
        {"/hooks",        "管理事件钩子"},
        {"/plugins",      "管理插件"},
        {"/code-review",  "审查代码变更"},
        {"/security-review","安全审查代码"},
        {"/simplify",     "简化/重构代码"},
        {"/test",         "生成测试代码"},
        {"/fix",          "修复构建/类型错误"},
        {"/review-pr",    "审查 Pull Request"},
        {"/pr-comments",  "发布 PR 审查评论"},
        {"/workflows",    "查看工作流运行状态"},
        {"/tasks",        "查看后台任务"},
        {"/loop",         "设置循环执行任务"},
        {"/btw",          "快速副问题 (不中断当前任务)"},
    };

    QDialog *popup = new QDialog(this, Qt::Popup | Qt::FramelessWindowHint);
    popup->setFixedSize(380, 380);
    popup->move(QCursor::pos());

    auto *lay = new QVBoxLayout(popup);
    lay->setContentsMargins(4, 4, 4, 4);

    auto *list = new QListWidget(popup);
    list->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (const auto &cmd : cmds) {
        auto *item = new QListWidgetItem(cmd.name + "  — " + cmd.desc);
        item->setData(Qt::UserRole, cmd.name);
        item->setSizeHint(QSize(0, 28));
        list->addItem(item);
    }
    lay->addWidget(list);

    auto *proc = m_process;
    connect(list, &QListWidget::itemClicked, popup, [popup, proc](QListWidgetItem *item) {
        popup->accept();
        proc->writeInput((item->data(Qt::UserRole).toString() + "\r\n").toUtf8());
    });

    popup->exec();
    popup->deleteLater();
}

// ── Process Chunks → Grid ─────────────────────────────────────────

void TerminalWidget::processChunks(const QList<AnsiChunk> &chunks)
{
    // Safety net: strip ANSI orphan text fragments at session start
    static const QSet<QString> orphans = {"0q", "0 q", " q"};
    QList<AnsiChunk> filtered = chunks;
    if (m_firstOutput) {
        filtered.clear();
        for (const AnsiChunk &ch : chunks) {
            if (ch.action == AnsiAction::None &&
                orphans.contains(ch.text.trimmed()))
                continue;
            filtered.append(ch);
        }
    }

    for (const AnsiChunk &chunk : filtered) {
        switch (chunk.action) {
        case AnsiAction::None:
            for (const QChar &c : chunk.text)
                m_grid->putChar(c, chunk.state.toCharFormat(13));
            break;
        case AnsiAction::LineFeed:
            m_grid->putChar('\n', chunk.state.toCharFormat(13)); break;
        case AnsiAction::CarriageReturn:
            m_grid->putChar('\r', chunk.state.toCharFormat(13)); break;
        case AnsiAction::Tab:
            m_grid->putChar('\t', chunk.state.toCharFormat(13)); break;
        case AnsiAction::CursorUp:
            m_grid->cursorUp(chunk.params.isEmpty()?1:chunk.params.first()); break;
        case AnsiAction::CursorDown:
            m_grid->cursorDown(chunk.params.isEmpty()?1:chunk.params.first()); break;
        case AnsiAction::CursorForward:
            m_grid->cursorForward(chunk.params.isEmpty()?1:chunk.params.first()); break;
        case AnsiAction::CursorBack:
            m_grid->cursorBack(chunk.params.isEmpty()?1:chunk.params.first()); break;
        case AnsiAction::CursorPosition: {
            int r = chunk.params.size()>0 ? chunk.params[0]-1 : 0;
            int c = chunk.params.size()>1 ? chunk.params[1]-1 : 0;
            m_grid->moveCursor(r, c); break;
        }
        case AnsiAction::EraseDisplay:
            // Skip screen clears — preserves conversation history.
            // Instead, insert a separator line and keep going.
            if (chunk.params.isEmpty() || chunk.params.first() == 2) {
                QTextCharFormat sepFmt;
                sepFmt.setForeground(QColor("#B0B0B0"));
                m_grid->putChar('\n', sepFmt);
                for (int c = 0; c < m_grid->cols(); ++c)
                    m_grid->putChar(QChar(0x2500), sepFmt);
                m_grid->putChar('\n', sepFmt);
                m_grid->putChar('\n', sepFmt);
            }
            break;
        case AnsiAction::EraseLine:
            m_grid->eraseLine(chunk.params.isEmpty()?0:chunk.params.first()); break;
        case AnsiAction::DeleteChars:
            m_grid->deleteChars(chunk.params.isEmpty()?1:chunk.params.first()); break;
        case AnsiAction::SetTitle:
            if (!chunk.text.isEmpty()) emit sessionTitleChanged(chunk.text); break;
        case AnsiAction::CursorSave:
            m_grid->saveCursor(); break;
        case AnsiAction::CursorRestore:
            m_grid->restoreCursor(); break;
        case AnsiAction::Bell:
            QApplication::beep(); break;
        default: break;
        }
    }
}

// ── Mouse Click / Hover → Option Selection ────────────────────────

/// Check if the given line contains a selectable option. Returns option
/// number (1-based) if found, 0 otherwise.
static int detectOption(const QString &line)
{
    static QRegularExpression optRx(
        R"(^\s*>?\s*(\d+)\s*[\.\)、]\s)");
    QRegularExpressionMatch m = optRx.match(line);
    if (m.hasMatch())
        return m.captured(1).toInt();
    // Also match "Enter to confirm" style prompts
    if (line.contains("Enter to confirm", Qt::CaseInsensitive) ||
        line.contains("Enter · Esc", Qt::CaseInsensitive))
        return -1;
    return 0;
}

bool TerminalWidget::eventFilter(QObject *obj, QEvent *event)
{
    if (obj != m_display->viewport() || !m_process || !m_process->isRunning())
        return QWidget::eventFilter(obj, event);

    if (event->type() == QEvent::MouseMove) {
        auto *me = static_cast<QMouseEvent *>(event);
        QTextCursor cursor = m_display->cursorForPosition(me->pos());
        cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        int opt = detectOption(cursor.selectedText());
        if (opt != 0) {
            m_display->viewport()->setCursor(Qt::PointingHandCursor);
            m_display->setToolTip(opt > 0
                ? QString("点击选择选项 %1").arg(opt)
                : "点击确认");
        } else {
            m_display->viewport()->setCursor(Qt::IBeamCursor);
            m_display->setToolTip(QString());
        }
    }

    if (event->type() == QEvent::MouseButtonPress) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton) {
            QTextCursor cursor = m_display->cursorForPosition(me->pos());
            cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            int opt = detectOption(cursor.selectedText());
            if (opt > 0) {
                m_process->writeInput((QString::number(opt) + "\r\n").toUtf8());
                return true;
            }
            if (opt == -1) {
                m_process->writeInput("\r\n");
                return true;
            }
        }
    }
    return QWidget::eventFilter(obj, event);
}

// ── Resize ────────────────────────────────────────────────────────

void TerminalWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);

    // Recalculate terminal cols from display widget's viewport width
    if (m_display && m_grid) {
        QFontMetrics fm(m_monoFont);
        int cellW = qMax(1, fm.horizontalAdvance('W'));
        int cellH = qMax(1, fm.height());
        int cols = qMax(40, m_display->viewport()->width() / cellW);
        int rows = qMax(24, m_display->viewport()->height() / cellH);

        // Only resize columns — rows grow unbounded (scrollback)
        if (cols != m_grid->cols()) {
            m_grid->resizeCols(cols);
            m_grid->render(m_display);
        }

        // Notify PTY of the VISIBLE terminal size (Claude Code redraws to fit)
        if (m_process)
            m_process->resizeTerminal(cols, rows);
    }
}
