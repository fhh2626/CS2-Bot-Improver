#include "MainWindow.h"

#include "../core/Settings.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

// 20 种刀的 subclass id 与中文名
static const QList<QPair<int, QString>>& knifeCatalog()
{
    static const QList<QPair<int, QString>> catalog = {
        {500, QStringLiteral("刺刀")},         {503, QStringLiteral("经典刀")},
        {505, QStringLiteral("折叠刀")},       {506, QStringLiteral("穿肠刀")},
        {507, QStringLiteral("爪子刀")},       {508, QStringLiteral("M9 刺刀")},
        {509, QStringLiteral("猎杀者匕首")},   {512, QStringLiteral("弯刀")},
        {514, QStringLiteral("鲍伊猎刀")},     {515, QStringLiteral("蝴蝶刀")},
        {516, QStringLiteral("暗影双匕")},     {517, QStringLiteral("系绳匕首")},
        {518, QStringLiteral("求生匕首")},     {519, QStringLiteral("熊刀")},
        {520, QStringLiteral("折刀")},         {521, QStringLiteral("流浪者匕首")},
        {522, QStringLiteral("短剑")},         {523, QStringLiteral("锯齿爪刀")},
        {525, QStringLiteral("骷髅匕首")},     {526, QStringLiteral("廓尔喀刀")},
    };
    return catalog;
}

// 不使用自定义样式表：控件全部由 Windows 系统主题绘制，保持原生观感

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("CS2 Bot 控制面板 (C++ 开源版)"));
    // 不手动设置窗口尺寸，由 Qt 根据布局内容自动计算

    Settings::instance().load();
    backend_.setCsgoPath(Settings::instance().csgoPath);

    buildUi();

    // 首次启动且未配置目录时自动检测
    if (backend_.csgoPath().isEmpty() || !Backend::isValidCsgoDir(backend_.csgoPath())) {
        const QStringList candidates = Backend::detectCsgoCandidates();
        if (!candidates.isEmpty())
            setCsgoPath(candidates.first());
    }

    refreshAll();

    // 初始尺寸一次性贴合内容，之后用户可自由调整
    adjustSize();
}

// ═══════════════════════════════════════════════════════════
//  UI 搭建
// ═══════════════════════════════════════════════════════════

QButtonGroup* MainWindow::makeSegmented(QWidget* parent, const QStringList& labels,
                                        QObject* receiver, void (MainWindow::*slot)(int))
{
    auto* group = new QButtonGroup(parent);
    auto* layout = qobject_cast<QHBoxLayout*>(parent->layout());
    for (int i = 0; i < labels.size(); ++i) {
        auto* btn = new QPushButton(labels[i], parent);
        btn->setCheckable(true);
        btn->setAutoExclusive(true);
        group->addButton(btn, i);
        if (layout)
            layout->addWidget(btn);
    }
    connect(group, &QButtonGroup::idClicked, receiver,
            [this, slot](int id) { (this->*slot)(id); });
    return group;
}

