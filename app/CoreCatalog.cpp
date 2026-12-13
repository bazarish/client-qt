// Bazarish project (c) 2026
#include "CatalogSearch.hpp"
#include "I2pRouter.hpp"

#include <bazarish/Log.hpp>

#include "CoreAccount.hpp"
#include "Background.hpp"
#include "LinkFailureText.hpp"
#include "AccountDb.hpp"

#include <QCoreApplication>
#include <QPointer>
#include <QVariantMap>

#include <atomic>
#include <exception>
#include <stdexcept>

namespace bazarish::app {

namespace {

QVariantMap hitMap(const client::CatalogHit& hit)
{
    const catalog::ListingBody& body = hit.listing.body;
    QStringList aliases;
    for (const AliasQuery& alias : body.aliases) {
        aliases.append(QString::fromStdString(alias.word.empty() ? alias.name : alias.name + "-" + alias.word));
    }
    return {
        {QStringLiteral("kind"), QString::fromStdString(catalog::kindName(body.kind))},
        {QStringLiteral("name"), QString::fromStdString(body.name)},
        {QStringLiteral("about"), QString::fromStdString(body.about)},
        {QStringLiteral("invite"), QString::fromStdString(body.invite)},
        {QStringLiteral("aliases"), aliases},
        {QStringLiteral("fingerprint"), QString::fromStdString(hit.listing.fingerprint)},
    };
}

}  // namespace

void CoreAccount::searchCatalog(const QString& call, const QString& query)
{
    const std::vector<client::KnownNode> known
        = client::knownNodesFrom(accountDb().document(client::kCatalogNodesState));
    const QPointer<CoreAccount> account(this);
    inBackground([account, call, query = query.toStdString(), known, label = displayName_.toStdString()]() {
        std::optional<client::CatalogSearch> found;
        QString problem;
        try {
            const std::atomic<bool> cancelled{false};
            found = client::searchCatalogOverI2p(
                client::readySharedI2pRouter(), client::tunnelPrivacy(), label, query, known, cancelled);
            if (found->asked == 0) {
                problem = tr("No catalog node is known yet");
            } else if (found->answered == 0) {
                problem = tr("No catalog node answers");
            }
        } catch (const std::invalid_argument&) {
            problem = tr("Type at least 2 characters per word");
        } catch (const std::exception& error) {
            log::info("a catalog search failed: {}", error.what());
            problem = failureText(error, FarSide::eSite);
        }
        QVariantList hits;
        if (found.has_value()) {
            for (const client::CatalogHit& hit : found->hits) {
                hits.append(hitMap(hit));
            }
        }
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [account, call, hits, problem, known = found.has_value() ? found->known : known]() {
                if (!account) {
                    return;
                }
                account->accountDb().putDocument(client::kCatalogNodesState, client::knownNodesJson(known));
                emit account->events_.catalogFound(call, hits, problem);
            },
            Qt::QueuedConnection);
    });
}

}  // namespace bazarish::app
