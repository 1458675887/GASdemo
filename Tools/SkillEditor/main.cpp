#include "SkillTable.h"
#include <QtWidgets>

static bool saveCsv(const QString &path, const SkillTable &model, QString &error) {
    const auto data = model.csv();
    if (data.isEmpty()) { error = "请先修复数据。"; return false; }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data)!=data.size() || !file.commit()) {
        error=file.errorString(); return false;
    }
    return true;
}

class Editor final : public QWidget {
public:
    SkillTable model;
    QTableView table;
    QPushButton *save;
    QLabel *status, *source, *key, *time, *quantity, *simulation;
    QSpinBox *limit;
    QComboBox *mode;
    QString path;

    Editor() {
        setMinimumSize(940,580); resize(1050,640);
        setStyleSheet(R"(
            QWidget{background:#101b29;color:#e6edf7;font:11pt "Microsoft YaHei";}
            QPushButton,QComboBox,QSpinBox{background:#22364a;border:1px solid #354d65;border-radius:6px;padding:8px 13px;}
            QPushButton:hover{background:#314c63;}
            QPushButton#primary{background:#60e1c6;color:#0d2930;font-weight:bold;}
            QPushButton:disabled,QPushButton#primary:disabled{color:#8999ad;background:#243144;}
            QTableView{background:#152437;alternate-background-color:#192a3e;border:1px solid #263f55;selection-background-color:#235469;selection-color:white;}
            QHeaderView::section{background:#203449;color:#acbbcf;padding:10px;border:0;}
            QLineEdit{background:#0e1926;color:#ffffff;selection-background-color:#26627a;}
            QLabel#small{color:#9eb3c9;font-size:10pt;}
            QLabel#title{font-size:20pt;font-weight:bold;}
            QLabel#value{font-size:18pt;color:#60e1c6;font-weight:bold;}
        )");
        auto root=new QVBoxLayout(this);
        root->setContentsMargins(28,23,28,21);root->setSpacing(15);
        auto bar=new QHBoxLayout; root->addLayout(bar);
        auto label=[](QBoxLayout *box, QString s, QString style="small"){
            auto l=new QLabel(s); l->setObjectName(style); box->addWidget(l); return l;
        };
        auto button=[this](QBoxLayout *box,QString s,auto cb){
            auto b=new QPushButton(s);box->addWidget(b);
            QObject::connect(b,&QPushButton::clicked,this,cb);return b;
        };
        label(bar,"技能配置编辑器","title");bar->addStretch();
        button(bar,"冲刺示例",[this]{openExample();});
        button(bar,"导入 CSV",[this]{
            QString file=QFileDialog::getOpenFileName(this,"选择技能表",{},"CSV (*.csv)");
            if (!file.isEmpty() && confirm()) read(file,false);
        })->setShortcut(QKeySequence::Open);
        save=button(bar,"导出 CSV",[this]{write();});save->setObjectName("primary");
        save->setShortcut(QKeySequence::Save);
        source=label(root,"");
        auto body=new QHBoxLayout;root->addLayout(body,1);body->setSpacing(26);
        auto left=new QVBoxLayout;body->addLayout(left,1);
        table.setModel(&model);table.setAlternatingRowColors(true);table.setShowGrid(false);
        table.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table.verticalHeader()->hide();table.verticalHeader()->setDefaultSectionSize(47);
        table.setSelectionBehavior(QAbstractItemView::SelectRows);
        table.setSelectionMode(QAbstractItemView::SingleSelection);
        left->addWidget(&table);
        auto edit=new QHBoxLayout;left->addLayout(edit);
        button(edit,"＋ 添加等级",[this]{select(model.appendLevel(current()));});
        button(edit,"删除所选",[this]{
            int r=current();
            if(r>=0 && QMessageBox::question(this,"删除等级","从当前草稿移除 "+cell(r,0)+"？")==QMessageBox::Yes){
                model.erase(r);select(qMin(r,model.rowCount()-1));
            }
        });
        edit->addStretch();label(edit,"双击编辑   /   Tab 切换");
        auto panel=new QWidget;panel->setFixedWidth(300);body->addWidget(panel);
        auto right=new QVBoxLayout(panel);right->setContentsMargins(0,0,0,0);right->setSpacing(10);
        label(right,"等级预览    /    PREVIEW");
        key=label(right,"","value");
        auto values=new QHBoxLayout;right->addLayout(values);
        time=label(values,"","normal");quantity=label(values,"","normal");
        right->addSpacing(10);
        label(right,"模拟恢复策略");
        mode=new QComboBox;mode->addItems({"逐层恢复（冲刺）","末次使用后整组恢复"});right->addWidget(mode);
        label(right,"模拟 GE 堆叠上限");
        limit=new QSpinBox;limit->setRange(0,INT_MAX);limit->setSpecialValueText("不设上限");right->addWidget(limit);
        simulation=label(right,"","normal");simulation->setWordWrap(true);simulation->setMinimumHeight(80);
        right->addStretch();
        label(right,"模拟参数不写入 CSV。实际上限与恢复策略由游戏内的技能和 GE 决定。")->setWordWrap(true);
        status=label(root,"");status->setWordWrap(true);
        connect(&model,&SkillTable::dataChanged,this,[this]{refresh();});
        connect(table.selectionModel(),&QItemSelectionModel::currentChanged,this,[this]{refresh();});
        connect(mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{refresh();});
        connect(limit,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{refresh();});
        openExample();
    }
    int current() const {return table.currentIndex().row();}
    QString cell(int r,int c) const {return model.data(model.index(r,c)).toString();}
    void select(int r){table.setCurrentIndex(model.index(r,0));refresh();}
    void refresh(){
        int r=current(), count=model.invalidCount();
        setWindowTitle(QString(model.dirty?"* ":"")+"Skill Editor    /    GASdemo");
        source->setText("ChargeCooldownLevelRow     /     "+QFontMetrics(source->font()).elidedText(path,Qt::ElideMiddle,580)+"     /     "+QString::number(model.rowCount())+" 行"+(model.dirty?"    有未导出的修改":""));
        bool ready=model.rowCount()>0 && !count;
        save->setEnabled(ready);
        status->setStyleSheet(ready?"color:#60e1c6":"color:#ffad88");
        status->setText(ready?"校验通过    /    仅编辑本地 CSV，不会改写游戏资产。":"请添加至少一个等级。");
        if(count){
            int bad=model.issue(r).isEmpty()?0:r;
            while(bad<model.rowCount() && model.issue(bad).isEmpty()) ++bad;
            status->setText(QString("%1 行待修正    /    第 %2 行    %3").arg(count).arg(bad+1).arg(model.issue(bad)));
        }
        key->setText(QFontMetrics(key->font()).elidedText(cell(r,0),Qt::ElideMiddle,280));
        time->clear();quantity->clear();simulation->clear();
        if (r<0 || !model.issue(r).isEmpty()) return;
        double sec=cell(r,1).toFloat();int n=cell(r,2).toInt();
        if(limit->value()>0) n=qMin(n,limit->value());
        time->setText(sec>0?QString("冷却  %1 秒").arg(sec):"冷却  GE 默认");
        quantity->setText(n?QString("充能  %1 次").arg(n):"充能  技能默认");
        if (!sec || !n) simulation->setText("有字段为 0，需读取游戏默认值才能确定恢复时间。");
        else simulation->setText(QString("假设瞬间耗尽 %1 次充能\n首次恢复    %2 秒\n全部恢复    %3 秒").arg(n).arg(sec).arg(mode->currentIndex()?sec:sec*n));
    }
    bool confirm(){
        if (!model.dirty) return true;
        auto b=QMessageBox::warning(this,"尚未导出","当前草稿有修改，是否先导出？",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel);
        return b==QMessageBox::Discard || (b==QMessageBox::Save && write());
    }
    void openExample(){
        if(confirm()) read(QCoreApplication::applicationDirPath()+"/Dash.csv",true);
    }
    void read(QString file,bool example){
        QFile f(file);QString err;
        if(!f.open(QIODevice::ReadOnly)) err=f.errorString();
        else if(f.size()>4*1024*1024) err="文件超过 4 MiB。";
        else {
            auto bytes=f.readAll();
            if (f.error()!=QFileDevice::NoError) err=f.errorString();
            else if(model.load(bytes,err)){path=example?"DT_DashCooldown   示例副本":file;select(0);return;}
        }
        QMessageBox::warning(this,"无法导入",err);
    }
    bool write(){
        if(!save->isEnabled())return false;
        auto file=QFileDialog::getSaveFileName(this,"导出配置",QDir::homePath()+"/Skills.csv","CSV (*.csv)");
        if(file.isEmpty())return false;
        if (!file.endsWith(".csv",Qt::CaseInsensitive) || QFileInfo(file)==QFileInfo(QCoreApplication::applicationDirPath()+"/Dash.csv")){
            QMessageBox::warning(this,"请选择其他文件","请另存为 .csv，保留示例文件。");return false;
        }
        QString err;
        if(!saveCsv(file,model,err)){QMessageBox::warning(this,"写入失败",err);return false;}
        path=file;model.dirty=false;refresh();return true;
    }
    void closeEvent(QCloseEvent *e) override {if(!confirm()) e->ignore();}
};

static int test(Editor &e) {
    auto &m=e.model;
    if(m.rowCount()!=4 || e.cell(3,0)!="Dash_4" || m.invalidCount())return 1;
    e.select(3);e.limit->setValue(2);
    if(!e.simulation->text().contains("3 秒"))return 2;
    auto original=m.csv();
    QString err;
    if(m.load("Name,Cooldown,Other\n1,2,3",err)||m.csv()!=original)return 3;
    if(!m.load("\xEF\xBB\xBF\"---\",\"MaxCharges\",\"Cooldown\"\r\n\"Dash_1\",1,3\r\ndash_1,-2,nan",err)||m.invalidCount()!=2||!m.csv().isEmpty())return 4;
    m.erase(1);
    if(m.appendLevel(0)!=1 || e.cell(1,0)!="Dash_2")return 5;
    m.setData(m.index(1,2),"0",Qt::EditRole);
    QTemporaryDir dir;
    if(!dir.isValid() || !saveCsv(dir.filePath("test.csv"),m,err))return 6;
    QFile f(dir.filePath("test.csv"));
    SkillTable copy;
    if(!f.open(QIODevice::ReadOnly)||!copy.load(f.readAll(),err)||copy.csv()!=m.csv())return 7;
    if(m.load("---,Cooldown,MaxCharges\n\"1,0,0",err))return 8;
    return 0;
}

int main(int argc,char **argv){
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc,argv);
    Editor e;
    if (app.arguments().contains("--self-test"))return test(e);
    e.show();
    if (app.arguments().contains("--preview")) {
        e.select(3);app.processEvents();
        return e.grab().save("preview.png")?0:9;
    }
    return app.exec();
}