void MainWindow::buildUi()
{
    // 不用滚动区，直接布局到中央控件，尺寸交给 Qt 默认调节
    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);

    // ── 游戏目录 ─────────────────────────────
    auto* dirBox = new QGroupBox(QStringLiteral("游戏目录"), central);
    auto* dirLayout = new QVBoxLayout(dirBox);
    auto* dirRow = new QHBoxLayout;
    pathEdit_ = new QLineEdit(dirBox);
    pathEdit_->setPlaceholderText(QStringLiteral("game/csgo 目录路径"));
    pathEdit_->setReadOnly(true);
    // 路径文本很长，但不能让它决定窗口宽度：
    // Ignored 策略让布局忽略它的尺寸提示，挤不出按钮的问题随之消失
    pathEdit_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    auto* browseBtn = new QPushButton(QStringLiteral("浏览"), dirBox);
    connect(browseBtn, &QPushButton::clicked, this, &MainWindow::onBrowseDirectory);
    auto* validateBtn = new QPushButton(QStringLiteral("验证文件"), dirBox);
    connect(validateBtn, &QPushButton::clicked, this, &MainWindow::onValidate);
    dirRow->addWidget(pathEdit_, 1);
    dirRow->addWidget(browseBtn);
    dirRow->addWidget(validateBtn);
    dirLayout->addLayout(dirRow);
    dirStatus_ = new QLabel(dirBox);
    dirLayout->addWidget(dirStatus_);
    root->addWidget(dirBox);

    // ── 模式与启动 ───────────────────────────
    auto* modeBox = new QGroupBox(QStringLiteral("模式"), central);
    auto* modeLayout = new QVBoxLayout(modeBox);
    auto* modeBtnHolder = new QWidget(modeBox);
    auto* modeBtnLayout = new QHBoxLayout(modeBtnHolder);
    modeBtnLayout->setContentsMargins(0, 0, 0, 0);
    modeGroup_ = makeSegmented(modeBtnHolder,
        {QStringLiteral("联机模式"), QStringLiteral("机器人模式")}, this, &MainWindow::onModeClicked);
    modeBtnLayout->addStretch();
    auto* launchBtn = new QPushButton(QStringLiteral("启动 CS2"), modeBtnHolder);
    launchBtn->setDefault(true);
    connect(launchBtn, &QPushButton::clicked, this, &MainWindow::onLaunch);
    modeBtnLayout->addWidget(launchBtn);
    modeLayout->addWidget(modeBtnHolder);
    modeStatus_ = new QLabel(modeBox);
    modeLayout->addWidget(modeStatus_);
    root->addWidget(modeBox);

    // ── 难度 ─────────────────────────────────
    auto* diffBox = new QGroupBox(QStringLiteral("难度"), central);
    auto* diffLayout = new QVBoxLayout(diffBox);
    auto* diffBtnHolder = new QWidget(diffBox);
    auto* diffBtnLayout = new QHBoxLayout(diffBtnHolder);
    diffBtnLayout->setContentsMargins(0, 0, 0, 0);
    difficultyGroup_ = makeSegmented(diffBtnHolder,
        {QStringLiteral("Low"), QStringLiteral("Medium"), QStringLiteral("High")},
        this, &MainWindow::onDifficultyClicked);
    diffBtnLayout->addStretch();
    diffLayout->addWidget(diffBtnHolder);
    difficultyStatus_ = new QLabel(diffBox);
    diffLayout->addWidget(difficultyStatus_);
    root->addWidget(diffBox);

    // ── 预设 ─────────────────────────────────
    auto* presetBox = new QGroupBox(QStringLiteral("预设"), central);
    auto* presetLayout = new QFormLayout(presetBox);
    auto* aimHolder = new QWidget(presetBox);
    auto* aimLayout = new QHBoxLayout(aimHolder);
    aimLayout->setContentsMargins(0, 0, 0, 0);
    aimGroup_ = makeSegmented(aimHolder,
        {QStringLiteral("混合"), QStringLiteral("头部"), QStringLiteral("躯干")},
        this, &MainWindow::onAimClicked);
    aimLayout->addStretch();
    presetLayout->addRow(QStringLiteral("瞄准"), aimHolder);

    auto* nadesHolder = new QWidget(presetBox);
    auto* nadesLayout = new QHBoxLayout(nadesHolder);
    nadesLayout->setContentsMargins(0, 0, 0, 0);
    nadesGroup_ = makeSegmented(nadesHolder,
        {QStringLiteral("off"), QStringLiteral("less"), QStringLiteral("normal"),
         QStringLiteral("more"), QStringLiteral("max")},
        this, &MainWindow::onNadesClicked);
    nadesLayout->addStretch();
    presetLayout->addRow(QStringLiteral("投掷物"), nadesHolder);
    root->addWidget(presetBox);

    // ── 规则 ─────────────────────────────────
    auto* rulesBox = new QGroupBox(QStringLiteral("规则"), central);
    auto* rulesLayout = new QVBoxLayout(rulesBox);
    auto* rulesRow1 = new QHBoxLayout;
    overtimeBox_     = new QCheckBox(QStringLiteral("加时"), rulesBox);
    friendlyFireBox_ = new QCheckBox(QStringLiteral("友军伤害"), rulesBox);
    boostingBox_     = new QCheckBox(QStringLiteral("搭人梯"), rulesBox);
    bhopBox_         = new QCheckBox(QStringLiteral("连跳"), rulesBox);
    rulesRow1->addWidget(overtimeBox_);
    rulesRow1->addWidget(friendlyFireBox_);
    rulesRow1->addWidget(boostingBox_);
    rulesRow1->addWidget(bhopBox_);
    rulesRow1->addStretch();
    rulesLayout->addLayout(rulesRow1);

    auto* rulesRow2 = new QHBoxLayout;
    rulesRow2->addWidget(new QLabel(QStringLiteral("C4 时间"), rulesBox));
    c4TimerSpin_ = new QSpinBox(rulesBox);
    c4TimerSpin_->setRange(10, 90);
    rulesRow2->addWidget(c4TimerSpin_);
    rulesRow2->addSpacing(12);
    rulesRow2->addWidget(new QLabel(QStringLiteral("燃烧伤害倍率"), rulesBox));
    molotovSpin_ = new QDoubleSpinBox(rulesBox);
    molotovSpin_->setRange(0.1, 3.0);
    molotovSpin_->setSingleStep(0.1);
    rulesRow2->addWidget(molotovSpin_);
    rulesRow2->addStretch();
    rulesLayout->addLayout(rulesRow2);

    auto* rulesRow3 = new QHBoxLayout;
    auto* applyRulesBtn = new QPushButton(QStringLiteral("应用规则"), rulesBox);
    connect(applyRulesBtn, &QPushButton::clicked, this, &MainWindow::onApplyRules);
    auto* resetRulesBtn = new QPushButton(QStringLiteral("全部重置"), rulesBox);
    connect(resetRulesBtn, &QPushButton::clicked, this, &MainWindow::onResetRules);
    rulesRow3->addWidget(applyRulesBtn);
    rulesRow3->addWidget(resetRulesBtn);
    rulesRow3->addStretch();
    rulesLayout->addLayout(rulesRow3);
    root->addWidget(rulesBox);

    // ── 掉刀 ─────────────────────────────────
    auto* dropBox = new QGroupBox(QStringLiteral("掉刀"), central);
    auto* dropOuter = new QVBoxLayout(dropBox);
    auto* dropLayout = new QHBoxLayout;
    dropEnabledBox_ = new QCheckBox(QStringLiteral("启用"), dropBox);
    dropLayout->addWidget(dropEnabledBox_);
    dropLayout->addWidget(new QLabel(QStringLiteral("按键"), dropBox));
    dropBindEdit_ = new QLineEdit(dropBox);
    dropLayout->addWidget(dropBindEdit_);
    auto* pickBtn = new QPushButton(QStringLiteral("选择刀具"), dropBox);
    connect(pickBtn, &QPushButton::clicked, this, &MainWindow::onPickKnives);
    dropLayout->addWidget(pickBtn);
    auto* applyDropBtn = new QPushButton(QStringLiteral("应用"), dropBox);
    connect(applyDropBtn, &QPushButton::clicked, this, &MainWindow::onApplyDropKnives);
    dropLayout->addWidget(applyDropBtn);
    dropLayout->addStretch();
    dropOuter->addLayout(dropLayout);
    dropKnivesLabel_ = new QLabel(dropBox);
    dropOuter->addWidget(dropKnivesLabel_);
    root->addWidget(dropBox);

    // ── 人机饰品 ─────────────────────────────
    auto* itemsBox = new QGroupBox(QStringLiteral("人机饰品"), central);
    auto* itemsLayout = new QHBoxLayout(itemsBox);
    cosmeticsBox_ = new QCheckBox(QStringLiteral("皮肤与饰品 (BotRandomizer)"), itemsBox);
    profilesBox_  = new QCheckBox(QStringLiteral("头像与资料 (BotHider)"), itemsBox);
    connect(cosmeticsBox_, &QCheckBox::toggled, this, &MainWindow::onCosmeticsToggled);
    connect(profilesBox_, &QCheckBox::toggled, this, &MainWindow::onProfilesToggled);
    itemsLayout->addWidget(cosmeticsBox_);
    itemsLayout->addWidget(profilesBox_);
    itemsLayout->addStretch();
    root->addWidget(itemsBox);

    // ── 状态栏（无消息时隐藏，不占空间）─────────────
    statusBar_ = new QLabel(central);
    statusBar_->setVisible(false);
    // 错误消息可能包含完整文件路径（上百字符），QLabel 的最小尺寸提示
    // 等于全文宽度，会把窗口撑爆且永不回缩。与路径框同理，
    // 明确告诉布局不要参考它的宽度，显示不下时截断（详情本就有弹窗）
    statusBar_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    root->addWidget(statusBar_);
    root->addStretch();

    setCentralWidget(central);
}

