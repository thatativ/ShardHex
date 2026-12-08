#include "hex_view.hpp"
#include <QApplication>
#include <QCloseEvent>
#include <QDataStream>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QStatusBar>
#include <QTabWidget>

class HexWindow : public QMainWindow {
public:
    HexWindow() {
        setWindowTitle(QStringLiteral("ShardHex"));
        resize(1240, 740);
        setAcceptDrops(true);

        tabs_ = new QTabWidget(this);
        tabs_->setTabsClosable(true);
        tabs_->setMovable(true);
        tabs_->setDocumentMode(true);
        setCentralWidget(tabs_);

        status_ = new QLabel(QStringLiteral(" Ready"));
        statusBar()->addPermanentWidget(status_);

        setupInspectorDock();
        setupMenus();

        connect(tabs_, &QTabWidget::tabCloseRequested, this, &HexWindow::closeTab);
        connect(tabs_, &QTabWidget::currentChanged, this, [this](int) {
            if (auto* v = currentView()) updateInspector(v->cursorOffset());
        });

        createNewTab();
    }

    void openPath(const QString& path) {
        HexView* v = currentView();
        if (!v || v->fileSize() > 0 || v->isModified()) {
            v = createNewTab();
        }
        if (!v->loadFile(path)) {
            QMessageBox::warning(this, QStringLiteral("Error"), QStringLiteral("Cannot open file: ") + path);
            return;
        }
        int idx = tabs_->indexOf(v);
        if (idx >= 0) tabs_->setTabText(idx, QFileInfo(path).fileName());
        updateInspector(0);
    }

protected:
    void closeEvent(QCloseEvent* e) override {
        for (int i = tabs_->count() - 1; i >= 0; --i) {
            tabs_->setCurrentIndex(i);
            if (!maybeSave(qobject_cast<HexView*>(tabs_->widget(i)))) {
                e->ignore();
                return;
            }
        }
        e->accept();
    }
    void dragEnterEvent(QDragEnterEvent* e) override {
        if (e->mimeData()->hasUrls()) e->acceptProposedAction();
    }
    void dropEvent(QDropEvent* e) override {
        for (const QUrl& u : e->mimeData()->urls()) {
            if (u.isLocalFile()) openPath(u.toLocalFile());
        }
    }

private:
    QTabWidget* tabs_ = nullptr;
    QLabel* status_ = nullptr;
    QLabel* lbl_off_ = nullptr;
    QLabel* lbl_i8_ = nullptr;
    QLabel* lbl_u8_ = nullptr;
    QLabel* lbl_i16_ = nullptr;
    QLabel* lbl_u16_ = nullptr;
    QLabel* lbl_i32_ = nullptr;
    QLabel* lbl_u32_ = nullptr;
    QLabel* lbl_i64_ = nullptr;
    QLabel* lbl_f32_ = nullptr;
    QLabel* lbl_f64_ = nullptr;
    QLabel* lbl_bin_ = nullptr;

    HexView* currentView() const { return qobject_cast<HexView*>(tabs_->currentWidget()); }

    HexView* createNewTab(const QString& title = QStringLiteral("empty")) {
        auto* v = new HexView(this);
        connect(v, &HexView::cursorChanged, this, [this, v](qint64 off) {
            if (v == currentView()) updateInspector(off);
        });
        connect(v, &HexView::modificationChanged, this, [this, v](bool mod) {
            int idx = tabs_->indexOf(v);
            if (idx >= 0) {
                QString base = v->filePath().isEmpty() ? QStringLiteral("empty") : QFileInfo(v->filePath()).fileName();
                tabs_->setTabText(idx, mod ? (base + QStringLiteral("*")) : base);
            }
        });
        int idx = tabs_->addTab(v, title);
        tabs_->setCurrentIndex(idx);
        v->setFocus();
        return v;
    }

