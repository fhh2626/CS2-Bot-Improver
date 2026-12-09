#pragma once

#include <QDir>
#include <QString>
#include <QStringList>
#include <QList>

// 后端核心：所有对 CS2 游戏目录的文件操作。
// 每个函数的行为都直接对应可见的文件复制或文本修改，无任何隐藏逻辑。
//
// 机制说明（来自对原版 Panel 的逆向分析与实际文件比对）：
//  - 难度 = 复制 overrides/<档位>/botprofile.vpk 覆盖 overrides/botprofile.vpk
//  - 模式 = 复制 backup/<Online|WithBots>/gameinfo.gi 覆盖 gameinfo.gi
//           WithBots 版本多出两行搜索路径：
//             Game csgo/overrides/botprofile.vpk   (挂载自定义 botprofile)
//             Game csgo/addons/metamod             (加载 metamod 与全部插件)
//  - 规则/预设 = 直接编辑 cfg/my_bot_*_config.cfg 里的键值行
//  - 启动 = 调用 steam.exe -applaunch 730 <参数>，机器人模式带 -insecure
class Backend
{
public:
    Backend() = default;

    // ---------- 目录检测 ----------
    // 扫描注册表与 libraryfolders.vdf，返回所有可能有效的 csgo 目录
    static QStringList detectCsgoCandidates();
    // 校验目录是否为真正的 game/csgo
    static bool isValidCsgoDir(const QString& path);

    void setCsgoPath(const QString& path) { csgoPath_ = QDir::cleanPath(path); }
    QString csgoPath() const { return csgoPath_; }

    // ---------- 文件完整性 ----------
    // 返回缺失文件的相对路径列表；空列表表示完整
    QStringList missingFiles() const;
    // 必需文件清单（与原版 Panel 逆向提取的列表一致）
    static const QStringList& requiredFiles();

    // ---------- 模式 ----------
    enum class Mode { Online, Bots, Modified, Missing };
    Mode currentMode() const;
    static QString modeDisplayName(Mode m);
    bool applyMode(bool bots, QString* error = nullptr);

    // ---------- 难度 ----------
    enum class Difficulty { Low, Medium, High, Unknown, Missing };
    Difficulty currentDifficulty() const;
    static QString difficultyName(Difficulty d);
    bool applyDifficulty(const QString& level, QString* error = nullptr); // Low/Medium/High

    // ---------- 预设（写入三个 my_bot 配置文件） ----------
    static QStringList botConfigRelPaths(); // cfg/my_bot_normal_config.cfg 等
    bool applyAim(const QString& value, QString* error = nullptr);   // head/mixed/body
    bool applyNades(const QString& value, QString* error = nullptr); // off/less/normal/more/max
    // 从 my_bot_normal_config.cfg 读取当前值；找不到返回空串
    QString readCfgValue(const QString& key) const;

    // ---------- 规则 ----------
    struct Rules {
        bool overtime = true;
        bool friendlyFire = false;
        bool boosting = false;
        bool bhop = false;
        int  c4Timer = 50;
        double molotovMultiplier = 0.5;
    };
    Rules currentRules() const;
    bool applyRules(const Rules& rules, QString* error = nullptr);

    // ---------- 掉刀 ----------
    bool applyDropKnives(bool enabled, const QString& bindKey,
                         const QList<int>& subclasses, QString* error = nullptr);
    // 读取当前的掉刀设置；enabled 为 false 表示没有找到 bind 行
    bool readDropKnives(bool& enabled, QString& bindKey, QList<int>& subclasses) const;

    // ---------- 人机饰品 ----------
    bool cosmeticsEnabled() const;  // BotRandomizer 处于启用状态
    bool setCosmeticsEnabled(bool on, QString* error = nullptr);
    bool profilesEnabled() const;   // BotHider 处于启用状态
    bool setProfilesEnabled(bool on, QString* error = nullptr);

    // ---------- 启动 ----------
    static bool isCs2Running();
    bool launchCs2(bool insecure, QString* error = nullptr) const;
    QString steamExePath() const;

    // ---------- 备份 ----------
    // 首次修改某文件前，把原始内容镜像复制到 userdata/backups 下
    bool backupFileOnce(const QString& absPath) const;
    // 恢复所有已备份文件（规则/配置重置）
    int restoreAllBackups();
    bool hasBackups() const;

private:
    QString csgoPath_;

    QString absPath(const QString& rel) const { return csgoPath_ + '/' + rel; }

    static bool copyFileOverwrite(const QString& src, const QString& dst, QString* error);
    static QByteArray sha256OfFile(const QString& path, bool* ok = nullptr);
};
