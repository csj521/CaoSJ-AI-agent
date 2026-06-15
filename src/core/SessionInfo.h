#pragma once

#include <QDateTime>
#include <QString>

/// Per-session metadata
struct SessionInfo {
    QString id;
    QString workingDir;
    QString title;
    QDateTime startTime;
};