// ═══════════════════════════════════════════════════════════
//  状态刷新
// ═══════════════════════════════════════════════════════════

void MainWindow::setGroupChecked(QButtonGroup* group, int id)
{
    // 先清除所有勾选，再按需勾选，保证无法识别的状态下按钮不残留错误选中
    for (QAbstractButton* btn : group->buttons())
        btn->setChecked(false);
    if (QAbstractButton* btn = group->button(id))
        btn->setChecked(true);
}

// 仅清除分段按钮的全部选中态（用于无法识别当前状态的场景）
static void clearGroupChecked(QButtonGroup* group)
{
    for (QAbstractButton* btn : group->buttons())
        btn->setChecked(false);
}

void MainWindow::setCsgoPath(const QString& path)
{
    backend_.setCsgoPath(path);
    Settings::instance().csgoPath = path;
    Settings::instance().save();
    // 换了目录，之前的挂起选择对新目录无意义
    dropSelectionDirty_ = false;
    refreshAll();
}

void MainWindow::refreshAll()
{
    refreshDirectoryStatus();
    refreshMode();
    refreshDifficulty();
    refreshPresets();
    refreshRules();
    refreshDropKnives();
    refreshBotItems();
}

void MainWindow::refreshDirectoryStatus()
{
    pathEdit_->setText(backend_.csgoPath());
    // 用调色板着色而不是样式表，不影响原生控件绘制。
    // 首次调用时把控件原始调色板存下来，后续在副本上改色，避免状态残留
    static const QPalette basePal = dirStatus_->palette();
    QPalette pal = basePal;
    if (backend_.csgoPath().isEmpty()) {
        dirStatus_->setText(QStringLiteral("未设置目录"));
        dirStatus_->setPalette(pal);
        return;
    }
    const QStringList missing = backend_.missingFiles();
    if (missing.isEmpty()) {
        dirStatus_->setText(QStringLiteral("● 文件完整 (%1 项检查通过)").arg(Backend::requiredFiles().size()));
        pal.setColor(QPalette::WindowText, QColor(16, 124, 16)); // 系统绿
    } else {
        dirStatus_->setText(QStringLiteral("● 缺失 %1 个文件，点击「验证文件」查看").arg(missing.size()));
        pal.setColor(QPalette::WindowText, QColor(196, 43, 28)); // 系统红
    }
    dirStatus_->setPalette(pal);
}

