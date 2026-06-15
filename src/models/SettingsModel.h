#pragma once

#include <QObject>
#include <QStringList>

/// Lightweight data holder for the settings form
struct EnvVarEntry {
    QString key;
    QString value;
};

struct HookEntry {
    QString event;      // e.g. "SessionStart", "PostToolUse"
    QString type;       // "command", "url"
    QString command;    // command or URL
    int     timeout = 0;
};
