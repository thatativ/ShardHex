#include "hex_view.hpp"
#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QScrollBar>
#include <QtMath>
#include <cstring>

HexView::HexView(QWidget* parent) : QAbstractScrollArea(parent) {
    QFont f(QStringLiteral("Consolas"), 11);
    f.setStyleHint(QFont::Monospace);
    setFont(f);
    cp1251_ = QTextCodec::codecForName("Windows-1251");
    setFocusPolicy(Qt::StrongFocus);
    viewport()->setCursor(Qt::IBeamCursor);
}

bool HexView::loadFile(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;

    qint64 sz = f.size();
    if (sz > 0) {
        uchar* mapped = f.map(0, sz);
        if (mapped) {
            buffer_ = QByteArray(reinterpret_cast<const char*>(mapped), static_cast<int>(sz));
            f.unmap(mapped);
        } else {
            buffer_ = f.readAll();
        }
    } else {
        buffer_.clear();
    }
    f.close();

    file_path_ = path;
    dirty_offsets_.clear();
    undo_stack_.clear();
    cursor_ = 0;
    sel_anchor_ = 0;
    high_nibble_ = true;

    verticalScrollBar()->setValue(0);
    updateScrollbars();
    viewport()->update();
    emit cursorChanged(cursor_);
    emit modificationChanged(false);
    return true;
}

bool HexView::saveFile(const QString& path) {
    QString target = path.isEmpty() ? file_path_ : path;
    if (target.isEmpty()) return false;

    QFile out(target);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    out.write(buffer_);
    out.close();

    file_path_ = target;
    dirty_offsets_.clear();
    undo_stack_.clear();
    viewport()->update();
    emit modificationChanged(false);
    return true;
}

void HexView::undoEdit() {
    if (undo_stack_.isEmpty()) return;
    HexEditOp op = undo_stack_.takeLast();
    if (op.offset >= 0 && op.offset < buffer_.size()) {
        buffer_[static_cast<int>(op.offset)] = static_cast<char>(op.oldVal);
        cursor_ = op.offset;
        sel_anchor_ = op.offset;
        high_nibble_ = true;
    }
    if (undo_stack_.isEmpty()) {
        dirty_offsets_.clear();
        emit modificationChanged(false);
    }
    ensureCursorVisible();
    viewport()->update();
    emit cursorChanged(cursor_);
}

void HexView::setCyrillicMode(bool enabled) {
    cyrillic_mode_ = enabled;
    viewport()->update();
}

int HexView::charWidth() const { return fontMetrics().horizontalAdvance(QLatin1Char('0')); }
int HexView::lineHeight() const { return fontMetrics().height() + 4; }
int HexView::offsetColX() const { return 12; }
int HexView::hexColX() const { return offsetColX() + charWidth() * 12; }
int HexView::asciiColX() const { return hexColX() + charWidth() * (kBytesPerRow * 3 + 3); }

void HexView::updateScrollbars() {
    qint64 sz = buffer_.size();
    if (sz <= 0) {
        verticalScrollBar()->setRange(0, 0);
        return;
    }
    qint64 totalRows = (sz + kBytesPerRow - 1) / kBytesPerRow;
    int visibleRows = qMax(1, viewport()->height() / lineHeight());
    verticalScrollBar()->setPageStep(visibleRows);
    verticalScrollBar()->setRange(0, static_cast<int>(qMax<qint64>(0, totalRows - visibleRows + 1)));
}

void HexView::resizeEvent(QResizeEvent* event) {
    QAbstractScrollArea::resizeEvent(event);
    updateScrollbars();
}

void HexView::ensureCursorVisible() {
    qint64 row = cursor_ / kBytesPerRow;
    int topRow = verticalScrollBar()->value();
    int visibleRows = qMax(1, viewport()->height() / lineHeight());
    if (row < topRow) {
        verticalScrollBar()->setValue(static_cast<int>(row));
    } else if (row >= topRow + visibleRows - 1) {
        verticalScrollBar()->setValue(static_cast<int>(row - visibleRows + 2));
    }
}

void HexView::gotoOffset(qint64 offset) {
    qint64 sz = buffer_.size();
    if (sz <= 0) return;
    cursor_ = qBound<qint64>(0, offset, sz - 1);
    sel_anchor_ = cursor_;
    high_nibble_ = true;
    ensureCursorVisible();
    viewport()->update();
    emit cursorChanged(cursor_);
}

bool HexView::findBytes(const QByteArray& needle) {
    qint64 sz = buffer_.size();
    if (sz <= 0 || needle.isEmpty() || needle.size() > sz) return false;
    qint64 start = qMin(cursor_ + 1, sz - 1);
    int idx = buffer_.indexOf(needle, static_cast<int>(start));
    if (idx < 0) idx = buffer_.indexOf(needle, 0);
    if (idx < 0) return false;

    cursor_ = idx;
    sel_anchor_ = cursor_ + needle.size() - 1;
    high_nibble_ = true;
    ensureCursorVisible();
    viewport()->update();
    emit cursorChanged(cursor_);
    return true;
}

void HexView::copySelectionHex() const {
    qint64 sz = buffer_.size();
    if (sz <= 0) return;
    qint64 a = qMin(cursor_, sel_anchor_);
    qint64 b = qMax(cursor_, sel_anchor_);
    qint64 len = qMin<qint64>(b - a + 1, 65536);

    QStringList parts;
    for (qint64 i = 0; i < len; ++i) {
        uchar byte = static_cast<uchar>(buffer_[static_cast<int>(a + i)]);
        parts.append(QStringLiteral("%1").arg(byte, 2, 16, QLatin1Char('0')).toUpper());
    }
    QApplication::clipboard()->setText(parts.join(QLatin1Char(' ')));
}

QByteArray HexView::readBytesAt(qint64 offset, int count) const {
    if (offset < 0 || offset >= buffer_.size()) return {};
    return buffer_.mid(static_cast<int>(offset), count);
}
