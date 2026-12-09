#include "Backend.h"

#include "CfgFile.h"
#include "Settings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QTextStream>

// ═══════════════════════════════════════════════════════════
//  目录检测
// ═══════════════════════════════════════════════════════════

bool Backend::isValidCsgoDir(const QString& path)
{
    // 真正的 game/csgo 目录必须包含 gameinfo.gi 和 bin 目录
    return QFile::exists(path + QStringLiteral("/gameinfo.gi"))
        && QDir(path + QStringLiteral("/bin")).exists();
}

QStringList Backend::detectCsgoCandidates()
{
    QStringList steamRoots;

    // 1. 注册表中的 Steam 安装路径
    const QStringList regKeys = {
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Valve\\Steam"),
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Valve\\Steam"),
        QStringLiteral("HKEY_CURRENT_USER\\SOFTWARE\\Valve\\Steam"),
    };
    for (const QString& key : regKeys) {
        QSettings reg(key, QSettings::NativeFormat);
        const QString p = reg.value(QStringLiteral("InstallPath")).toString();
        if (!p.isEmpty() && QDir(p).exists())
            steamRoots << QDir::cleanPath(p);
        const QString sp = reg.value(QStringLiteral("SteamPath")).toString();
        if (!sp.isEmpty() && QDir(sp).exists())
            steamRoots << QDir::cleanPath(sp);
    }

    // 2. 常见的默认安装目录
    const QStringList defaults = {
        QStringLiteral("C:/Program Files (x86)/Steam"),
        QStringLiteral("C:/Program Files/Steam"),
        QStringLiteral("D:/Program Files (x86)/Steam"),
        QStringLiteral("D:/Steam"),
        QStringLiteral("E:/Program Files (x86)/Steam"),
        QStringLiteral("E:/Steam"),
    };
    for (const QString& d : defaults) {
        if (QDir(d).exists())
            steamRoots << d;
    }
    steamRoots.removeDuplicates();

    // 3. 解析每个 Steam 库的 libraryfolders.vdf，收集所有库路径
    QStringList libraries;
    for (const QString& root : steamRoots) {
        libraries << root;
        const QString vdfPath = root + QStringLiteral("/steamapps/libraryfolders.vdf");
        QFile f(vdfPath);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QString content = QString::fromUtf8(f.readAll());
            // 提取所有 "path" 字段的值
            static const QRegularExpression re(QStringLiteral("\"path\"\\s+\"([^\"]+)\""));
            auto it = re.globalMatch(content);
            while (it.hasNext()) {
                QString libPath = it.next().captured(1);
                libPath.replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
                libPath = QDir::cleanPath(libPath);
                if (QDir(libPath).exists())
                    libraries << libPath;
            }
        }
    }
    libraries.removeDuplicates();

    // 4. 在每个库中寻找 CS2
    QStringList results;
    for (const QString& lib : libraries) {
        const QString candidate = lib + QStringLiteral(
            "/steamapps/common/Counter-Strike Global Offensive/game/csgo");
        if (isValidCsgoDir(candidate))
            results << QDir::cleanPath(candidate);
    }
    // 大小写不敏感地去重（Windows 路径不区分大小写）
    QStringList deduped;
    for (const QString& r : results) {
        bool dup = false;
        for (const QString& existing : deduped) {
            if (existing.compare(r, Qt::CaseInsensitive) == 0) {
                dup = true;
                break;
            }
        }
        if (!dup)
            deduped << r;
    }
    return deduped;
}

// ═══════════════════════════════════════════════════════════
//  文件完整性
// ═══════════════════════════════════════════════════════════

