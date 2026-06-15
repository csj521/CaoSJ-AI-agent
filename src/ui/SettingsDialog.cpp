#include "SettingsDialog.h"
#include "core/SettingsManager.h"
#include "core/ThemeManager.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

// ─────────────────────────────────────────────────────────────────

SettingsDialog::SettingsDialog(SettingsManager *manager, QWidget *parent)
    : QDialog(parent)
    , m_manager(manager)
{
    setWindowTitle("Claude Code 配置");
    resize(700, 550);
    setMinimumSize(600, 450);
    setupUi();
    loadFromManager();
}

void SettingsDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(12);

    auto *headingLabel = new QLabel("Claude Code 设置");
    headingLabel->setObjectName("heading");
    mainLayout->addWidget(headingLabel);

    m_tabWidget = new QTabWidget(this);

    // ── Tab 1: Environment Variables ──
    {
        auto *tab = new QWidget();
        auto *layout = new QVBoxLayout(tab);

        auto *gbox = new QGroupBox("环境变量");
        auto *gl = new QVBoxLayout(gbox);

        m_envTable = new QTableWidget(0, 2);
        m_envTable->setHorizontalHeaderLabels({"变量名", "值"});
        m_envTable->horizontalHeader()->setStretchLastSection(true);
        m_envTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        gl->addWidget(m_envTable);

        auto *btnRow = new QHBoxLayout();
        auto *addBtn = new QPushButton("+ 添加");
        auto *removeBtn = new QPushButton("- 删除选中");
        btnRow->addWidget(addBtn);
        btnRow->addWidget(removeBtn);
        btnRow->addStretch();
        gl->addLayout(btnRow);

        connect(addBtn, &QPushButton::clicked, this, &SettingsDialog::onAddEnvVar);
        connect(removeBtn, &QPushButton::clicked, this, &SettingsDialog::onRemoveEnvVar);

        layout->addWidget(gbox);
        layout->addStretch();
        m_tabWidget->addTab(tab, "环境变量");
    }

    // ── Tab 2: API Connection ──
    {
        auto *tab = new QWidget();
        auto *layout = new QVBoxLayout(tab);

        auto *gbox = new QGroupBox("API 连接设置");
        auto *form = new QFormLayout(gbox);

        m_apiKeyField = new QLineEdit();
        m_apiKeyField->setEchoMode(QLineEdit::Password);
        m_apiKeyField->setPlaceholderText("sk-ant-... 或 any (代理模式)");
        form->addRow("API Key:", m_apiKeyField);

        m_baseUrlField = new QLineEdit();
        m_baseUrlField->setPlaceholderText("例如: https://api.deepseek.com/anthropic");
        form->addRow("Base URL:", m_baseUrlField);

        m_authTokenField = new QLineEdit();
        m_authTokenField->setEchoMode(QLineEdit::Password);
        m_authTokenField->setPlaceholderText("sk-your-auth-token");
        form->addRow("Auth Token:", m_authTokenField);

        m_modelCombo = new QComboBox();
        m_modelCombo->setEditable(true);
        m_modelCombo->addItems({
            "claude-sonnet-4-6", "claude-opus-4-8", "claude-haiku-4-5",
            "deepseek-v4-pro", "deepseek-v3",
        });
        form->addRow("默认模型:", m_modelCombo);

        layout->addWidget(gbox);
        layout->addStretch();
        m_tabWidget->addTab(tab, "API 连接");
    }

    // ── Tab 3: Theme ──
    {
        auto *tab = new QWidget();
        auto *layout = new QVBoxLayout(tab);

        auto *gbox = new QGroupBox("UI 主题 (iOS 简约风格)");
        auto *gl = new QVBoxLayout(gbox);

        m_themeGroup = new QButtonGroup(this);

        auto addThemeOption = [&](const QString &name, const QString &desc,
                                   QRadioButton *&radio) {
            radio = new QRadioButton(name + " — " + desc);
            radio->setStyleSheet(
                "QRadioButton { font-size: 14px; padding: 8px; }"
                "QRadioButton:hover { background: rgba(128,128,128,0.05); border-radius: 8px; }");
            m_themeGroup->addButton(radio);
            gl->addWidget(radio);
        };

        addThemeOption("☀️ 暖白 iOS", "温暖奶油底色，柔和橙色强调 — 适合日常使用", m_warmRadio);
        addThemeOption("☁️ 极简白 iOS", "纯白冷灰系统色，蓝色强调 — 干净利落", m_minimalRadio);
        addThemeOption("🌙 暗黑 iOS", "深色护眼模式，暗夜蓝强调 — 夜间编码首选", m_darkRadio);

        AppTheme current = ThemeManager::instance().currentTheme();
        switch (current) {
        case AppTheme::WarmWhite:    m_warmRadio->setChecked(true);   break;
        case AppTheme::MinimalWhite: m_minimalRadio->setChecked(true); break;
        case AppTheme::DarkIos:      m_darkRadio->setChecked(true);    break;
        }

        layout->addWidget(gbox);
        layout->addStretch();
        m_tabWidget->addTab(tab, "主题");
    }

    // ── Tab 4: Permissions ──
    {
        auto *tab = new QWidget();
        auto *layout = new QVBoxLayout(tab);

        auto *gbox = new QGroupBox("权限设置");
        auto *gl = new QVBoxLayout(gbox);

        gl->addWidget(new QLabel("允许的工具:"));
        auto *toolRow = new QHBoxLayout();
        m_newToolEdit = new QLineEdit();
        m_newToolEdit->setPlaceholderText("工具名 (如 Bash, Read, Write)");
        toolRow->addWidget(m_newToolEdit);
        auto *addToolBtn = new QPushButton("+");
        addToolBtn->setFixedWidth(40);
        toolRow->addWidget(addToolBtn);
        auto *removeToolBtn = new QPushButton("-");
        removeToolBtn->setFixedWidth(40);
        toolRow->addWidget(removeToolBtn);
        gl->addLayout(toolRow);

        m_allowedToolsList = new QListWidget();
        gl->addWidget(m_allowedToolsList);

        connect(addToolBtn, &QPushButton::clicked, this, &SettingsDialog::onAddPermission);
        connect(removeToolBtn, &QPushButton::clicked, this, &SettingsDialog::onRemovePermission);

        gl->addWidget(new QLabel("附加工作目录 (每行一个):"));
        m_additionalDirs = new QPlainTextEdit();
        m_additionalDirs->setMaximumHeight(100);
        m_additionalDirs->setPlaceholderText("C:\\Projects\\my-app\\\nD:\\repos\\");
        gl->addWidget(m_additionalDirs);

        gl->addWidget(new QLabel("权限模式:"));
        m_permissionModeCombo = new QComboBox();
        m_permissionModeCombo->addItems({"default", "acceptEdits", "bypassPermissions", "plan", "dontAsk"});
        gl->addWidget(m_permissionModeCombo);

        layout->addWidget(gbox);
        layout->addStretch();
        m_tabWidget->addTab(tab, "权限");
    }

    // ── Tab 5: Model ──
    {
        auto *tab = new QWidget();
        auto *layout = new QVBoxLayout(tab);

        auto *gbox = new QGroupBox("模型覆盖");
        auto *form = new QFormLayout(gbox);

        m_defaultModelCombo = new QComboBox();
        m_defaultModelCombo->setEditable(true);
        m_defaultModelCombo->addItems({
            "claude-sonnet-4-6", "claude-opus-4-8", "claude-haiku-4-5"
        });
        form->addRow("默认模型:", m_defaultModelCombo);

        m_haikuModelCombo = new QComboBox();
        m_haikuModelCombo->setEditable(true);
        m_haikuModelCombo->addItems({"claude-haiku-4-5"});
        form->addRow("Haiku 模型:", m_haikuModelCombo);

        m_sonnetModelCombo = new QComboBox();
        m_sonnetModelCombo->setEditable(true);
        m_sonnetModelCombo->addItems({"claude-sonnet-4-6"});
        form->addRow("Sonnet 模型:", m_sonnetModelCombo);

        m_opusModelCombo = new QComboBox();
        m_opusModelCombo->setEditable(true);
        m_opusModelCombo->addItems({"claude-opus-4-8"});
        form->addRow("Opus 模型:", m_opusModelCombo);

        layout->addWidget(gbox);
        layout->addStretch();
        m_tabWidget->addTab(tab, "模型");
    }

    mainLayout->addWidget(m_tabWidget);

    // ── Buttons ──
    auto *btnBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply);
    mainLayout->addWidget(btnBox);

    connect(btnBox->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &SettingsDialog::onApply);
    connect(btnBox, &QDialogButtonBox::accepted, this, &SettingsDialog::onOk);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

