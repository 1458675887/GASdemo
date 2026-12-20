#include "SkillTable.h"
#include <QColor>
#include <QHash>
#include <QRegularExpression>
#include <cmath>

namespace {
const QRegularExpression keyPattern(QStringLiteral("^(?:([\\p{L}\\p{N}_-]+)_)?([1-9][0-9]*)$"));
const QRegularExpression numeric(QStringLiteral("^(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?$"));

// The three UE columns are scalar values. Reject multiline fields and extra columns.
bool parseLine(const QString &line, QStringList &out) {
    int pos = 0;
    while (true) {
        QString field;
        if (pos < line.size() && line[pos] == '"') {
            ++pos;
            for (;;) {
                if (pos >= line.size()) return false;
                const auto ch = line[pos++];
                if (ch != '"') field += ch;
                else if (pos < line.size() && line[pos] == '"') { field += ch; ++pos; }
                else break;
            }
        } else {
            while (pos < line.size() && line[pos] != ',') {
                if (line[pos] == '"') return false;
                field += line[pos++];
            }
        }
        out << field.trimmed();
        if (pos == line.size()) return true;
        if (line[pos++] != ',') return false;
    }
}
}

QVariant SkillTable::headerData(int c, Qt::Orientation o, int role) const {
    if (role != Qt::DisplayRole) return {};
    if (o == Qt::Vertical) return c+1;
    const QStringList names = {"行名 / 技能等级","冷却时间 (秒)","充能上限"};
    return names.value(c);
}

QVariant SkillTable::data(const QModelIndex &i, int role) const {
    if (!i.isValid()) return {};
    if (role == Qt::DisplayRole || role == Qt::EditRole) return rows[i.row()][i.column()];
    if (role == Qt::TextAlignmentRole) return int(Qt::AlignCenter);
    if (!issue(i.row()).isEmpty()) {
        if (role == Qt::ForegroundRole) return QColor("#ff9984");
        if (role == Qt::ToolTipRole) return issue(i.row());
    }
    return {};
}
Qt::ItemFlags SkillTable::flags(const QModelIndex &i) const {
    return QAbstractTableModel::flags(i) | Qt::ItemIsEditable;
}
bool SkillTable::setData(const QModelIndex &i, const QVariant &v, int role) {
    if (!i.isValid() || role != Qt::EditRole) return false;
    const QString s = v.toString().trimmed();
    if (rows[i.row()][i.column()] == s) return true;
    rows[i.row()][i.column()] = s;
    dirty = true;
    validate();
    emit dataChanged(index(0,0),index(rows.size()-1,2));
    return true;
}
void SkillTable::validate() {
    errors.clear();
    QHash<QString,int> counts;
    for (const auto &r: rows) ++counts[r[0].toCaseFolded()];
    for (const auto &r: rows) {
        QStringList bad;
        auto m = keyPattern.match(r[0]);
        if (!m.hasMatch() || m.captured(2).toInt() < 1 || r[0].size() > 1023)
            bad << "行名应为正整数或 前缀_等级";
        if (counts[r[0].toCaseFolded()] > 1) bad << "行名重复";
        bool ok = false;
        float seconds = r[1].toFloat(&ok);
        if (!ok || !numeric.match(r[1]).hasMatch() || !std::isfinite(seconds))
            bad << "冷却需为非负数";
        r[2].toInt(&ok);
        static const QRegularExpression integer("^[0-9]+$");
        if (!ok || !integer.match(r[2]).hasMatch()) bad << "充能需为非负整数";
        errors << bad.join("，");
    }
}
int SkillTable::invalidCount() const { return errors.size()-errors.count(QString()); }

bool SkillTable::load(const QByteArray &bytes, QString &error) {
    QString text = QString::fromUtf8(bytes.constData(),bytes.size());
    if (text.contains(QChar::ReplacementCharacter) || text.contains(QChar::Null)) {
        error = "请使用 UTF-8 编码的 CSV。"; return false;
    }
    text.replace("\r\n","\n").replace('\r','\n');
    QVector<QStringList> next;
    int cooldown = -1, charges = -1, lineNo = 0;
    for (const auto &line : text.split('\n')) {
        ++lineNo;
        if (line.trimmed().isEmpty()) continue;
        QStringList cells;
        if (!parseLine(line,cells) || cells.size()!=3) {
            error = QString("第 %1 行格式错误。仅支持三列，不能包含多行字段。").arg(lineNo);
            return false;
        }
        if (cooldown < 0) {
            for (auto &c : cells) c = c.toLower().remove(' ');
            cooldown = cells.indexOf("cooldown");
            charges = cells.indexOf("maxcharges");
            if (cooldown<1 || charges<1 || !QStringList{"---","name","rowname",""}.contains(cells[0])) {
                error = "表头需要 ---,Cooldown,MaxCharges。请确认行结构为 ChargeCooldownLevelRow。";
                return false;
            }
        } else next.append({cells[0],cells[cooldown],cells[charges]});
    }
    if (next.isEmpty()) { error = "表格中没有数据行。"; return false; }
    beginResetModel();
    rows.swap(next); validate(); dirty=false;
    endResetModel();
    return true;
}
QByteArray SkillTable::csv() const {
    if (rows.isEmpty() || invalidCount()) return {};
    QByteArray out("---,Cooldown,MaxCharges\r\n");
    for (const auto &row : rows) out += row.join(',').toUtf8()+"\r\n";
    return out;
}
int SkillTable::appendLevel(int from) {
    QStringList row = rows.value(from,QStringList{"1","3","1"});
    const auto prefix=keyPattern.match(row[0]).captured(1);
    int level=0;
    for (const auto &r:rows) {
        auto m=keyPattern.match(r[0]);
        if (m.captured(1).compare(prefix,Qt::CaseInsensitive)==0)
            level=qMax(level,m.captured(2).toInt());
    }
    row[0]=(prefix.isEmpty()?QString():prefix+"_")+QString::number(qint64(level)+1);
    int n=rows.size();
    beginInsertRows({},n,n); rows.append(row); dirty=true; validate(); endInsertRows();
    return n;
}
void SkillTable::erase(int row) {
    if (row<0 || row>=rows.size()) return;
    beginRemoveRows({},row,row); rows.removeAt(row); dirty=true; validate(); endRemoveRows();
    if (!rows.isEmpty()) emit dataChanged(index(0,0),index(rows.size()-1,2));
}