const QStringList& Backend::requiredFiles()
{
    // 与原版 Panel.exe 二进制中提取的校验清单一致
    static const QStringList files = {
        QStringLiteral("addons/BotController/bin/win64/BotController.dll"),
        QStringLiteral("addons/BotHider/bin/win64/BotHider.dll"),
        QStringLiteral("addons/BotVision/bin/win64/BotVision.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/BotAI/BotAI.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/BotAimImprover/BotAimImprover.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/BotBuy/BotBuy.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/BotControllerImpl/BotControllerImpl.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/BotHiderImpl/BotHiderImpl.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/BotRandomizer/BotRandomizer.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/BotState/BotState.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/NadeSystem/NadeSystem.dll"),
        QStringLiteral("addons/counterstrikesharp/plugins/RoundDamageRecap/RoundDamageRecap.dll"),
        QStringLiteral("addons/metamod/BotController.vdf"),
        QStringLiteral("addons/metamod/BotHider.vdf"),
        QStringLiteral("addons/metamod/BotVision.vdf"),
        QStringLiteral("backup/Online/gameinfo.gi"),
        QStringLiteral("backup/WithBots/gameinfo.gi"),
        QStringLiteral("cfg/bot_buy.cfg"),
        QStringLiteral("cfg/my_bot_ffa_config.cfg"),
        QStringLiteral("cfg/my_bot_normal_config.cfg"),
        QStringLiteral("cfg/my_bot_rush_config.cfg"),
        QStringLiteral("gameinfo.gi"),
        QStringLiteral("overrides/Low/botprofile.vpk"),
        QStringLiteral("overrides/Medium/botprofile.vpk"),
        QStringLiteral("overrides/High/botprofile.vpk"),
    };
    return files;
}

QStringList Backend::missingFiles() const
{
    QStringList missing;
    if (csgoPath_.isEmpty())
        return requiredFiles();
    for (const QString& rel : requiredFiles()) {
        if (QFile::exists(absPath(rel)))
            continue;
        // 用户主动禁用插件时插件目录被改名为 <名>_disabled，目录整体结构保留。
        // 这是面板的正常状态而不是文件缺失：逐级把路径中的任一目录组件
        // 替换为 <组件>_disabled 后文件存在，即视为完整
        const QStringList parts = rel.split(QLatin1Char('/'));
        bool disabledVariantExists = false;
        for (int i = 0; i + 1 < parts.size() && !disabledVariantExists; ++i) {
            QStringList variant = parts;
            variant[i] += QStringLiteral("_disabled");
            if (QFile::exists(absPath(variant.join(QLatin1Char('/')))))
                disabledVariantExists = true;
        }
        if (!disabledVariantExists)
            missing << rel;
    }
    return missing;
}

// ═══════════════════════════════════════════════════════════
//  通用文件操作
// ═══════════════════════════════════════════════════════════

bool Backend::copyFileOverwrite(const QString& src, const QString& dst, QString* error)
{
    if (!QFile::exists(src)) {
        if (error) *error = QStringLiteral("源文件不存在: ") + src;
        return false;
    }
    // 先复制到同目录临时文件，成功后再替换目标。
    // 任何一步失败都不会破坏现有目标文件。
    const QString tmp = dst + QStringLiteral(".tmpcopy");
    if (QFile::exists(tmp))
        QFile::remove(tmp);
    if (!QFile::copy(src, tmp)) {
        if (error) *error = QStringLiteral("复制失败: ") + src;
        return false;
    }
    if (QFile::exists(dst) && !QFile::remove(dst)) {
        QFile::remove(tmp);
        if (error) *error = QStringLiteral("无法替换目标文件（可能被占用）: ") + dst;
        return false;
    }
    if (!QFile::rename(tmp, dst)) {
        // rename 失败时临时文件还在，尝试用复制+删除兜底
        if (!QFile::copy(tmp, dst)) {
            if (error) *error = QStringLiteral("写入目标文件失败: ") + dst;
            return false;
        }
        QFile::remove(tmp);
    }
    return true;
}

QByteArray Backend::sha256OfFile(const QString& path, bool* ok)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (ok) *ok = false;
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(&f);
    if (ok) *ok = true;
    return hash.result();
}

bool Backend::backupFileOnce(const QString& absPath) const
{
    // 目标文件不存在时没有什么可备份，视为备份步骤已成功，
    // 否则首次切换难度/模式（目标文件尚未生成）会被永久阻止
    if (!QFile::exists(absPath))
        return true;

    // 把绝对路径镜像到备份目录，盘符冒号替换为字母文件夹
    QString mirrored = QDir::cleanPath(absPath);
    mirrored.replace(QStringLiteral(":/"), QStringLiteral("/"));
    const QString backupPath = Settings::backupRootDir() + '/' + mirrored;

    // 只在首次修改前备份，保留最原始的版本
    if (QFile::exists(backupPath))
        return true;

    QDir().mkpath(QFileInfo(backupPath).absolutePath());
    return QFile::copy(absPath, backupPath);
}

