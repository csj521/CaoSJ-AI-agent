#pragma once

#include "SessionInfo.h"

#include <QObject>
#include <QVector>

class TerminalWidget;

/// Manages multiple Claude Code session instances
class SessionManager : public QObject
{
    Q_OBJECT
public:
    explicit SessionManager(QObject *parent = nullptr);

    /// Create a new session and return its ID
    QString createSession(const QString &workingDir = QString());

    /// Close a specific session
    void closeSession(const QString &sessionId);

    /// Close all sessions
    void closeAllSessions();

    /// Get session count
    int sessionCount() const;

    /// Get session info by ID
    SessionInfo infoForSession(const QString &sessionId) const;

    /// Terminal widget for a session (nullptr if closed)
    TerminalWidget *widgetForSession(const QString &sessionId) const;

    /// All active session IDs
    QStringList sessionIds() const;

signals:
    void sessionCreated(const QString &sessionId, TerminalWidget *widget);
    void sessionClosed(const QString &sessionId);
    void sessionCountChanged(int count);
    void sessionTitleChanged(const QString &sessionId, const QString &title);

private:
    struct Entry {
        SessionInfo info;
        TerminalWidget *widget = nullptr;
    };

    QVector<Entry> m_sessions;
    int m_nextIndex = 1;
};
