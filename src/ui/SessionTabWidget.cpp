#include "SessionTabWidget.h"
#include "TerminalWidget.h"
#include "core/SessionManager.h"

#include <QTabBar>
#include <QTimer>

SessionTabWidget::SessionTabWidget(SessionManager *sessionMgr, QWidget *parent)
    : QTabWidget(parent)
    , m_sessionMgr(sessionMgr)
{
    setTabsClosable(true);
    setMovable(true);
    setDocumentMode(true);
    setUsesScrollButtons(true);

    connect(this, &QTabWidget::tabCloseRequested,
            this, &SessionTabWidget::onTabCloseRequested);
}

void SessionTabWidget::addSessionTab(TerminalWidget *widget, const QString &title)
{
    int idx = addTab(widget, title);
    setCurrentIndex(idx);
    m_widgetMap.insert(widget->sessionId(), widget);

    // Forward title changes from the widget
    connect(widget, &TerminalWidget::sessionTitleChanged,
            this, [this, id = widget->sessionId()](const QString &newTitle) {
        onSessionTitleChanged(id, newTitle);
    });

    // Defer session start so the UI stays responsive
    QTimer::singleShot(50, widget, [widget]() {
        widget->startSession(widget->workingDir());
    });
}

void SessionTabWidget::removeSessionTab(const QString &sessionId)
{
    TerminalWidget *w = m_widgetMap.value(sessionId);
    if (!w) return;

    // Stop the session first (closes process, pipes, reader thread)
    m_sessionMgr->closeSession(sessionId);

    int idx = indexOf(w);
    if (idx >= 0) {
        removeTab(idx);
        m_widgetMap.remove(sessionId);
        w->deleteLater();
    }
}

TerminalWidget *SessionTabWidget::currentTerminal() const
{
    return qobject_cast<TerminalWidget *>(currentWidget());
}

TerminalWidget *SessionTabWidget::terminalForSession(const QString &sessionId) const
{
    return m_widgetMap.value(sessionId);
}

QString SessionTabWidget::currentSessionId() const
{
    TerminalWidget *tw = currentTerminal();
    return tw ? tw->sessionId() : QString();
}

void SessionTabWidget::onSessionTitleChanged(const QString &sessionId, const QString &title)
{
    TerminalWidget *w = m_widgetMap.value(sessionId);
    if (!w) return;
    int idx = indexOf(w);
    if (idx >= 0)
        setTabText(idx, title);
}

void SessionTabWidget::onTabCloseRequested(int index)
{
    TerminalWidget *w = qobject_cast<TerminalWidget *>(widget(index));
    if (w) {
        removeSessionTab(w->sessionId());
    }
}