// ── Load / Save ───────────────────────────────────────────────────

void SettingsDialog::loadFromManager()
{
    QJsonObject env = m_manager->envVars();

    // Env table
    for (auto it = env.begin(); it != env.end(); ++it) {
        int row = m_envTable->rowCount();
        m_envTable->insertRow(row);
        m_envTable->setItem(row, 0, new QTableWidgetItem(it.key()));
        m_envTable->setItem(row, 1, new QTableWidgetItem(it.value().toString()));
    }

    // API fields
    m_apiKeyField->setText(m_manager->apiKey());
    m_baseUrlField->setText(m_manager->baseUrl());
    m_authTokenField->setText(m_manager->authToken());

    int modelIdx = m_modelCombo->findText(m_manager->model());
    if (modelIdx >= 0) m_modelCombo->setCurrentIndex(modelIdx);
    else if (!m_manager->model().isEmpty()) m_modelCombo->setCurrentText(m_manager->model());

    // Permissions
    m_allowedToolsList->addItems(m_manager->allowedTools());
    m_additionalDirs->setPlainText(m_manager->additionalDirectories().join('\n'));
    int pmIdx = m_permissionModeCombo->findText(m_manager->permissionMode());
    if (pmIdx >= 0) m_permissionModeCombo->setCurrentIndex(pmIdx);
}

