// Bazarish project (c) 2026
#include "SessionController.hpp"

#include "Documents.hpp"

#include <bazarish/Links.hpp>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrlQuery>

#include <exception>

namespace bazarish::app {

namespace {

constexpr qint64 kUploadPieceBytes = 1024 * 1024;
constexpr int kHttpOk = 200;
constexpr char kJsonType[] = "application/json";
constexpr char kOctetType[] = "application/octet-stream";

bool isJson(const QString& contentType)
{
    return contentType.startsWith(QLatin1String(kJsonType));
}

bool carriesBody(const QJsonValue& json)
{
    return json.isObject() || json.isArray();
}

QByteArray bodyOf(const QJsonValue& json)
{
    const QJsonDocument document = json.isObject() ? QJsonDocument(json.toObject()) : QJsonDocument(json.toArray());
    return document.toJson(QJsonDocument::Compact);
}

bool isPicture(const QString& contentType)
{
    return contentType.startsWith(QLatin1String("image/"));
}

}  // namespace

QString SessionController::searchCatalog(const QString& query)
{
    const QString call = QString::number(++botHostCallSeq_);
    emit commands_.searchCatalog(call, query);
    return call;
}

QString SessionController::callBotHost(
    const QString& host, const QString& method, const QString& target, const QJsonValue& json)
{
    const QString call = QString::number(++botHostCallSeq_);
    botHostCalls_.insert(call, BotHostCall{});
    const bool carries = carriesBody(json);
    emit commands_.callBotHost(call, host, method, target, carries ? QString(kJsonType) : QString(),
        carries ? bodyOf(json) : QByteArray());
    return call;
}

QString SessionController::downloadFromBotHost(const QString& host, const QString& method, const QString& target,
    const QString& fileUrl, const QJsonValue& json)
{
    const QString call = QString::number(++botHostCallSeq_);
    const QString dest = dialogTarget(fileUrl);
    if (dest.isEmpty()) {
        QMetaObject::invokeMethod(
            this, [this, call]() { emit botHostAnswer(call, 0, {}, tr("Choose where to save the file")); },
            Qt::QueuedConnection);
        return call;
    }
    botHostCalls_.insert(call, BotHostCall{dest, {}, {}, {}, 0});
    const bool carries = carriesBody(json);
    emit commands_.callBotHost(call, host, method, target, carries ? QString(kJsonType) : QString(),
        carries ? bodyOf(json) : QByteArray());
    return call;
}

QString SessionController::uploadToBotHost(const QString& host, const QString& target, const QString& fileUrl)
{
    const QString call = QString::number(++botHostCallSeq_);
    QByteArray bytes;
    QString problem;
    try {
        const Bytes read = readWhole(dialogTarget(fileUrl));
        bytes = QByteArray(reinterpret_cast<const char*>(read.data()), static_cast<qsizetype>(read.size()));
    } catch (const std::exception& error) {
        problem = QString::fromUtf8(error.what());
    }
    if (bytes.isEmpty()) {
        const QString said = problem.isEmpty() ? tr("The file is empty") : problem;
        QMetaObject::invokeMethod(
            this, [this, call, said]() { emit botHostAnswer(call, 0, {}, said); }, Qt::QueuedConnection);
        return call;
    }
    botHostCalls_.insert(call, BotHostCall{{}, host, target, bytes, 0});
    sendUploadPiece(call);
    return call;
}

QString SessionController::readFileBase64(const QString& fileUrl) const
{
    try {
        const Bytes read = readWhole(dialogTarget(fileUrl));
        return QString::fromLatin1(
            QByteArray(reinterpret_cast<const char*>(read.data()), static_cast<qsizetype>(read.size())).toBase64());
    } catch (const std::exception& error) {
        log::info("a file for a bot host could not be read: {}", error.what());
        return {};
    }
}

void SessionController::sendUploadPiece(const QString& call)
{
    const BotHostCall& held = botHostCalls_[call];
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("offset"), QString::number(held.sent));
    const QByteArray piece = held.upload.mid(held.sent, kUploadPieceBytes);
    emit commands_.callBotHost(call, held.host, QStringLiteral("POST"),
        held.target + QLatin1Char('?') + query.toString(QUrl::FullyEncoded), QString(kOctetType), piece);
}

void SessionController::saveBotHost(const QString& host, const QString& name)
{
    emit commands_.saveBotHost(host, name.trimmed());
}

void SessionController::forgetBotHost(const QString& host)
{
    emit commands_.forgetBotHost(host);
}

QVariantMap SessionController::readBotHostLink(const QString& link) const
{
    const std::string query = linkQuery(link.trimmed().toStdString(), kBotHostKind);
    if (query.empty()) {
        return {};
    }
    const QUrlQuery fields(QString::fromStdString(query));
    const QString host = fields.queryItemValue(QStringLiteral("d"));
    const QString invite = fields.queryItemValue(QStringLiteral("i"));
    if (host.isEmpty() || invite.isEmpty()) {
        return {};
    }
    return {{QStringLiteral("host"), host}, {QStringLiteral("invite"), invite}};
}

void SessionController::answerBotHost(
    const QString& call, const int status, const QString& contentType, const QByteArray& body, const QString& problem)
{
    if (!botHostCalls_.contains(call)) {
        return;
    }
    BotHostCall& held = botHostCalls_[call];
    if (!held.upload.isEmpty() && problem.isEmpty() && status == kHttpOk) {
        held.sent = std::min<qint64>(held.sent + kUploadPieceBytes, held.upload.size());
        emit botHostUploadProgress(call, held.sent, held.upload.size());
        if (held.sent < held.upload.size()) {
            sendUploadPiece(call);
            return;
        }
    }
    const BotHostCall done = botHostCalls_.take(call);
    QVariant data;
    QString said = problem;
    if (isJson(contentType)) {
        const QJsonDocument parsed = QJsonDocument::fromJson(body);
        data = parsed.toVariant();
        if (status != kHttpOk && said.isEmpty()) {
            said = parsed.object().value(QStringLiteral("error")).toString();
        }
    } else if (status == kHttpOk && !done.saveTo.isEmpty()) {
        try {
            const std::unique_ptr<client::FileOutput> out = openOutput(done.saveTo);
            out->write(bazarish::viewOf(std::string_view(body.constData(), static_cast<std::size_t>(body.size()))));
            out->finish();
            data = done.saveTo;
        } catch (const std::exception& error) {
            said = QString::fromUtf8(error.what());
        }
    } else if (status == kHttpOk && isPicture(contentType)) {
        data = QStringLiteral("data:%1;base64,%2").arg(contentType, QString::fromLatin1(body.toBase64()));
    }
    if (said.isEmpty() && status != kHttpOk) {
        said = tr("The server answered %1").arg(status);
    }
    emit botHostAnswer(call, status, data, said);
}

}  // namespace bazarish::app
