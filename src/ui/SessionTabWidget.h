#pragma once

#include <QTabWidget>
#include <QHash>

class TerminalWidget;
class SessionManager;

/// Manages the tab bar and terminal widget instances
class SessionTabWidget : public QTabWidget
{
    Q_OBJECT
public:
    explicit SessionTabWidget(SessionManager *sessionMgr, QWidget *parent = nullptr);

    /// Add a terminal widget as a new tab
    void addSessionTab(TerminalWidget *widget, const QString &title);

    /// Remove a tab by session ID
    void removeSessionTab(const QString &sessionId);

    /// Get the terminal in the current tab
    TerminalWidget *currentTerminal() const;

    /// Get terminal by session ID
    TerminalWidget *terminalForSession(const QString &sessionId) const;

    /// Active session ID
    QString currentSessionId() const;

public slots:
    void onSessionTitleChanged(const QString &sessionId, const QString &title);

private slots:
    void onTabCloseRequested(int index);

private:
    SessionManager *m_sessionMgr;
    QHash<QString, TerminalWidget *> m_widgetMap; // sessionId -> widget
};
