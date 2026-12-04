// Bazarish project (c) 2026
#include "ModalGuard.hpp"

namespace bazarish::app {

namespace {

// A popup's item is the popup's own child; the popup holds whether it is modal.
const QObject* popupOf(const QQuickItem* const item)
{
    const QObject* const popup = item->parent();
    return popup != nullptr && popup->inherits("QQuickPopup") ? popup : nullptr;
}

}  // namespace

void ModalGuard::setOverlay(QQuickItem* const overlay)
{
    if (overlay_ == overlay) {
        return;
    }
    if (overlay_) {
        disconnect(overlay_, nullptr, this, nullptr);
    }
    overlay_ = overlay;
    if (overlay_) {
        connect(overlay_, &QQuickItem::childrenChanged, this, &ModalGuard::watchChildren);
    }
    watchChildren();
    emit overlayChanged();
}

void ModalGuard::watchChildren()
{
    if (overlay_) {
        for (QQuickItem* const child : overlay_->childItems()) {
            if (popupOf(child) == nullptr) {
                continue;
            }
            if (!watched_.contains(child)) {
                watched_.insert(child);
                connect(child, &QQuickItem::visibleChanged, this, [this, child]() { shown(child); });
                connect(child, &QObject::destroyed, this, [this, child]() { watched_.remove(child); });
            }
            if (child->isVisible() && !raised_.contains(child)) {
                raised_.append(child);
            }
        }
    }
    apply();
}

void ModalGuard::shown(QQuickItem* const item)
{
    raised_.removeAll(item);
    if (item->isVisible()) {
        raised_.append(item);
    }
    apply();
}

void ModalGuard::apply()
{
    raised_.removeAll(nullptr);
    qsizetype top = -1;
    for (qsizetype i = raised_.size() - 1; i >= 0; --i) {
        if (popupOf(raised_.at(i))->property("modal").toBool()) {
            top = i;
            break;
        }
    }
    QList<QPointer<QQuickItem>> off(raised_.begin(), top < 0 ? raised_.begin() : raised_.begin() + top);
    for (const QPointer<QQuickItem>& item : std::as_const(turnedOff_)) {
        if (item && !off.contains(item)) {
            item->setEnabled(true);
        }
    }
    for (const QPointer<QQuickItem>& item : std::as_const(off)) {
        item->setEnabled(false);
    }
    turnedOff_ = off;
    if (const bool open = top >= 0; open != open_) {
        open_ = open;
        emit openChanged();
    }
}

}  // namespace bazarish::app
