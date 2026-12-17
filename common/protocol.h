#pragma once

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QString>

namespace Protocol {

inline constexpr quint16 DefaultPort = 8888;
inline constexpr int MaxNameLength = 16;
inline constexpr int MaxTextLength = 500;
inline constexpr int MaxLineBytes = 64 * 1024;

// 协议按行分隔，一行一个紧凑 JSON 对象。
inline QByteArray encode(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

inline bool decode(const QByteArray &line, QJsonObject *object, QString *error = nullptr)
{
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) {
            *error = QStringLiteral("%1（偏移 %2）")
                         .arg(parseError.errorString())
                         .arg(parseError.offset);
        }
        return false;
    }
    if (!document.isObject()) {
        if (error)
            *error = QStringLiteral("JSON 顶层不是对象");
        return false;
    }
    *object = document.object();
    return true;
}

inline QJsonObject makeError(const QString &text)
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("error")},
                       {QStringLiteral("text"), text}};
}

} // namespace Protocol