void MainWindow::refreshMode()
{
    const Backend::Mode m = backend_.currentMode();
    if (m == Backend::Mode::Online)
        setGroupChecked(modeGroup_, 0);
    else if (m == Backend::Mode::Bots)
        setGroupChecked(modeGroup_, 1);
    else
        clearGroupChecked(modeGroup_);
    modeStatus_->setText(QStringLiteral("当前状态: %1").arg(Backend::modeDisplayName(m)));
}

void MainWindow::refreshDifficulty()
{
    const Backend::Difficulty d = backend_.currentDifficulty();
    if (d == Backend::Difficulty::Low)
        setGroupChecked(difficultyGroup_, 0);
    else if (d == Backend::Difficulty::Medium)
        setGroupChecked(difficultyGroup_, 1);
    else if (d == Backend::Difficulty::High)
        setGroupChecked(difficultyGroup_, 2);
    else
        clearGroupChecked(difficultyGroup_);
    difficultyStatus_->setText(
        QStringLiteral("当前磁盘上的难度: %1").arg(Backend::difficultyName(d)));
}

void MainWindow::refreshPresets()
{
    // 优先读 cfg 文件中的实际值，其次用本地配置。
    // cfg 里没有记录时插件按自身默认值生效（瞄准 mixed，投掷物 normal），
    // 界面直接显示该默认状态而不是留空。
    const QString aim = backend_.readCfgValue(QStringLiteral("bot_aim"));
    QString aimValue = aim.isEmpty() ? Settings::instance().aim : aim;
    if (aimValue.isEmpty())
        aimValue = QStringLiteral("mixed");
    if (aimValue == QStringLiteral("mixed")) setGroupChecked(aimGroup_, 0);
    else if (aimValue == QStringLiteral("head")) setGroupChecked(aimGroup_, 1);
    else if (aimValue == QStringLiteral("body")) setGroupChecked(aimGroup_, 2);
    else clearGroupChecked(aimGroup_);

    const QString nades = backend_.readCfgValue(QStringLiteral("bot_nades"));
    QString nadesValue = nades.isEmpty() ? Settings::instance().nades : nades;
    if (nadesValue.isEmpty())
        nadesValue = QStringLiteral("normal");
    const QStringList order = {QStringLiteral("off"), QStringLiteral("less"),
                               QStringLiteral("normal"), QStringLiteral("more"),
                               QStringLiteral("max")};
    const int idx = order.indexOf(nadesValue);
    if (idx >= 0)
        setGroupChecked(nadesGroup_, idx);
    else
        clearGroupChecked(nadesGroup_);
}

