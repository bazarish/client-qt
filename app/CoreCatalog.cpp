// Bazarish project (c) 2026
#include "CatalogSearch.hpp"
#include "I2pRouter.hpp"

#include <bazarish/Log.hpp>

#include "CatalogWords.hpp"
#include "CoreAccount.hpp"
#include "Background.hpp"
#include "LinkFailureText.hpp"
#include "AccountDb.hpp"

#include <QCoreApplication>
#include <QPointer>
#include <QVariantMap>

#include <exception>
#include <functional>
#include <optional>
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

QVariantList hitMaps(const std::vector<client::CatalogHit>& hits)
{
    QVariantList maps;
    for (const client::CatalogHit& hit : hits) {
        maps.append(hitMap(hit));
    }
    return maps;
}

}  // namespace

void CoreAccount::cancelCatalogSearch()
{
    catalogStop_.request_stop();
}

void CoreAccount::searchCatalog(const QString& call, const QString& query)
{
    catalogStop_.request_stop();
    catalogStop_ = std::stop_source();
    const std::vector<client::KnownNode> known
        = client::knownNodesFrom(accountDb().document(client::kCatalogNodesState));
    const QPointer<CoreAccount> account(this);
    const auto onAccount = [account](std::function<void(CoreAccount&)> act) {
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [account, act = std::move(act)]() {
                if (account) {
                    act(*account);
                }
            },
            Qt::QueuedConnection);
    };
    client::CatalogWatch watch;
    watch.step = [onAccount, call](const catalog::AskStep step, const std::string& host) {
        const QString address = QString::fromStdString(host);
        const bool connecting = step == catalog::AskStep::eConnecting;
        onAccount([call, connectingTo = connecting ? address : QString(), waitingFor = connecting ? QString() : address](
                      CoreAccount& self) { emit self.events_.catalogStep(call, connectingTo, waitingFor); });
    };
    watch.found = [onAccount, call](const std::vector<client::CatalogHit>& hits) {
        onAccount([call, maps = hitMaps(hits)](CoreAccount& self) { emit self.events_.catalogPart(call, maps); });
    };
    inBackground([onAccount, call, query = query.toStdString(), known, watch, stop = catalogStop_.get_token(),
                     label = displayName_.toStdString()]() {
        std::optional<client::CatalogSearch> found;
        QString problem;
        try {
            found = client::searchCatalogOverI2p(
                client::readySharedI2pRouter(), client::tunnelPrivacy(), label, query, catalogWords, known, watch, stop);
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
        const QVariantList hits = found.has_value() ? hitMaps(found->hits) : QVariantList();
        onAccount([call, hits, problem, known = found.has_value() ? found->known : known](CoreAccount& self) {
            self.stored([&known](client::AccountDb& db) {
                db.putDocument(client::kCatalogNodesState, client::knownNodesJson(known));
            });
            emit self.events_.catalogFound(call, hits, problem);
        });
    });
}

}  // namespace bazarish::app
