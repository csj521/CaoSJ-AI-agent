#include "SessionManager.h"
#include "ui/TerminalWidget.h"

#include <QDir>
#include <QUuid>

SessionManager::SessionManager(QObject *parent)
    : QObject(parent)
{
}

QString SessionManager::createSession(const QString &workingDir)
{
    Entry entry;
    entry.info.id         = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.info.workingDir  = workingDir.isEmpty() ? QDir::homePath() : workingDir;
    entry.info.startTime   = QDateTime::currentDateTime();
    entry.info.title       = QString("Session %1").arg(m_nextIndex++);

    entry.widget = new TerminalWidget(workingDir);

    // Forward title changes
    connect(entry.widget, &TerminalWidget::sessionTitleChanged,
            this, [this, id = entry.info.id](const QString &title) {
        // Update stored title
        for (auto &s : m_sessions) {
            if (s.info.id == id) { s.info.title = title; break; }
        }
        emit sessionTitleChanged(id, title);
    });

    m_sessions.append(entry);

    emit sessionCreated(entry.info.id, entry.widget);
    emit sessionCountChanged(m_sessions.size());

    return entry.info.id;
}

void SessionManager::closeSession(const QString &sessionId)
{
    for (int i = 0; i < m_sessions.size(); ++i) {
        if (m_sessions[i].info.id == sessionId) {
            m_sessions[i].widget->stopSession();
            // Will be deleted by the tab widget when tab is removed
            m_sessions.removeAt(i);
            emit sessionClosed(sessionId);
            emit sessionCountChanged(m_sessions.size());
            return;
        }
    }
}

void SessionManager::closeAllSessions()
{
    for (auto &entry : m_sessions)
        entry.widget->stopSession();
    m_sessions.clear();
    emit sessionCountChanged(0);
}

int SessionManager::sessionCount() const
{
    return m_sessions.size();
}

SessionInfo SessionManager::infoForSession(const QString &sessionId) const
{
    for (const auto &entry : m_sessions) {
        if (entry.info.id == sessionId)
            return entry.info;
    }
    return {};
}

TerminalWidget *SessionManager::widgetForSession(const QString &sessionId) const
{
    for (const auto &entry : m_sessions) {
        if (entry.info.id == sessionId)
            return entry.widget;
    }
    return nullptr;
}

QStringList SessionManager::sessionIds() const
{
    QStringList ids;
    for (const auto &entry : m_sessions)
        ids << entry.info.id;
    return ids;
}