int Backend::restoreAllBackups()
{
    int restored = 0;
    const QDir backupRoot(Settings::backupRootDir());
    if (!backupRoot.exists())
        return 0;

    // 备份目录按镜像路径存储，需要重建原始绝对路径
    // 结构: backups/<盘符>/<原始路径...>
    const QStringList drives = backupRoot.entryList(
        QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString& drive : drives) {
        const QString driveRoot = Settings::backupRootDir() + '/' + drive;
        QDirIterator it(driveRoot, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            const QString backupFile = it.filePath();
            QString rel = backupFile.mid(driveRoot.length() + 1);
            const QString originalPath = drive + QStringLiteral(":/") + rel;
            if (QFile::exists(backupFile)) {
                // 目标父目录可能不存在（重装过游戏等），先创建
                QDir().mkpath(QFileInfo(originalPath).absolutePath());
                if (copyFileOverwrite(backupFile, originalPath, nullptr))
                    ++restored;
            }
        }
    }
    return restored;
}

bool Backend::hasBackups() const
{
    const QDir backupRoot(Settings::backupRootDir());
    if (!backupRoot.exists())
        return false;
    QDirIterator it(Settings::backupRootDir(), QDir::Files, QDirIterator::Subdirectories);
    return it.hasNext();
}

// ═══════════════════════════════════════════════════════════
//  模式切换
// ═══════════════════════════════════════════════════════════

Backend::Mode Backend::currentMode() const
{
    const QString activePath = absPath(QStringLiteral("gameinfo.gi"));
    if (!QFile::exists(activePath))
        return Mode::Missing;

    // 先与两份备份做哈希比对
    bool okA = false, okO = false, okB = false;
    const QByteArray activeHash = sha256OfFile(activePath, &okA);
    const QByteArray onlineHash = sha256OfFile(
        absPath(QStringLiteral("backup/Online/gameinfo.gi")), &okO);
    const QByteArray botsHash = sha256OfFile(
        absPath(QStringLiteral("backup/WithBots/gameinfo.gi")), &okB);

    if (okA && okO && activeHash == onlineHash)
        return Mode::Online;
    if (okA && okB && activeHash == botsHash)
        return Mode::Bots;

    // 与备份都不一致（例如 CS2 更新覆盖了文件），
    // 退化为扫描 metamod 搜索路径来判定实际加载状态：
    // 有该行插件才会加载（机器人模式），没有则插件全部不加载，
    // 功能上就是联机模式，与文件为何不一致无关。
    QFile f(activePath);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        // 逐行解析而不是简单子串扫描：
        // 被注释掉的行（// Game ...）不代表加载，指向改名目录的也不算
        QTextStream in(&f);
        static const QRegularExpression metamodRe(
            QStringLiteral("^\\s*Game\\s+csgo/addons/metamod\\s*$"));
        while (!in.atEnd()) {
            const QString line = in.readLine();
            if (metamodRe.match(line).hasMatch())
                return Mode::Bots;
        }
        return Mode::Online;
    }
    return Mode::Modified;
}

QString Backend::modeDisplayName(Mode m)
{
    switch (m) {
    case Mode::Online:   return QStringLiteral("联机模式");
    case Mode::Bots:     return QStringLiteral("机器人模式");
    case Mode::Modified: return QStringLiteral("已修改/非预期");
    case Mode::Missing:  return QStringLiteral("缺失");
    }
    return {};
}

bool Backend::applyMode(bool bots, QString* error)
{
    const QString rel = bots ? QStringLiteral("backup/WithBots/gameinfo.gi")
                             : QStringLiteral("backup/Online/gameinfo.gi");
    const QString src = absPath(rel);
    const QString dst = absPath(QStringLiteral("gameinfo.gi"));

    if (!QFile::exists(src)) {
        if (error) *error = QStringLiteral("缺少备份文件: ") + rel;
        return false;
    }

    if (!backupFileOnce(dst)) {
        if (error) *error = QStringLiteral("备份失败，已中止修改: ") + dst;
        return false;
    }
    if (!copyFileOverwrite(src, dst, error))
        return false;
    return true;
}