void MainWindow::refreshRules()
{
    const Backend::Rules r = backend_.currentRules();
    overtimeBox_->setChecked(r.overtime);
    friendlyFireBox_->setChecked(r.friendlyFire);
    boostingBox_->setChecked(r.boosting);
    bhopBox_->setChecked(r.bhop);
    c4TimerSpin_->setValue(r.c4Timer);
    molotovSpin_->setValue(r.molotovMultiplier);
}

void MainWindow::refreshDropKnives()
{
    bool enabled = false;
    QString key;
    QList<int> subs;
    const bool diskHas = backend_.readDropKnives(enabled, key, subs) && enabled;

    if (dropSelectionDirty_) {
        // 存在用户尚未应用的挂起选择：界面以挂起选择为准，不被磁盘覆盖
        dropKnivesLabel_->setText(
            QStringLiteral("已选择 %1 种刀（点击「应用」生效）")
                .arg(Settings::instance().dropKnifeSubclasses.size()));
        return;
    }

    if (diskHas) {
        // 无挂起选择时以磁盘实际状态为准，并同步进 Settings，
        // 保证界面显示的刀单与「应用」写入的刀单一致
        dropEnabledBox_->setChecked(true);
        dropBindEdit_->setText(key);
        dropKnivesLabel_->setText(QStringLiteral("当前包含 %1 种刀").arg(subs.size()));
        Settings::instance().dropKnifeSubclasses = subs;
    } else {
        dropEnabledBox_->setChecked(Settings::instance().dropKnivesEnabled);
        dropBindEdit_->setText(Settings::instance().dropKnifeBind);
        dropKnivesLabel_->setText(QStringLiteral("磁盘上未发现掉刀绑定"));
    }
}

void MainWindow::refreshBotItems()
{
    cosmeticsBox_->blockSignals(true);
    profilesBox_->blockSignals(true);
    cosmeticsBox_->setChecked(backend_.cosmeticsEnabled());
    profilesBox_->setChecked(backend_.profilesEnabled());
    cosmeticsBox_->blockSignals(false);
    profilesBox_->blockSignals(false);
}

// ═══════════════════════════════════════════════════════════
//  交互
// ═══════════════════════════════════════════════════════════

void MainWindow::showError(const QString& msg)
{
    statusBar_->setText(QStringLiteral("✗ ") + msg);
    statusBar_->setVisible(true);
    QMessageBox::warning(this, QStringLiteral("操作失败"), msg);
}

void MainWindow::showInfo(const QString& msg)
{
    statusBar_->setText(QStringLiteral("✓ ") + msg);
    statusBar_->setVisible(true);
}

void MainWindow::onBrowseDirectory()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, QStringLiteral("选择 game/csgo 目录"), backend_.csgoPath());
    if (dir.isEmpty())
        return;
    if (!Backend::isValidCsgoDir(dir)) {
        showError(QStringLiteral("所选目录不是有效的 game/csgo 目录（缺少 gameinfo.gi 或 bin）"));
        return;
    }
    setCsgoPath(dir);
}

