#pragma once

#include <QString>
#include <QStringList>

// 面向 CS2 .cfg 文件的行级编辑器。
// 只精确改写目标键所在的行，其余内容（注释、空行、缩进）原样保留。
class CfgFile
{
public:
    bool load(const QString& path);
    bool save(const QString& path) const;
    bool save() const { return save(path_); }

    // 查询键值。键按行首第一个 token 匹配（忽略大小写）。
    // 返回是否找到，找到时把值写入 out（不含行尾注释）。
    bool value(const QString& key, QString* out = nullptr) const;
    bool has(const QString& key) const { return value(key, nullptr); }

    // 写入或替换 "key value" 行。
    // 键已存在时在原行位置替换；不存在时默认追加到文件末尾，
    // insertAtTop 为 true 时插入到文件开头（与原版 Panel 的规则写入行为一致）。
    void set(const QString& key, const QString& value, bool insertAtTop = false);

    // 删除键所在的行（只删精确匹配键的行，不动注释）。
    void remove(const QString& key);

    const QStringList& lines() const { return lines_; }
    QStringList& lines() { return lines_; }
    QString path() const { return path_; }

private:
    // 判断一行是否为 "key value" 形式的有效键行，提取键、值与前导空白。
    // trailing 非空时同时提取行尾空白与注释部分（替换时原样拼回）。
    static bool parseKeyLine(const QString& line, QString& key, QString& val, QString& indent,
                             QString* trailing = nullptr);

    QString path_;
    QStringList lines_;
};
