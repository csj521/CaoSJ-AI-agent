#include "SettingsManager.h"
#include "PlatformUtils.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
{
    load();
}

QString SettingsManager::settingsPath() const
{
    return PlatformUtils::claudeCodeSettingsPath();
}

bool SettingsManager::load()
{
    QFile file(settingsPath());
    if (!file.exists()) {
        // No settings file yet — start with empty object
        m_settings = QJsonObject();
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred("Cannot read settings file: " + file.errorString());
        return false;
    }

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    file.close();

    if (err.error != QJsonParseError::NoError) {
        emit errorOccurred("JSON parse error: " + err.errorString());
        return false;
    }

    if (doc.isObject()) {
        m_settings = doc.object();
        return true;
    }

    emit errorOccurred("Settings file does not contain a JSON object");
    return false;
}

bool SettingsManager::save()
{
    // Ensure parent directory exists
    QDir dir = QFileInfo(settingsPath()).absoluteDir();
    if (!dir.exists())
        dir.mkpath(".");

    QFile file(settingsPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit errorOccurred("Cannot write settings file: " + file.errorString());
        return false;
    }

    QJsonDocument doc(m_settings);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    emit settingsChanged();
    return true;
}

void SettingsManager::setSettings(const QJsonObject &obj)
{
    m_settings = obj;
}

// ── Convenience Accessors ─────────────────────────────────────────

QJsonObject SettingsManager::envVars() const
{
    return m_settings.value("env").toObject();
}

void SettingsManager::setEnvVars(const QJsonObject &env)
{
    m_settings["env"] = env;
}

QString SettingsManager::apiKey() const
{
    return envVars().value("ANTHROPIC_API_KEY").toString();
}

void SettingsManager::setApiKey(const QString &key)
{
    QJsonObject env = envVars();
    if (key.isEmpty())
        env.remove("ANTHROPIC_API_KEY");
    else
        env["ANTHROPIC_API_KEY"] = key;
    setEnvVars(env);
}

QString SettingsManager::baseUrl() const
{
    return envVars().value("ANTHROPIC_BASE_URL").toString();
}

void SettingsManager::setBaseUrl(const QString &url)
{
    QJsonObject env = envVars();
    if (url.isEmpty())
        env.remove("ANTHROPIC_BASE_URL");
    else
        env["ANTHROPIC_BASE_URL"] = url;
    setEnvVars(env);
}

QString SettingsManager::model() const
{
    return envVars().value("ANTHROPIC_MODEL").toString();
}

void SettingsManager::setModel(const QString &model)
{
    QJsonObject env = envVars();
    if (model.isEmpty())
        env.remove("ANTHROPIC_MODEL");
    else
        env["ANTHROPIC_MODEL"] = model;
    setEnvVars(env);
}

QString SettingsManager::authToken() const
{
    return envVars().value("ANTHROPIC_AUTH_TOKEN").toString();
}

void SettingsManager::setAuthToken(const QString &token)
{
    QJsonObject env = envVars();
    if (token.isEmpty())
        env.remove("ANTHROPIC_AUTH_TOKEN");
    else
        env["ANTHROPIC_AUTH_TOKEN"] = token;
    setEnvVars(env);
}

QStringList SettingsManager::allowedTools() const
{
    QStringList result;
    QJsonObject perms = m_settings.value("permissions").toObject();
    QJsonArray allow = perms.value("allow").toArray();
    for (const QJsonValue &v : allow) {
        if (v.isString())
            result << v.toString();
    }
    return result;
}

void SettingsManager::setAllowedTools(const QStringList &tools)
{
    QJsonObject perms = m_settings.value("permissions").toObject();
    QJsonArray allow;
    for (const QString &t : tools)
        allow.append(t);
    perms["allow"] = allow;
    m_settings["permissions"] = perms;
}

QStringList SettingsManager::additionalDirectories() const
{
    QStringList result;
    QJsonObject perms = m_settings.value("permissions").toObject();
    QJsonArray dirs = perms.value("additionalDirectories").toArray();
    for (const QJsonValue &v : dirs) {
        if (v.isString())
            result << v.toString();
    }
    return result;
}

void SettingsManager::setAdditionalDirectories(const QStringList &dirs)
{
    QJsonObject perms = m_settings.value("permissions").toObject();
    QJsonArray arr;
    for (const QString &d : dirs)
        arr.append(d);
    perms["additionalDirectories"] = arr;
    m_settings["permissions"] = perms;
}

QString SettingsManager::permissionMode() const
{
    QJsonObject perms = m_settings.value("permissions").toObject();
    return perms.value("mode").toString();
}

void SettingsManager::setPermissionMode(const QString &mode)
{
    QJsonObject perms = m_settings.value("permissions").toObject();
    perms["mode"] = mode;
    m_settings["permissions"] = perms;
}