void MainWindow::onModeClicked(int id)
{
    const bool bots = (id == 1);
    QString error;
    if (!backend_.applyMode(bots, &error)) {
        showError(error);
    } else {
        Settings::instance().mode = bots ? QStringLiteral("bots") : QStringLiteral("online");
        Settings::instance().save();
        showInfo(bots ? QStringLiteral("已切换为机器人模式（需要重启 CS2 生效）")
                      : QStringLiteral("已切换为联机模式（需要重启 CS2 生效）"));
    }
    refreshMode();
}

void MainWindow::onDifficultyClicked(int id)
{
    static const QStringList levels = {QStringLiteral("Low"), QStringLiteral("Medium"),
                                       QStringLiteral("High")};
    const QString level = levels.value(id);
    QString error;
    if (!backend_.applyDifficulty(level, &error)) {
        showError(error);
    } else {
        Settings::instance().difficulty = level;
        Settings::instance().save();
        showInfo(QStringLiteral("难度已切换为 %1（需要重启 CS2 生效）").arg(level));
    }
    refreshDifficulty();
}

void MainWindow::onAimClicked(int id)
{
    static const QStringList values = {QStringLiteral("mixed"), QStringLiteral("head"),
                                       QStringLiteral("body")};
    const QString value = values.value(id);
    QString error;
    if (!backend_.applyAim(value, &error)) {
        showError(error);
    } else {
        Settings::instance().aim = value;
        Settings::instance().save();
        showInfo(QStringLiteral("瞄准模式已设置为 %1").arg(value));
    }
    // 无论成功失败都按磁盘实际状态回显，失败时按钮回到真实值
    refreshPresets();
}

void MainWindow::onNadesClicked(int id)
{
    static const QStringList values = {QStringLiteral("off"), QStringLiteral("less"),
                                       QStringLiteral("normal"), QStringLiteral("more"),
                                       QStringLiteral("max")};
    const QString value = values.value(id);
    QString error;
    if (!backend_.applyNades(value, &error)) {
        showError(error);
    } else {
        Settings::instance().nades = value;
        Settings::instance().save();
        showInfo(QStringLiteral("投掷物模式已设置为 %1").arg(value));
    }
    refreshPresets();
}

void MainWindow::onApplyRules()
{
    Backend::Rules r;
    r.overtime = overtimeBox_->isChecked();
    r.friendlyFire = friendlyFireBox_->isChecked();
    r.boosting = boostingBox_->isChecked();
    r.bhop = bhopBox_->isChecked();
    r.c4Timer = c4TimerSpin_->value();
    r.molotovMultiplier = molotovSpin_->value();

    QString error;
    if (!backend_.applyRules(r, &error))
        showError(error);
    else
        showInfo(QStringLiteral("规则已写入三个 my_bot 配置文件"));
}

void MainWindow::onResetRules()
{
    if (!backend_.hasBackups()) {
        showInfo(QStringLiteral("没有找到可恢复的备份"));
        return;
    }
    const auto ret = QMessageBox::question(
        this, QStringLiteral("确认重置"),
        QStringLiteral("将把备份过的配置文件恢复到首次修改前的状态，确定继续？"));
    if (ret != QMessageBox::Yes)
        return;
    const int n = backend_.restoreAllBackups();
    showInfo(QStringLiteral("已恢复 %1 个文件").arg(n));
    refreshAll();
}

void MainWindow::onApplyDropKnives()
{
    const bool enabled = dropEnabledBox_->isChecked();
    const QString key = dropBindEdit_->text().isEmpty()
        ? QStringLiteral("\\") : dropBindEdit_->text();
    const QList<int> subs = Settings::instance().dropKnifeSubclasses;

    // 按键会原样插入 cfg 的 bind 行，空白字符或引号会破坏行格式，
    // 分号是 cfg 命令分隔符，花括号会破坏 kv 结构
    if (enabled && (key.contains(QLatin1Char(' ')) || key.contains(QLatin1Char('"'))
                    || key.contains(QLatin1Char('\t')) || key.contains(QLatin1Char(';'))
                    || key.contains(QLatin1Char('{')) || key.contains(QLatin1Char('}')))) {
        showError(QStringLiteral("按键不能包含空格、引号、分号或花括号"));
        return;
    }
    if (enabled && subs.isEmpty()) {
        showError(QStringLiteral("启用掉刀至少需要选择一种刀"));
        return;
    }

    QString error;
    if (!backend_.applyDropKnives(enabled, key, subs, &error)) {
        showError(error);
    } else {
        Settings::instance().dropKnivesEnabled = enabled;
        Settings::instance().dropKnifeBind = key;
        Settings::instance().save();
        // 挂起选择已落盘，清除标记，后续刷新跟随磁盘实际状态
        dropSelectionDirty_ = false;
        showInfo(QStringLiteral("掉刀设置已应用"));
    }
    refreshDropKnives();
}