// ═══════════════════════════════════════════════════════════
//  难度切换
// ═══════════════════════════════════════════════════════════

QString Backend::difficultyName(Difficulty d)
{
    switch (d) {
    case Difficulty::Low:     return QStringLiteral("Low");
    case Difficulty::Medium:  return QStringLiteral("Medium");
    case Difficulty::High:    return QStringLiteral("High");
    case Difficulty::Unknown: return QStringLiteral("未知");
    case Difficulty::Missing: return QStringLiteral("缺失");
    }
    return {};
}

Backend::Difficulty Backend::currentDifficulty() const
{
    const QString activePath = absPath(QStringLiteral("overrides/botprofile.vpk"));
    if (!QFile::exists(activePath))
        return Difficulty::Missing;

    bool okActive = false;
    const QByteArray activeHash = sha256OfFile(activePath, &okActive);
    if (!okActive)
        return Difficulty::Unknown;

    struct Variant { Difficulty level; const char* rel; };
    const Variant variants[] = {
        { Difficulty::Low,    "overrides/Low/botprofile.vpk" },
        { Difficulty::Medium, "overrides/Medium/botprofile.vpk" },
        { Difficulty::High,   "overrides/High/botprofile.vpk" },
    };
    for (const auto& v : variants) {
        bool ok = false;
        const QByteArray h = sha256OfFile(absPath(QString::fromLatin1(v.rel)), &ok);
        if (ok && h == activeHash)
            return v.level;
    }
    return Difficulty::Unknown;
}

bool Backend::applyDifficulty(const QString& level, QString* error)
{
    const QString src = absPath(QStringLiteral("overrides/") + level + QStringLiteral("/botprofile.vpk"));
    const QString dst = absPath(QStringLiteral("overrides/botprofile.vpk"));

    if (!QFile::exists(src)) {
        if (error) *error = QStringLiteral("缺少难度文件: overrides/") + level + QStringLiteral("/botprofile.vpk");
        return false;
    }

    if (!backupFileOnce(dst)) {
        if (error) *error = QStringLiteral("备份失败，已中止修改: ") + dst;
        return false;
    }
    return copyFileOverwrite(src, dst, error);
}

// ═══════════════════════════════════════════════════════════
//  预设与规则（my_bot 配置文件编辑）
// ═══════════════════════════════════════════════════════════

QStringList Backend::botConfigRelPaths()
{
    return {
        QStringLiteral("cfg/my_bot_normal_config.cfg"),
        QStringLiteral("cfg/my_bot_ffa_config.cfg"),
        QStringLiteral("cfg/my_bot_rush_config.cfg"),
    };
}

QString Backend::readCfgValue(const QString& key) const
{
    CfgFile cfg;
    if (!cfg.load(absPath(QStringLiteral("cfg/my_bot_normal_config.cfg"))))
        return {};
    QString v;
    if (!cfg.value(key, &v))
        return {};
    return v;
}

// 对三个 my_bot 配置文件执行同一修改。
// 单个文件失败不中断其余文件（尽量保持同步），最后汇总错误。
// 修改前必须先成功备份，备份失败的文件跳过修改并计入错误。
template<typename EditFn>
static bool applyToBotConfigs(const Backend* backend, const QStringList& relPaths,
                              EditFn edit, QString* error)
{
    QStringList failures;
    for (const QString& rel : relPaths) {
        const QString path = backend->csgoPath() + '/' + rel;
        CfgFile cfg;
        if (!cfg.load(path)) {
            failures << rel + QStringLiteral(" (无法读取)");
            continue;
        }
        if (!backend->backupFileOnce(path)) {
            failures << rel + QStringLiteral(" (备份失败，已跳过)");
            continue;
        }
        edit(cfg);
        if (!cfg.save()) {
            failures << rel + QStringLiteral(" (无法写入)");
            continue;
        }
    }
    if (!failures.isEmpty()) {
        if (error)
            *error = QStringLiteral("部分文件修改失败: ") + failures.join(QStringLiteral(", "));
        return false;
    }
    return true;
}

bool Backend::applyAim(const QString& value, QString* error)
{
    return applyToBotConfigs(this, botConfigRelPaths(),
        [&](CfgFile& cfg) { cfg.set(QStringLiteral("bot_aim"), value); }, error);
}

