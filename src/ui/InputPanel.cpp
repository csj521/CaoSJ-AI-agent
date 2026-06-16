#include "InputPanel.h"

#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

InputPanel::InputPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
}

void InputPanel::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(8, 4, 8, 6);
    mainLayout->setSpacing(0);

    // ── Full panel frame ──
    auto *frame = new QFrame();
    frame->setObjectName("panelFrame");
    frame->setFrameShape(QFrame::StyledPanel);
    auto *frameLayout = new QVBoxLayout(frame);
    frameLayout->setContentsMargins(0, 0, 0, 0);
    frameLayout->setSpacing(0);

    // ── Text input ──
    m_textEdit = new QPlainTextEdit();
    m_textEdit->setPlaceholderText("输入消息... (Enter 发送, Shift+Enter 换行)");
    m_textEdit->setMinimumHeight(32);
    m_textEdit->setMaximumHeight(80);
    m_textEdit->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_textEdit->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_textEdit->setFrameShape(QFrame::NoFrame);
    m_textEdit->setStyleSheet(
        "QPlainTextEdit { background: transparent; border: none;"
        "  padding: 8px 14px 2px 14px;"
        "  font-family: 'Cascadia Code', 'Consolas', monospace; font-size: 13px; }");
    m_textEdit->installEventFilter(this);
    frameLayout->addWidget(m_textEdit);

    // ── Separator ──
    auto *sep = new QFrame();
    sep->setFrameShape(QFrame::HLine);
    sep->setObjectName("panelSep");
    frameLayout->addWidget(sep);

    // ── Action row ──
    auto *actionRow = new QHBoxLayout();
    actionRow->setContentsMargins(10, 4, 8, 8);
    actionRow->setSpacing(8);

    m_attachBtn = new QPushButton("+");
    m_attachBtn->setToolTip("添加文件/图片");
    m_attachBtn->setObjectName("actionBtn");
    connect(m_attachBtn, &QPushButton::clicked, this, &InputPanel::attachFileClicked);
    actionRow->addWidget(m_attachBtn);

    m_contextBtn = new QPushButton("@");
    m_contextBtn->setToolTip("引用上下文");
    m_contextBtn->setObjectName("actionBtn");
    connect(m_contextBtn, &QPushButton::clicked, this, &InputPanel::contextClicked);
    actionRow->addWidget(m_contextBtn);

    m_slashBtn = new QPushButton("/");
    m_slashBtn->setToolTip("Filter Actions — 命令");
    m_slashBtn->setObjectName("actionBtn");
    connect(m_slashBtn, &QPushButton::clicked, this, &InputPanel::slashClicked);
    actionRow->addWidget(m_slashBtn);

    m_modeCombo = new QComboBox();
    m_modeCombo->addItems({"Plan", "Edit", "Ask", "Custom"});
    m_modeCombo->setCurrentText("Plan");
    m_modeCombo->setFixedWidth(80);
    m_modeCombo->setObjectName("modeCombo");
    actionRow->addWidget(m_modeCombo);

    actionRow->addStretch();

    m_sendBtn = new QPushButton("发送");
    m_sendBtn->setToolTip("发送 (Enter)");
    m_sendBtn->setObjectName("sendBtn");
    connect(m_sendBtn, &QPushButton::clicked, this, &InputPanel::onSendClicked);
    actionRow->addWidget(m_sendBtn);

    frameLayout->addLayout(actionRow);
    mainLayout->addWidget(frame);
}

void InputPanel::applyThemeColors(const QColor &bg, const QColor &fg, const QColor &accent)
{
    bool dark = bg.lightness() < 128;
    QString panelBg  = dark ? "#2C2C2E" : "#FFFFFF";
    QString border   = dark ? "#38383A" : "#C4C4CA";
    QString btnFg    = dark ? "#A0A0A5" : "#6B6B7B";
    QString sepColor = dark ? "#38383A" : "#D0D0D5";

    setStyleSheet(QString(
        "InputPanel { background: transparent; }"
        "#panelFrame { background: %1; border: 1px solid %2; border-radius: 12px; }"
        "#panelSep { color: %3; margin: 0 10px; }"
        "QPlainTextEdit { color: %4; }"
        "#actionBtn { border: 1px solid %2; border-radius: 6px;"
        "  padding: 4px 10px; font-size: 13px; font-weight: 600;"
        "  background: transparent; color: %5; }"
        "#actionBtn:hover { background: rgba(128,128,128,0.08); }"
        "#modeCombo { border: 1px solid %2; border-radius: 6px;"
        "  padding: 4px 8px; font-size: 12px; font-weight: 600;"
        "  background: transparent; color: %5; }"
        "#sendBtn { background: %6; color: #FFFFFF; border: none;"
        "  border-radius: 8px; padding: 6px 16px; font-size: 13px; font-weight: 700; }"
        "#sendBtn:hover { background: %7; }"
    ).arg(panelBg, border, sepColor, fg.name(), btnFg,
          accent.name(), accent.darker(110).name()));
}

void InputPanel::onSendClicked()
{
    QString text = m_textEdit->toPlainText().trimmed();
    if (!text.isEmpty()) {
        emit inputSubmitted(text);
        m_textEdit->clear();
    }
}

void InputPanel::setVisible(bool visible)
{
    QWidget::setVisible(visible);
    if (visible) m_textEdit->setFocus();
}

void InputPanel::setFocus() { m_textEdit->setFocus(); }

bool InputPanel::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_textEdit && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            if (ke->modifiers() & Qt::ShiftModifier) return false;
            onSendClicked();
            return true;
        }
        if (ke->key() == Qt::Key_Escape) {
            emit interruptRequested();
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}
