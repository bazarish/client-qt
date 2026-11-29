// Bazarish project (c) 2026
#include "SearchResults.hpp"

namespace bazarish::app {

int SearchResults::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(hits_.size());
}

QVariant SearchResults::data(const QModelIndex& index, const int role) const
{
    if (!index.isValid() || index.row() >= hits_.size() || role != Qt::UserRole) {
        return {};
    }
    return hits_.at(index.row());
}

QHash<int, QByteArray> SearchResults::roleNames() const
{
    return {{Qt::UserRole, "modelData"}};
}

void SearchResults::clear()
{
    beginResetModel();
    hits_.clear();
    endResetModel();
}

void SearchResults::append(const QVariantList& hits)
{
    if (hits.isEmpty()) {
        return;
    }
    const int first = static_cast<int>(hits_.size());
    beginInsertRows({}, first, first + static_cast<int>(hits.size()) - 1);
    hits_.append(hits);
    endInsertRows();
}

}  // namespace bazarish::app