bool Backend::applyNades(const QString& value, QString* error)
{
    return applyToBotConfigs(this, botConfigRelPaths(),
        [&](CfgFile& cfg) { cfg.set(QStringLiteral("bot_nades"), value); }, error);
}

Backend::Rules Backend::currentRules() const
{
    Rules r;
    CfgFile cfg;
    if (!cfg.load(absPath(QStringLiteral("cfg/my_bot_normal_config.cfg"))))
        return r;

    QString v;
    if (cfg.value(QStringLiteral("mp_overtime_enable"), &v))
        r.overtime = (v != QStringLiteral("0"));
    if (cfg.value(QStringLiteral("mp_friendlyfire"), &v))
        r.friendlyFire = (v != QStringLiteral("0"));
    if (cfg.value(QStringLiteral("sv_standable_normal"), &v))
        r.boosting = (v != QStringLiteral("0"));
    if (cfg.value(QStringLiteral("sv_enablebunnyhopping"), &v))
        r.bhop = (v != QStringLiteral("0"));
    if (cfg.value(QStringLiteral("mp_c4timer"), &v))
        r.c4Timer = v.toInt();
    if (cfg.value(QStringLiteral("inferno_damage"), &v)) {
        // 燃烧瓶基础伤害为 40，倍率 = 当前值 / 40
        bool ok = false;
        const double damage = v.toDouble(&ok);
        if (ok)
            r.molotovMultiplier = damage / 40.0;
    }
    return r;
}

bool Backend::applyRules(const Rules& rules, QString* error)
{
    // 燃烧瓶伤害倍率：基准伤害 40 按倍率缩放。
    // 保留浮点精度（原版配置使用 20.000000 格式），整数倍率结果自然显示为整数
    const double damage = 40.0 * rules.molotovMultiplier;
    const QString damageStr = QString::number(damage, 'f', 6);
    return applyToBotConfigs(this, botConfigRelPaths(),
        [&](CfgFile& cfg) {
            // 不存在的基础键插入到文件顶部，与原版 Panel 的写入位置一致
            cfg.set(QStringLiteral("mp_overtime_enable"),
                    rules.overtime ? QStringLiteral("1") : QStringLiteral("0"), false);
            cfg.set(QStringLiteral("mp_friendlyfire"),
                    rules.friendlyFire ? QStringLiteral("1") : QStringLiteral("0"), true);
            cfg.set(QStringLiteral("sv_enablebunnyhopping"),
                    rules.bhop ? QStringLiteral("1") : QStringLiteral("0"), true);
            cfg.set(QStringLiteral("sv_autobunnyhopping"),
                    rules.bhop ? QStringLiteral("1") : QStringLiteral("0"), true);
            // 搭人梯（站在队友头上）：sv_standable_normal 控制
            cfg.set(QStringLiteral("sv_standable_normal"),
                    rules.boosting ? QStringLiteral("1") : QStringLiteral("0"), false);
            cfg.set(QStringLiteral("mp_c4timer"),
                    QString::number(rules.c4Timer), false);
            cfg.set(QStringLiteral("inferno_damage"), damageStr, false);
            cfg.set(QStringLiteral("inferno_damage_ct"), damageStr, false);
        }, error);
}

// ═══════════════════════════════════════════════════════════
//  掉刀
// ═══════════════════════════════════════════════════════════

bool Backend::readDropKnives(bool& enabled, QString& bindKey, QList<int>& subclasses) const
{
    enabled = false;
    CfgFile cfg;
    if (!cfg.load(absPath(QStringLiteral("cfg/my_bot_normal_config.cfg"))))
        return false;

    // 查找 bind <键> "subclass_create xxx;subclass_create yyy;..." 行。
    // 键的引号必须成对，多个命令之间必须分号分隔（仅末尾分号可选），
    // 分号后允许空格，允许行尾注释。
    // cfg 顺序执行，重复出现时以最后一处为生效值，遍历取最后一处。
    static const QRegularExpression re(
        QStringLiteral("^\\s*bind\\s+(?:\"([^\"\\s]+)\"|([^\"\\s]+))\\s+\"((?:subclass_create\\s+\\d+)(?:\\s*;\\s*subclass_create\\s+\\d+)*\\s*;?)\"\\s*(?://.*)?$"));
    for (const QString& line : cfg.lines()) {
        const QRegularExpressionMatch m = re.match(line);
        if (!m.hasMatch())
            continue;
        enabled = true;
        bindKey = m.captured(1).isEmpty() ? m.captured(2) : m.captured(1);
        subclasses.clear();
        static const QRegularExpression idRe(QStringLiteral("subclass_create\\s+(\\d+)"));
        auto it = idRe.globalMatch(m.captured(3));
        while (it.hasNext())
            subclasses.append(it.next().captured(1).toInt());
    }
    return true;
}

