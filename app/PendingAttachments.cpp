// Bazarish project (c) 2026
#include "PendingAttachments.hpp"

#include "PictureStore.hpp"

#include <utility>

namespace bazarish::app {

int PendingAttachments::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(items_.size());
}

QVariant PendingAttachments::data(const QModelIndex& index, const int role) const
{
    if (!index.isValid() || index.row() >= items_.size()) {
        return {};
    }
    const PendingAttachment& item = items_.at(index.row());
    switch (role) {
    case KeyRole: return item.key;
    case PictureRole: return item.picture;
    case NameRole: return item.name;
    case SizeRole: return item.size;
    default: return {};
    }
}

QHash<int, QByteArray> PendingAttachments::roleNames() const
{
    return {{KeyRole, "key"}, {PictureRole, "picture"}, {NameRole, "name"}, {SizeRole, "size"}};
}

void PendingAttachments::append(PendingAttachment item)
{
    const int row = static_cast<int>(items_.size());
    beginInsertRows({}, row, row);
    items_.push_back(std::move(item));
    endInsertRows();
    emit changed();
}

void PendingAttachments::remove(const int row)
{
    if (row < 0 || row >= items_.size()) {
        return;
    }
    beginRemoveRows({}, row, row);
    PictureStore::instance().remove(items_.at(row).key);
    items_.removeAt(row);
    endRemoveRows();
    emit changed();
}

void PendingAttachments::move(const int from, const int to)
{
    if (from == to || from < 0 || to < 0 || from >= items_.size() || to >= items_.size()) {
        return;
    }
    // Qt names the destination as the row the moved one lands before.
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    items_.move(from, to);
    endMoveRows();
    emit changed();
}

QVector<PendingAttachment> PendingAttachments::takeAll()
{
    beginResetModel();
    QVector<PendingAttachment> taken = std::exchange(items_, {});
    endResetModel();
    for (const PendingAttachment& item : taken) {
        PictureStore::instance().remove(item.key);
    }
    emit changed();
    return taken;
}

}  // namespace bazarish::app