void SettingsDialog::saveToManager()
{
    // Env vars
    QJsonObject env;
    for (int i = 0; i < m_envTable->rowCount(); ++i) {
        auto *keyItem = m_envTable->item(i, 0);
        auto *valItem = m_envTable->item(i, 1);
        if (keyItem && !keyItem->text().trimmed().isEmpty() && valItem)
            env[keyItem->text().trimmed()] = valItem->text();
    }
    m_manager->setEnvVars(env);

    // API
    m_manager->setApiKey(m_apiKeyField->text().trimmed());
    m_manager->setBaseUrl(m_baseUrlField->text().trimmed());
    m_manager->setAuthToken(m_authTokenField->text().trimmed());
    m_manager->setModel(m_modelCombo->currentText().trimmed());

    // Permissions
    QStringList tools;
    for (int i = 0; i < m_allowedToolsList->count(); ++i)
        tools << m_allowedToolsList->item(i)->text();
    m_manager->setAllowedTools(tools);

    QStringList dirs;
    QString dirText = m_additionalDirs->toPlainText().trimmed();
    if (!dirText.isEmpty())
        dirs = dirText.split('\n', Qt::SkipEmptyParts);
    m_manager->setAdditionalDirectories(dirs);

    m_manager->setPermissionMode(m_permissionModeCombo->currentText().trimmed());

    // Model overrides
    QJsonObject envObj = m_manager->envVars();
    auto setEnv = [&](const QString &key, QComboBox *combo) {
        QString val = combo->currentText().trimmed();
        if (val.isEmpty()) envObj.remove(key);
        else envObj[key] = val;
    };
    setEnv("ANTHROPIC_DEFAULT_HAIKU_MODEL", m_haikuModelCombo);
    setEnv("ANTHROPIC_DEFAULT_SONNET_MODEL", m_sonnetModelCombo);
    setEnv("ANTHROPIC_DEFAULT_OPUS_MODEL", m_opusModelCombo);
    m_manager->setEnvVars(envObj);

    // Theme
    AppTheme theme = AppTheme::WarmWhite;
    if (m_minimalRadio->isChecked()) theme = AppTheme::MinimalWhite;
    if (m_darkRadio->isChecked())    theme = AppTheme::DarkIos;
    ThemeManager::instance().applyTheme(theme);
    ThemeManager::instance().saveTheme(theme);
}

// ── Slots ─────────────────────────────────────────────────────────

void SettingsDialog::onApply()
{
    saveToManager();
    m_manager->save();
}

void SettingsDialog::onOk()
{
    saveToManager();
    m_manager->save();
    accept();
}

void SettingsDialog::onAddEnvVar()
{
    int row = m_envTable->rowCount();
    m_envTable->insertRow(row);
    m_envTable->setItem(row, 0, new QTableWidgetItem("NEW_VAR"));
    m_envTable->setItem(row, 1, new QTableWidgetItem(""));
    m_envTable->editItem(m_envTable->item(row, 0));
}

void SettingsDialog::onRemoveEnvVar()
{
    int row = m_envTable->currentRow();
    if (row >= 0) m_envTable->removeRow(row);
}

void SettingsDialog::onAddPermission()
{
    QString tool = m_newToolEdit->text().trimmed();
    if (!tool.isEmpty()) {
        m_allowedToolsList->addItem(tool);
        m_newToolEdit->clear();
    }
}

void SettingsDialog::onRemovePermission()
{
    QListWidgetItem *item = m_allowedToolsList->currentItem();
    if (item) {
        delete m_allowedToolsList->takeItem(m_allowedToolsList->row(item));
    }
}

void SettingsDialog::onAddHook()
{
    // Placeholder — hooks editor can be added later
}

void SettingsDialog::onRemoveHook()
{
    // Placeholder
}

void SettingsDialog::onBrowseWorkingDir()
{
    QString dir = QFileDialog::getExistingDirectory(this, "选择工作目录");
    if (!dir.isEmpty()) {
        m_additionalDirs->appendPlainText(dir);
    }
}