    bool maybeSave(HexView* v) {
        if (!v || !v->isModified()) return true;
        auto ret = QMessageBox::warning(this, QStringLiteral("Unsaved Binary Changes"),
            QStringLiteral("Save patched bytes to '%1'?").arg(QFileInfo(v->filePath()).fileName()),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (ret == QMessageBox::Save) return v->saveFile();
        return ret != QMessageBox::Cancel;
    }

    void closeTab(int idx) {
        auto* v = qobject_cast<HexView*>(tabs_->widget(idx));
        if (!maybeSave(v)) return;
        tabs_->removeTab(idx);
        delete v;
        if (tabs_->count() == 0) createNewTab();
    }

    void setupInspectorDock() {
        auto* dock = new QDockWidget(QStringLiteral("Data Inspector"), this);
        dock->setFeatures(QDockWidget::DockWidgetMovable);
        dock->setMinimumWidth(250);

        auto* box = new QWidget(dock);
        auto* form = new QFormLayout(box);
        auto mkVal = [box]() {
            auto* l = new QLabel(QStringLiteral("-"), box);
            l->setTextInteractionFlags(Qt::TextSelectableByMouse);
            l->setStyleSheet(QStringLiteral("font-family: Consolas; color: #eb872d;"));
            return l;
        };

        form->addRow(QStringLiteral("Offset (Hex):"), lbl_off_ = mkVal());
        form->addRow(QStringLiteral("Binary (8-bit):"), lbl_bin_ = mkVal());
        form->addRow(QStringLiteral("int8:"), lbl_i8_ = mkVal());
        form->addRow(QStringLiteral("uint8:"), lbl_u8_ = mkVal());
        form->addRow(QStringLiteral("int16:"), lbl_i16_ = mkVal());
        form->addRow(QStringLiteral("uint16:"), lbl_u16_ = mkVal());
        form->addRow(QStringLiteral("int32:"), lbl_i32_ = mkVal());
        form->addRow(QStringLiteral("uint32:"), lbl_u32_ = mkVal());
        form->addRow(QStringLiteral("int64:"), lbl_i64_ = mkVal());
        form->addRow(QStringLiteral("float32:"), lbl_f32_ = mkVal());
        form->addRow(QStringLiteral("double64:"), lbl_f64_ = mkVal());

        dock->setWidget(box);
        addDockWidget(Qt::RightDockWidgetArea, dock);
    }
    void updateInspector(qint64 off) {
        HexView* v = currentView();
        if (!v || v->fileSize() <= 0) return;

        QByteArray b = v->readBytesAt(off, 8);
        quint8 u8 = b.size() >= 1 ? static_cast<quint8>(b[0]) : 0;
        qint8 i8 = static_cast<qint8>(u8);

        lbl_off_->setText(QStringLiteral("0x%1 (%2)").arg(off, 8, 16, QLatin1Char('0')).toUpper().arg(off));
        lbl_bin_->setText(QStringLiteral("%1").arg(u8, 8, 2, QLatin1Char('0')));
        lbl_i8_->setText(QString::number(i8));
        lbl_u8_->setText(QString::number(u8));

        auto readVal = [&b](auto& out, int minBytes) -> bool {
            if (b.size() < minBytes) return false;
            QDataStream ds(b);
            ds.setByteOrder(QDataStream::LittleEndian);
            ds.setFloatingPointPrecision(minBytes == 4 ? QDataStream::SinglePrecision : QDataStream::DoublePrecision);
            ds >> out;
            return true;
        };

        qint16 i16 = 0; quint16 u16 = 0; qint32 i32 = 0; quint32 u32 = 0; qint64 i64 = 0; float f32 = 0; double f64 = 0;
        lbl_i16_->setText(readVal(i16, 2) ? QString::number(i16) : QStringLiteral("-"));
        lbl_u16_->setText(readVal(u16, 2) ? QString::number(u16) : QStringLiteral("-"));
        lbl_i32_->setText(readVal(i32, 4) ? QString::number(i32) : QStringLiteral("-"));
        lbl_u32_->setText(readVal(u32, 4) ? QString::number(u32) : QStringLiteral("-"));
        lbl_i64_->setText(readVal(i64, 8) ? QString::number(i64) : QStringLiteral("-"));
        lbl_f32_->setText(readVal(f32, 4) ? QString::number(f32, 'g', 6) : QStringLiteral("-"));
        lbl_f64_->setText(readVal(f64, 8) ? QString::number(f64, 'g', 10) : QStringLiteral("-"));

        status_->setText(QStringLiteral(" %1  |  Offset: 0x%2  |  Size: %3 bytes ")
            .arg(v->filePath())
            .arg(off, 8, 16, QLatin1Char('0')).toUpper()
            .arg(v->fileSize()));
    }

    void setupMenus() {
        QMenu* fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
        fileMenu->addAction(QStringLiteral("&Open Binary..."), this, [this]() {
            QString p = QFileDialog::getOpenFileName(this, QStringLiteral("Open Binary File"));
            if (!p.isEmpty()) openPath(p);
        }, QKeySequence::Open);
        fileMenu->addAction(QStringLiteral("&Save"), this, [this]() {
            if (auto* v = currentView()) v->saveFile();
        }, QKeySequence::Save);
        fileMenu->addAction(QStringLiteral("Save &As..."), this, [this]() {
            if (auto* v = currentView()) {
                QString p = QFileDialog::getSaveFileName(this, QStringLiteral("Save Patched Binary"));
                if (!p.isEmpty()) v->saveFile(p);
            }
        }, QKeySequence::SaveAs);
        fileMenu->addSeparator();
        fileMenu->addAction(QStringLiteral("E&xit"), this, &QWidget::close, QKeySequence::Quit);

        QMenu* editMenu = menuBar()->addMenu(QStringLiteral("&Edit"));
        editMenu->addAction(QStringLiteral("&Undo Byte Edit"), this, [this]() {
            if (auto* v = currentView()) v->undoEdit();
        }, QKeySequence::Undo);
        editMenu->addAction(QStringLiteral("&Copy Hex Bytes"), this, [this]() {
            if (auto* v = currentView()) v->copySelectionHex();
        }, QKeySequence::Copy);
        editMenu->addAction(QStringLiteral("&Go to Offset..."), this, [this]() {
            auto* v = currentView(); if (!v) return;
            bool ok = false;
            QString s = QInputDialog::getText(this, QStringLiteral("Go to Offset"), QStringLiteral("Hex offset (e.g. 1A0):"), QLineEdit::Normal, {}, &ok);
            if (ok && !s.isEmpty()) { qint64 off = s.trimmed().toLongLong(&ok, 16); if (ok) v->gotoOffset(off); }
        }, QKeySequence(Qt::CTRL + Qt::Key_G));
        editMenu->addAction(QStringLiteral("&Find Text or Hex..."), this, [this]() {
            auto* v = currentView(); if (!v) return;
            bool ok = false;
            QString q = QInputDialog::getText(this, QStringLiteral("Find"), QStringLiteral("ASCII text or hex bytes (prefix with hex: e.g. hex:4D 5A):"), QLineEdit::Normal, {}, &ok);
            if (!ok || q.isEmpty()) return;
            QByteArray needle = q.startsWith(QStringLiteral("hex:"), Qt::CaseInsensitive) ? QByteArray::fromHex(q.mid(4).toLatin1()) : q.toUtf8();
            if (!v->findBytes(needle)) QMessageBox::information(this, QStringLiteral("Find"), QStringLiteral("Pattern not found."));
        }, QKeySequence::Find);

        QMenu* viewMenu = menuBar()->addMenu(QStringLiteral("&View"));
        QAction* cpAct = viewMenu->addAction(QStringLiteral("Decode as &Windows-1251 (Cyrillic)"));
        cpAct->setCheckable(true);
        connect(cpAct, &QAction::toggled, this, [this](bool on) {
            if (auto* v = currentView()) v->setCyrillicMode(on);
        });
    }
};

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));
    QPalette p;
    p.setColor(QPalette::Window, QColor(24, 26, 31));
    p.setColor(QPalette::WindowText, QColor(220, 224, 232));
    p.setColor(QPalette::Base, QColor(17, 19, 23));
    p.setColor(QPalette::Text, QColor(222, 226, 234));
    p.setColor(QPalette::Button, QColor(33, 36, 43));
    p.setColor(QPalette::ButtonText, QColor(220, 224, 232));
    p.setColor(QPalette::Highlight, QColor(235, 135, 45));
    p.setColor(QPalette::HighlightedText, QColor(15, 15, 15));
    app.setPalette(p);

    HexWindow win;
    if (argc > 1) win.openPath(QString::fromLocal8Bit(argv[1]));
    win.show();
    return app.exec();
}
