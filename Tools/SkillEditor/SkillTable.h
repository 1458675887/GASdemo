#pragma once
#include <QAbstractTableModel>
#include <QStringList>

class SkillTable final : public QAbstractTableModel {
public:
    explicit SkillTable(QObject *parent = nullptr) : QAbstractTableModel(parent) {}
    int rowCount(const QModelIndex & = {}) const override { return rows.size(); }
    int columnCount(const QModelIndex & = {}) const override { return 3; }
    QVariant headerData(int, Qt::Orientation, int) const override;
    QVariant data(const QModelIndex &, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &) const override;
    bool setData(const QModelIndex &, const QVariant &, int) override;
    bool load(const QByteArray &, QString &error);
    QByteArray csv() const;
    QString issue(int row) const { return errors.value(row); }
    int invalidCount() const;
    int appendLevel(int from);
    void erase(int row);
    bool dirty = false;
private:
    void validate();
    QVector<QStringList> rows;
    QStringList errors;
};
