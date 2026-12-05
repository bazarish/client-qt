// Bazarish project (c) 2026
#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QSet>
#include <QtQmlIntegration>

namespace bazarish::app {

// A tap handler's press reaches every layer under a popup's shade, so what lies beneath the topmost modal popup is off.
class ModalGuard : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickItem* overlay READ overlay WRITE setOverlay NOTIFY overlayChanged)
    Q_PROPERTY(bool open READ open NOTIFY openChanged)

public:
    using QObject::QObject;

    QQuickItem* overlay() const { return overlay_; }
    void setOverlay(QQuickItem* overlay);
    bool open() const { return open_; }

signals:
    void overlayChanged();
    void openChanged();

private:
    void watchChildren();
    void shown(QQuickItem* item);
    void apply();

    QPointer<QQuickItem> overlay_;
    QSet<const QQuickItem*> watched_;
    // The popups up now, in the order they came up.
    QList<QPointer<QQuickItem>> raised_;
    QList<QPointer<QQuickItem>> turnedOff_;
    bool open_ = false;
};

}  // namespace bazarish::app