bool Backend::applyDropKnives(bool enabled, const QString& bindKey,
                              const QList<int>& subclasses, QString* error)
{
    // 空列表不可能产生有效绑定，按禁用处理，避免写出 bind <键> "" 垃圾行
    const bool effectiveEnabled = enabled && !subclasses.isEmpty();

    // 生成 bind 行内容
    QStringList parts;
    for (int id : subclasses)
        parts << QStringLiteral("subclass_create %1").arg(id);
    const QString bindLine = QStringLiteral("bind %1 \"%2\"")
        .arg(bindKey, parts.join(';'));

    // 与读取一致的匹配：键的引号必须成对，分号分隔，允许行尾注释
    static const QRegularExpression re(
        QStringLiteral("^\\s*bind\\s+(?:\"[^\"\\s]+\"|[^\"\\s]+)\\s+\"(?:subclass_create\\s+\\d+)(?:\\s*;\\s*subclass_create\\s+\\d+)*\\s*;?\"\\s*(?://.*)?$"));

    return applyToBotConfigs(this, botConfigRelPaths(),
        [&](CfgFile& cfg) {
            // 删除所有既有的掉刀 bind 行（包括重复行和带注释的变体），
            // 需要启用时再插入唯一的一行，保证不产生重复绑定
            QStringList& lines = cfg.lines();
            for (int i = lines.size() - 1; i >= 0; --i) {
                if (re.match(lines[i]).hasMatch())
                    lines.removeAt(i);
            }
            // 需要启用时，在 mp_drop_knife_enable 之后插入唯一的一行
            if (effectiveEnabled) {
                int insertPos = lines.size();
                for (int i = 0; i < lines.size(); ++i) {
                    if (lines[i].startsWith(QStringLiteral("mp_drop_knife_enable"))) {
                        insertPos = i + 1;
                        break;
                    }
                }
                lines.insert(insertPos, bindLine);
            }
        }, error);
}

// ═══════════════════════════════════════════════════════════
//  人机饰品
// ═══════════════════════════════════════════════════════════

bool Backend::cosmeticsEnabled() const
{
    return QDir(absPath(QStringLiteral("addons/counterstrikesharp/plugins/BotRandomizer"))).exists();
}

