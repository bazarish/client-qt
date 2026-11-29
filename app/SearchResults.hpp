// Bazarish project (c) 2026
#pragma once

#include <QAbstractListModel>
#include <QVariantList>

namespace bazarish::app {

// One role named modelData, so a delegate reads a hit as it would from a plain list.
class SearchResults : public QAbstractListModel {
    Q_OBJECT
public:
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void clear();
    void append(const QVariantList& hits);

private:
    QVariantList hits_;
};

}  // namespace bazarish::app
