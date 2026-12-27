// Bazarish project (c) 2026
#pragma once

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>

namespace bazarish::app {

struct PendingAttachment {
    QString key;
    bool picture = false;
    bool folder = false;
    QString name;
    QString mime;
    qint64 size = 0;
    QByteArray bytes;
    QString path;
};

// Pictures come first and files after them, as an album shows them.
class PendingAttachments : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int pictures READ pictures NOTIFY changed)
public:
    enum Roles { KeyRole = Qt::UserRole + 1, PictureRole, FolderRole, NameRole, SizeRole };
    explicit PendingAttachments(QString account, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool isEmpty() const { return items_.isEmpty(); }
    int pictures() const;
    qsizetype size() const { return items_.size(); }
    const PendingAttachment& first() const { return items_.front(); }
    void append(PendingAttachment item);
    void remove(int row);
    void move(int from, int to);
    QVector<PendingAttachment> takeAll();

signals:
    void changed();

private:
    const QString account_;
    QVector<PendingAttachment> items_;
};

}  // namespace bazarish::app
