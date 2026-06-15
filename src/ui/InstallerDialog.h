#pragma once

#include <QDialog>
#include "core/InstallManager.h"
class QLabel;
class QRadioButton;
class QProgressBar;
class QTextEdit;
class QPushButton;
class QButtonGroup;

/// Modal dialog for one-click Claude Code installation
class InstallerDialog : public QDialog
{
    Q_OBJECT
public:
    explicit InstallerDialog(QWidget *parent = nullptr);

private slots:
    void onInstallClicked();
    void onCancelClicked();
    void onProgressChanged(int percent, const QString &status);
    void onInstallFinished(bool success, const QString &message);
    void onLogOutput(const QString &line);
    void onDownloadNodeClicked();
    void onMethodChanged(int id);

private:
    void setupUi();
    void refreshPrerequisites();

    InstallManager *m_installMgr = nullptr;
    InstallManager::PrerequisiteStatus m_prereq;

    QButtonGroup *m_methodGroup = nullptr;
    QRadioButton *m_npmRadio    = nullptr;
    QRadioButton *m_wingetRadio  = nullptr;
    QRadioButton *m_scriptRadio  = nullptr;

    QLabel       *m_nodeStatus   = nullptr;
    QPushButton  *m_downloadNodeBtn = nullptr;

    QProgressBar *m_progressBar = nullptr;
    QTextEdit    *m_logOutput   = nullptr;
    QPushButton  *m_installBtn  = nullptr;
    QPushButton  *m_cancelBtn   = nullptr;

    bool m_installing = false;
};
