#include <QApplication>
#include <QFile>
#include <QTextStream>
#include "ui/MainWindow.h"
#include "core/Backend.h"
#include "core/Settings.h"

// 无界面自检模式：--selftest <输出文件> [csgo目录] [--write]
// 对指定的 CS2 目录跑一遍后端检测逻辑，把结果写入文本文件。
// 加 --write 时会额外执行全部写入操作（难度/模式/规则/预设/掉刀），
// 用于在沙盒副本上验证写入行为，不会碰真实安装。
static int runSelfTest(const QString& outPath, const QString& forcedPath, bool testWrites)
{
    Backend backend;

    const QStringList candidates = Backend::detectCsgoCandidates();
    QString path = forcedPath;
    if (path.isEmpty()) {
        path = Settings::instance().csgoPath;
        if (path.isEmpty() && !candidates.isEmpty())
            path = candidates.first();
    }

    // 写入测试只允许作用于显式指定的目录，否则拒绝执行。
    // 缺省回退到真实安装时使用 --write 会造成真实游戏配置被改写。
    if (testWrites && forcedPath.isEmpty()) {
        QFile out(outPath);
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            out.write("refused: --write requires an explicit sandbox csgo path argument\n");
        }
        return 3;
    }

    backend.setCsgoPath(path);

    if (testWrites) {
        QString err;
        backend.applyNades(QStringLiteral("more"), &err);
        backend.applyAim(QStringLiteral("head"), &err);
        Backend::Rules r;
        r.overtime = false; r.friendlyFire = true; r.boosting = true;
        r.bhop = true; r.c4Timer = 35; r.molotovMultiplier = 1.0;
        backend.applyRules(r, &err);
        backend.applyDropKnives(true, QStringLiteral("n"), {500, 507, 515}, &err);
        backend.applyDifficulty(QStringLiteral("High"), &err);
        backend.applyMode(false, &err); // 切联机
    }

    QString report;
    QTextStream ts(&report);

    ts << "=== CS2BotPanel self-test ===\n\n";
    ts << "candidates: " << candidates.join(" | ") << "\n";
    ts << "selected path: " << path << "\n";
    ts << "valid dir: " << (Backend::isValidCsgoDir(path) ? "yes" : "no") << "\n\n";

    const QStringList missing = backend.missingFiles();
    ts << "missing files: " << missing.size() << "\n";
    for (const QString& f : missing)
        ts << "  - " << f << "\n";
    ts << "\n";

    ts << "mode: " << Backend::modeDisplayName(backend.currentMode()) << "\n";
    ts << "difficulty: " << Backend::difficultyName(backend.currentDifficulty()) << "\n\n";

    ts << "cfg bot_nades: [" << backend.readCfgValue(QStringLiteral("bot_nades")) << "]\n";
    ts << "cfg bot_aim: [" << backend.readCfgValue(QStringLiteral("bot_aim")) << "]\n";
    ts << "cfg mp_friendlyfire: " << backend.readCfgValue(QStringLiteral("mp_friendlyfire")) << "\n";
    ts << "cfg mp_c4timer: " << backend.readCfgValue(QStringLiteral("mp_c4timer")) << "\n";
    ts << "cfg inferno_damage: " << backend.readCfgValue(QStringLiteral("inferno_damage")) << "\n\n";

    const Backend::Rules rules = backend.currentRules();
    ts << "rules: overtime=" << rules.overtime
       << " ff=" << rules.friendlyFire
       << " boost=" << rules.boosting
       << " bhop=" << rules.bhop
       << " c4=" << rules.c4Timer
       << " molotov=" << rules.molotovMultiplier << "\n\n";

    bool dropEnabled = false;
    QString dropKey;
    QList<int> subs;
    backend.readDropKnives(dropEnabled, dropKey, subs);
    ts << "drop knives: enabled=" << dropEnabled << " key=" << dropKey
       << " count=" << subs.size() << "\n";
    ts << "first ids: ";
    for (int i = 0; i < qMin(5, subs.size()); ++i)
        ts << subs[i] << ' ';
    ts << "\n\n";

    ts << "cosmetics enabled: " << backend.cosmeticsEnabled() << "\n";
    ts << "profiles enabled: " << backend.profilesEnabled() << "\n";
    ts << "steam.exe: " << backend.steamExePath() << "\n";
    ts << "cs2 running: " << Backend::isCs2Running() << "\n";

    QFile out(outPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text))
        return 2;
    out.write(report.toUtf8());
    return 0;
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("CS2BotPanel"));

    Settings::instance().load();

    const QStringList args = QCoreApplication::arguments();
    const int selfTestIdx = args.indexOf(QStringLiteral("--selftest"));
    if (selfTestIdx >= 0) {
        // 输出路径与 csgo 目录参数都必须跳过以 -- 开头的选项
        QString out = QStringLiteral("selftest.txt");
        QString forced;
        int positional = 0;
        for (int i = selfTestIdx + 1; i < args.size(); ++i) {
            const QString& a = args[i];
            if (a.startsWith(QLatin1String("--")))
                continue;
            if (positional == 0)
                out = a;
            else if (positional == 1)
                forced = a;
            ++positional;
        }
        const bool testWrites = args.contains(QStringLiteral("--write"));
        return runSelfTest(out, forced, testWrites);
    }

    MainWindow window;
    window.show();

    return app.exec();
}
