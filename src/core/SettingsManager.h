#pragma once

#include <QJsonObject>
#include <QObject>

/// Reads and writes ~/.claude/settings.json with validation
class SettingsManager : public QObject
{
    Q_OBJECT
public:
    explicit SettingsManager(QObject *parent = nullptr);

    /// Load settings from the JSON file. Returns true on success.
    bool load();

    /// Save current settings to the JSON file. Returns true on success.
    bool save();

    /// Get the full settings JSON object
    QJsonObject settings() const { return m_settings; }

    /// Set the full settings JSON object
    void setSettings(const QJsonObject &obj);

    // ── Convenience accessors ──

    /// Environment variables sub-object
    QJsonObject envVars() const;
    void setEnvVars(const QJsonObject &env);

    /// API / connection settings
    QString apiKey() const;
    void    setApiKey(const QString &key);
    QString baseUrl() const;
    void    setBaseUrl(const QString &url);
    QString model() const;
    void    setModel(const QString &model);
    QString authToken() const;
    void    setAuthToken(const QString &token);

    /// Permissions
    QStringList allowedTools() const;
    void setAllowedTools(const QStringList &tools);
    QStringList additionalDirectories() const;
    void setAdditionalDirectories(const QStringList &dirs);

    /// Misc
    QString permissionMode() const;
    void    setPermissionMode(const QString &mode);

signals:
    void settingsChanged();
    void errorOccurred(const QString &message);

private:
    QString settingsPath() const;
    QJsonObject m_settings;
};
