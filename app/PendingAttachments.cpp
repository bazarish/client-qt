// Bazarish project (c) 2026
#include "PendingAttachments.hpp"

#include "PictureStore.hpp"

#include <algorithm>
#include <utility>

namespace bazarish::app {

PendingAttachments::PendingAttachments(QString account, QObject* const parent)
    : QAbstractListModel(parent)
    , account_(std::move(account))
{
}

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
    case FolderRole: return item.folder;
    case NameRole: return item.name;
    case SizeRole: return item.size;
    default: return {};
    }
}

QHash<int, QByteArray> PendingAttachments::roleNames() const
{
    return {{KeyRole, "key"}, {PictureRole, "picture"}, {FolderRole, "folder"}, {NameRole, "name"},
        {SizeRole, "size"}};
}

int PendingAttachments::pictures() const
{
    return static_cast<int>(
        std::count_if(items_.cbegin(), items_.cend(), [](const auto& item) { return item.picture; }));
}

void PendingAttachments::append(PendingAttachment item)
{
    const int row = item.picture ? pictures() : static_cast<int>(items_.size());
    beginInsertRows({}, row, row);
    items_.insert(row, std::move(item));
    endInsertRows();
    emit changed();
}

void PendingAttachments::remove(const int row)
{
    if (row < 0 || row >= items_.size()) {
        return;
    }
    beginRemoveRows({}, row, row);
    PictureStore::instance().remove(account_, items_.at(row).key);
    items_.removeAt(row);
    endRemoveRows();
    emit changed();
}

void PendingAttachments::move(const int from, const int wanted)
{
    if (from < 0 || wanted < 0 || from >= items_.size() || wanted >= items_.size()) {
        return;
    }
    const int split = pictures();
    const int to = items_.at(from).picture ? std::min(wanted, split - 1) : std::max(wanted, split);
    if (from == to) {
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
        PictureStore::instance().remove(account_, item.key);
    }
    emit changed();
    return taken;
}

}  // namespace bazarish::app
