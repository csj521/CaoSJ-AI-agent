#pragma once

#include <QDialog>
#include "models/SettingsModel.h"

class SettingsManager;
class QTabWidget;
class QTableWidget;
class QLineEdit;
class QComboBox;
class QListWidget;
class QCheckBox;
class QPlainTextEdit;
class QSpinBox;
class QRadioButton;
class QButtonGroup;

/// Modal dialog for editing Claude Code settings (~/.claude/settings.json)
/// with a theme picker for the three iOS styles
class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(SettingsManager *manager, QWidget *parent = nullptr);

private slots:
    void onApply();
    void onOk();
    void onAddEnvVar();
    void onRemoveEnvVar();
    void onAddPermission();
    void onRemovePermission();
    void onAddHook();
    void onRemoveHook();
    void onBrowseWorkingDir();

private:
    void setupUi();
    void loadFromManager();
    void saveToManager();

    SettingsManager *m_manager = nullptr;

    QTabWidget *m_tabWidget = nullptr;

    // ── "环境变量" tab
    QTableWidget *m_envTable = nullptr;

    // ── "API 连接" tab
    QLineEdit *m_apiKeyField   = nullptr;
    QLineEdit *m_baseUrlField  = nullptr;
    QLineEdit *m_authTokenField = nullptr;
    QComboBox *m_modelCombo    = nullptr;

    // ── "主题" tab
    QButtonGroup *m_themeGroup = nullptr;
    QRadioButton *m_warmRadio   = nullptr;
    QRadioButton *m_minimalRadio = nullptr;
    QRadioButton *m_darkRadio   = nullptr;

    // ── "权限" tab
    QLineEdit *m_newToolEdit     = nullptr;
    QListWidget *m_allowedToolsList = nullptr;
    QPlainTextEdit *m_additionalDirs = nullptr;
    QComboBox *m_permissionModeCombo = nullptr;

    // ── "模型" tab
    QComboBox *m_defaultModelCombo  = nullptr;
    QComboBox *m_haikuModelCombo    = nullptr;
    QComboBox *m_sonnetModelCombo   = nullptr;
    QComboBox *m_opusModelCombo     = nullptr;
};
