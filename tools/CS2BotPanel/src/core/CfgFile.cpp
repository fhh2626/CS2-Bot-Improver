#include "CfgFile.h"

#include <QFile>
#include <QTextStream>
#include <QRegularExpression>

bool CfgFile::load(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    path_ = path;
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    QString content = in.readAll();
    // 同时兼容 CRLF 与 LF，保存时统一用 LF（CS2 两种都能读）
    lines_ = content.replace("\r\n", "\n").split('\n');
    // split 会在末尾多出一个空元素，去掉它避免文件越写越长
    while (!lines_.isEmpty() && lines_.last().isEmpty())
        lines_.removeLast();
    return true;
}

bool CfgFile::save(const QString& path) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    // 直接按字节写入并检查写入结果，避免截断后写失败留下空文件/半截文件
    const QByteArray content = (lines_.join('\n') + '\n').toUtf8();
    if (file.write(content) != content.size()) {
        file.close();
        return false;
    }
    file.close();
    return true;
}

bool CfgFile::parseKeyLine(const QString& line, QString& key, QString& val, QString& indent,
                           QString* trailing)
{
    // 匹配: [缩进]键[空白]值[可选空白 + // 注释]
    // 键只允许字母数字下划线，值可以是带引号的字符串或裸值
    static const QRegularExpression re(
        QStringLiteral("^(\\s*)([A-Za-z0-9_]+)\\s+(\"(?:[^\"\\\\]|\\\\.)*\"|\\S+)(\\s*(?://.*)?)$"));
    const QRegularExpressionMatch m = re.match(line);
    if (!m.hasMatch())
        return false;

    indent = m.captured(1);
    key = m.captured(2);
    val = m.captured(3);
    if (trailing)
        *trailing = m.captured(4);
    return true;
}

bool CfgFile::value(const QString& key, QString* out) const
{
    // CS2 顺序执行 cfg，同一键重复出现时以最后一条为生效值
    bool found = false;
    QString lastVal;
    for (const QString& line : lines_) {
        QString k, v, indent;
        if (!parseKeyLine(line, k, v, indent))
            continue;
        if (k.compare(key, Qt::CaseInsensitive) == 0) {
            found = true;
            lastVal = v;
        }
    }
    if (found && out) {
        // 去掉值两端的引号
        if (lastVal.size() >= 2 && lastVal.startsWith('"') && lastVal.endsWith('"'))
            lastVal = lastVal.mid(1, lastVal.size() - 2);
        *out = lastVal;
    }
    return found;
}

void CfgFile::set(const QString& key, const QString& value, bool insertAtTop)
{
    // 在第一处匹配位置替换（保留缩进与行尾注释），
    // 并删除后续所有重复行，保证文件里同一键最多出现一次。
    // 选第一处是因为重复行通常是后来追加的覆盖，
    // 第一处才是原始配置的规范位置与注释所在
    bool replaced = false;
    for (int i = 0; i < lines_.size(); ++i) {
        QString k, v, indent, trailing;
        if (!parseKeyLine(lines_[i], k, v, indent, &trailing))
            continue;
        if (k.compare(key, Qt::CaseInsensitive) != 0)
            continue;
        if (!replaced) {
            lines_[i] = indent + key + ' ' + value + trailing;
            replaced = true;
        } else {
            lines_.removeAt(i);
            --i;
        }
    }
    if (replaced)
        return;

    // 键不存在，插入新行
    const QString newLine = key + ' ' + value;
    if (insertAtTop) {
        lines_.prepend(newLine);
    } else {
        lines_.append(newLine);
    }
}

void CfgFile::remove(const QString& key)
{
    for (int i = lines_.size() - 1; i >= 0; --i) {
        QString k, v, indent;
        if (!parseKeyLine(lines_[i], k, v, indent))
            continue;
        if (k.compare(key, Qt::CaseInsensitive) == 0)
            lines_.removeAt(i);
    }
}