bool Backend::setCosmeticsEnabled(bool on, QString* error)
{
    const QString activePath  = absPath(QStringLiteral("addons/counterstrikesharp/plugins/BotRandomizer"));
    const QString disabledPath = activePath + QStringLiteral("_disabled");

    // 在任何外部可见修改之前，先完成 core.json 的全部校验与备份，
    // 避免目录已改名而 core.json 未同步的半完成状态
    const QString corePath = absPath(QStringLiteral("addons/counterstrikesharp/configs/core.json"));
    QFile f(corePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = QStringLiteral("无法读取 core.json，未做任何修改");
        return false;
    }
    QString content = QString::fromUtf8(f.readAll());
    f.close();

    const QString target = on ? QStringLiteral("false") : QStringLiteral("true");
    const QRegularExpression keyRe(
        QStringLiteral("\"FollowCS2ServerGuidelines\"\\s*:\\s*(true|false)"));
    const QRegularExpressionMatch keyMatch = keyRe.match(content);
    if (!keyMatch.hasMatch()) {
        if (error) *error = QStringLiteral("core.json 中找不到 FollowCS2ServerGuidelines 键，未做任何修改");
        return false;
    }

    if (!backupFileOnce(corePath)) {
        if (error) *error = QStringLiteral("core.json 备份失败，未做任何修改");
        return false;
    }

    // 第一步：重命名插件目录（如果当前状态不是目标状态）
    const bool currentlyOn = QDir(activePath).exists();
    bool renamed = false;
    if (currentlyOn != on) {
        const QString src = on ? disabledPath : activePath;
        const QString dst = on ? activePath : disabledPath;
        if (!QDir().rename(src, dst)) {
            if (error) *error = QStringLiteral("重命名失败: ") + src;
            return false;
        }
        renamed = true;
    }

    // 第二步：同步 core.json（即使目录状态原本就一致，
    // 也要修复之前可能遗留的不同步）
    if (keyMatch.captured(1) != target) {
        content.replace(keyRe, QStringLiteral("\"FollowCS2ServerGuidelines\": ") + target);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            // 写回失败时回滚目录重命名，避免半完成状态
            if (renamed) {
                const QString src = on ? activePath : disabledPath;
                const QString dst = on ? disabledPath : activePath;
                QDir().rename(src, dst);
            }
            if (error) *error = QStringLiteral("无法写回 core.json，已回滚插件目录改动");
            return false;
        }
        const QByteArray bytes = content.toUtf8();
        if (f.write(bytes) != bytes.size()) {
            f.close();
            if (renamed) {
                const QString src = on ? activePath : disabledPath;
                const QString dst = on ? disabledPath : activePath;
                QDir().rename(src, dst);
            }
            if (error) *error = QStringLiteral("core.json 写入不完整，已回滚插件目录改动");
            return false;
        }
        f.close();
    }
    return true;
}

bool Backend::profilesEnabled() const
{
    return QDir(absPath(QStringLiteral("addons/BotHider"))).exists();
}

bool Backend::setProfilesEnabled(bool on, QString* error)
{
    const QString activePath  = absPath(QStringLiteral("addons/BotHider"));
    const QString disabledPath = activePath + QStringLiteral("_disabled");

    const bool currentlyOn = QDir(activePath).exists();
    if (currentlyOn == on)
        return true;

    const QString src = on ? disabledPath : activePath;
    const QString dst = on ? activePath : disabledPath;

    if (!QDir().rename(src, dst)) {
        if (error) *error = QStringLiteral("重命名失败: ") + src;
        return false;
    }
    return true;
}

// ═══════════════════════════════════════════════════════════
//  启动
// ═══════════════════════════════════════════════════════════

bool Backend::isCs2Running()
{
    QProcess proc;
    proc.start(QStringLiteral("tasklist"),
               {QStringLiteral("/FI"), QStringLiteral("IMAGENAME eq cs2.exe"),
                QStringLiteral("/NH")});
    proc.waitForFinished(3000);
    const QString out = QString::fromLocal8Bit(proc.readAllStandardOutput());
    return out.contains(QStringLiteral("cs2.exe"), Qt::CaseInsensitive);
}

QString Backend::steamExePath() const
{
    // csgo 路径结构: <Steam>/steamapps/common/Counter-Strike Global Offensive/game/csgo
    // 向上五级即 Steam 根目录
    if (!csgoPath_.isEmpty()) {
        QDir dir(csgoPath_);
        for (int i = 0; i < 5 && dir.cdUp(); ++i) {}
        const QString exe = QDir::cleanPath(dir.absolutePath() + QStringLiteral("/steam.exe"));
        if (QFile::exists(exe))
            return exe;
    }
    // 回退：注册表
    QSettings reg(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Valve\\Steam"),
                  QSettings::NativeFormat);
    const QString p = reg.value(QStringLiteral("InstallPath")).toString();
    if (!p.isEmpty() && QFile::exists(p + QStringLiteral("/steam.exe")))
        return QDir::cleanPath(p + QStringLiteral("/steam.exe"));
    return {};
}

bool Backend::launchCs2(bool insecure, QString* error) const
{
    const QString steam = steamExePath();
    if (steam.isEmpty()) {
        if (error) *error = QStringLiteral("找不到 steam.exe");
        return false;
    }

    QStringList args = {QStringLiteral("-applaunch"), QStringLiteral("730")};
    if (insecure)
        args << QStringLiteral("-insecure");

    if (!QProcess::startDetached(steam, args)) {
        if (error) *error = QStringLiteral("启动 Steam 失败");
        return false;
    }
    return true;
}
