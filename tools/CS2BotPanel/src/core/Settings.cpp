#include "Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

Settings& Settings::instance()
{
    static Settings s;
    return s;
}

QString Settings::userDataDir()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/userdata");
}

QString Settings::backupRootDir()
{
    return userDataDir() + QStringLiteral("/backups");
}

QString Settings::filePath() const
{
    return userDataDir() + QStringLiteral("/config.json");
}

bool Settings::load()
{
    QFile file(filePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject())
        return false;

    const QJsonObject root = doc.object();
    csgoPath   = root.value(QStringLiteral("csgo_path")).toString();
    difficulty = root.value(QStringLiteral("difficulty")).toString();
    mode       = root.value(QStringLiteral("mode")).toString();
    aim        = root.value(QStringLiteral("aim")).toString();
    nades      = root.value(QStringLiteral("nades")).toString();
    insecure   = root.value(QStringLiteral("insecure")).toBool(true);
    dropKnivesEnabled = root.value(QStringLiteral("drop_knives_enabled")).toBool(true);
    dropKnifeBind     = root.value(QStringLiteral("drop_knife_bind")).toString(QStringLiteral("\\"));

    // 配置文件里显式记录了刀具列表时才覆盖默认值（包括显式空数组）；
    // 键缺失时保留成员初始化时的全部 20 种刀
    if (root.contains(QStringLiteral("drop_knife_subclasses"))) {
        const QJsonArray subs = root.value(QStringLiteral("drop_knife_subclasses")).toArray();
        dropKnifeSubclasses.clear();
        for (const QJsonValue& v : subs)
            dropKnifeSubclasses.append(v.toInt());
    }
    return true;
}

bool Settings::save() const
{
    QDir().mkpath(userDataDir());

    QJsonObject root;
    root[QStringLiteral("csgo_path")]  = csgoPath;
    root[QStringLiteral("difficulty")] = difficulty;
    root[QStringLiteral("mode")]       = mode;
    root[QStringLiteral("aim")]        = aim;
    root[QStringLiteral("nades")]      = nades;
    root[QStringLiteral("insecure")]   = insecure;
    root[QStringLiteral("drop_knives_enabled")] = dropKnivesEnabled;
    root[QStringLiteral("drop_knife_bind")]     = dropKnifeBind;

    QJsonArray subs;
    for (int id : dropKnifeSubclasses)
        subs.append(id);
    root[QStringLiteral("drop_knife_subclasses")] = subs;

    QFile file(filePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        file.close();
        return false;
    }
    file.close();
    return true;
}