void MainWindow::onPickKnives()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("选择包含的刀具"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* list = new QListWidget(&dialog);
    list->setSelectionMode(QAbstractItemView::NoSelection);

    // 初始勾选：有未应用的挂起选择时以挂起选择为准；
    // 否则取磁盘 cfg 里的实际生效列表，磁盘没有绑定时用本地记录
    QList<int> current = Settings::instance().dropKnifeSubclasses;
    if (!dropSelectionDirty_) {
        bool diskEnabled = false;
        QString diskKey;
        QList<int> diskSubs;
        if (backend_.readDropKnives(diskEnabled, diskKey, diskSubs)
            && diskEnabled && !diskSubs.isEmpty())
            current = diskSubs;
    }
    for (const auto& pair : knifeCatalog()) {
        auto* item = new QListWidgetItem(
            QStringLiteral("%1 (id %2)").arg(pair.second).arg(pair.first), list);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(current.contains(pair.first) ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, pair.first);
        list->addItem(item);
    }
    layout->addWidget(list);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted)
        return;

    QList<int> selected;
    for (int i = 0; i < list->count(); ++i) {
        auto* item = list->item(i);
        if (item->checkState() == Qt::Checked)
            selected.append(item->data(Qt::UserRole).toInt());
    }
    if (selected.isEmpty()) {
        showError(QStringLiteral("至少需要选择一种刀"));
        return;
    }
    Settings::instance().dropKnifeSubclasses = selected;
    Settings::instance().save();
    // 标记挂起选择，防止后续刷新用磁盘状态覆盖它
    dropSelectionDirty_ = true;
    dropKnivesLabel_->setText(QStringLiteral("已选择 %1 种刀（点击「应用」生效）").arg(selected.size()));
}

void MainWindow::onCosmeticsToggled(bool on)
{
    QString error;
    if (!backend_.setCosmeticsEnabled(on, &error)) {
        showError(error);
        refreshBotItems();
        return;
    }
    showInfo(on ? QStringLiteral("已启用人机皮肤饰品（需要重启 CS2 生效）")
                : QStringLiteral("已禁用人机皮肤饰品（需要重启 CS2 生效）"));
    refreshBotItems();
}

void MainWindow::onProfilesToggled(bool on)
{
    QString error;
    if (!backend_.setProfilesEnabled(on, &error)) {
        showError(error);
        refreshBotItems();
        return;
    }
    showInfo(on ? QStringLiteral("已启用人机头像与资料（需要重启 CS2 生效）")
                : QStringLiteral("已禁用人机头像与资料（需要重启 CS2 生效）"));
    refreshBotItems();
}

void MainWindow::onValidate()
{
    const QStringList missing = backend_.missingFiles();
    if (missing.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("验证结果"), QStringLiteral("所有必需文件完整。"));
    } else {
        QMessageBox::warning(this, QStringLiteral("验证结果"),
            QStringLiteral("缺失 %1 个文件:\n\n").arg(missing.size()) + missing.join('\n'));
    }
    refreshDirectoryStatus();
}

void MainWindow::onLaunch()
{
    if (Backend::isCs2Running()) {
        showError(QStringLiteral("CS2 正在运行中，请先关闭再启动"));
        return;
    }
    const bool bots = modeGroup_->button(1) && modeGroup_->button(1)->isChecked();
    QString error;
    if (!backend_.launchCs2(bots && Settings::instance().insecure, &error))
        showError(error);
    else
        showInfo(bots ? QStringLiteral("正在以机器人模式启动 CS2 (-insecure)")
                      : QStringLiteral("正在启动 CS2"));
}
