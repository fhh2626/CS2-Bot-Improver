#pragma once

#include <QMainWindow>
#include "../core/Backend.h"

class QLineEdit;
class QLabel;
class QPushButton;
class QButtonGroup;
class QCheckBox;
class QSpinBox;
class QDoubleSpinBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onBrowseDirectory();
    void onModeClicked(int id);
    void onDifficultyClicked(int id);
    void onAimClicked(int id);
    void onNadesClicked(int id);
    void onApplyRules();
    void onResetRules();
    void onApplyDropKnives();
    void onPickKnives();
    void onCosmeticsToggled(bool on);
    void onProfilesToggled(bool on);
    void onValidate();
    void onLaunch();

private:
    void buildUi();
    void refreshAll();
    void refreshDirectoryStatus();
    void refreshMode();
    void refreshDifficulty();
    void refreshPresets();
    void refreshRules();
    void refreshDropKnives();
    void refreshBotItems();
    void setCsgoPath(const QString& path);

    // 分段按钮组辅助函数
    QButtonGroup* makeSegmented(QWidget* parent, const QStringList& labels,
                                QObject* receiver, void (MainWindow::*slot)(int));

    void setGroupChecked(QButtonGroup* group, int id);
    void showError(const QString& msg);
    void showInfo(const QString& msg);

    Backend backend_;

    // 目录与状态
    QLineEdit* pathEdit_ = nullptr;
    QLabel* dirStatus_ = nullptr;

    // 模式与启动
    QButtonGroup* modeGroup_ = nullptr;
    QLabel* modeStatus_ = nullptr;

    // 难度
    QButtonGroup* difficultyGroup_ = nullptr;
    QLabel* difficultyStatus_ = nullptr;

    // 预设
    QButtonGroup* aimGroup_ = nullptr;
    QButtonGroup* nadesGroup_ = nullptr;

    // 规则
    QCheckBox* overtimeBox_ = nullptr;
    QCheckBox* friendlyFireBox_ = nullptr;
    QCheckBox* boostingBox_ = nullptr;
    QCheckBox* bhopBox_ = nullptr;
    QSpinBox* c4TimerSpin_ = nullptr;
    QDoubleSpinBox* molotovSpin_ = nullptr;

    // 掉刀
    QCheckBox* dropEnabledBox_ = nullptr;
    QLineEdit* dropBindEdit_ = nullptr;
    QLabel* dropKnivesLabel_ = nullptr;
    // 用户在选刀对话框做了选择但尚未点「应用」时为 true。
    // 该标记决定刷新与对话框初始状态以挂起选择还是磁盘状态为准
    bool dropSelectionDirty_ = false;

    // 人机饰品
    QCheckBox* cosmeticsBox_ = nullptr;
    QCheckBox* profilesBox_ = nullptr;

    // 全局状态栏
    QLabel* statusBar_ = nullptr;
};
