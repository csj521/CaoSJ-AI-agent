#include "InputLineEdit.h"

#include <QKeyEvent>

InputLineEdit::InputLineEdit(QWidget *parent)
    : QLineEdit(parent)
{
    setPlaceholderText(QStringLiteral("输入消息... (Enter 发送, ↑↓ 历史)"));
}

void InputLineEdit::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!text().trimmed().isEmpty()) {
            m_history.append(text());
            if (m_history.size() > 100)
                m_history.removeFirst();
            m_historyIndex = m_history.size();
            emit inputSubmitted(text());
            clear();
        }
        break;

    case Qt::Key_Up:
        if (m_history.isEmpty()) break;
        if (m_historyIndex == m_history.size()) {
            m_currentInput = text(); // save current
        }
        if (m_historyIndex > 0) {
            m_historyIndex--;
            setText(m_history[m_historyIndex]);
        }
        break;

    case Qt::Key_Down:
        if (m_historyIndex < m_history.size() - 1) {
            m_historyIndex++;
            setText(m_history[m_historyIndex]);
        } else if (m_historyIndex == m_history.size() - 1) {
            m_historyIndex = m_history.size();
            setText(m_currentInput);
        }
        break;

    case Qt::Key_C:
        if (event->modifiers() == Qt::ControlModifier) {
            emit interruptRequested();
            clear();
        } else {
            QLineEdit::keyPressEvent(event);
        }
        break;

    default:
        QLineEdit::keyPressEvent(event);
        break;
    }
}
