#pragma once

#include <QString>
#include <QJsonObject>

// 程序自身的配置，使用 JSON 存储在程序目录下的 userdata/config.json，
// 完全便携，所有数据都在项目文件夹内。
class Settings
{
public:
    static Settings& instance();

    bool load();
    bool save() const;

    QString csgoPath;
    QString difficulty;   // Low / Medium / High，空为未设置
    QString mode;         // online / bots
    QString aim;          // head / mixed / body，空为未设置
    QString nades;        // off / less / normal / more / max
    bool    insecure = true;
    bool    dropKnivesEnabled = true;
    QString dropKnifeBind = QStringLiteral("\\");
    // 默认包含全部 20 种刀，无论配置文件是否存在都生效
    QList<int> dropKnifeSubclasses = {500, 503, 505, 506, 507, 508, 509, 512, 514, 515,
                                      516, 517, 518, 519, 520, 521, 522, 523, 525, 526};

    // 用户数据目录（程序目录/userdata）
    static QString userDataDir();
    // 备份根目录（程序目录/userdata/backups）
    static QString backupRootDir();

private:
    Settings() = default;
    QString filePath() const;
};
