// Bazarish project (c) 2026
#include "Licenses.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QStringList>
#include <QVariantMap>

#include <stdexcept>

namespace bazarish::app {

QVariantList licenseEntries(const QByteArray& json)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        throw std::runtime_error("the licence list does not parse: " + error.errorString().toStdString());
    }
    const QJsonObject texts = document.object().value(QStringLiteral("texts")).toObject();
    QVariantList entries;
    for (const QJsonValue& value : document.object().value(QStringLiteral("components")).toArray()) {
        const QJsonObject component = value.toObject();
        QStringList parts;
        const QString notice = component.value(QStringLiteral("notice")).toString();
        if (!notice.isEmpty()) {
            parts.append(notice);
        }
        for (const QJsonValue& id : component.value(QStringLiteral("texts")).toArray()) {
            const QJsonValue text = texts.value(id.toString());
            if (!text.isString()) {
                throw std::runtime_error("the licence list names no text " + id.toString().toStdString());
            }
            parts.append(text.toString());
        }
        entries.append(QVariantMap{
            {QStringLiteral("name"), component.value(QStringLiteral("name")).toString()},
            {QStringLiteral("license"), component.value(QStringLiteral("license")).toString()},
            {QStringLiteral("text"), parts.join(QStringLiteral("\n\n"))},
        });
    }
    return entries;
}

}
