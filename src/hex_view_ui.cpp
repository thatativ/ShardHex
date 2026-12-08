#include "hex_view.hpp"
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>

qint64 HexView::offsetFromPoint(const QPoint& pos) const {
    qint64 sz = buffer_.size();
    if (sz <= 0) return 0;
    int cw = charWidth();
    int lh = lineHeight();
    qint64 row = verticalScrollBar()->value() + (pos.y() / lh);
    int col = 0;

    if (pos.x() >= asciiColX()) {
        col = (pos.x() - asciiColX()) / cw;
    } else if (pos.x() >= hexColX()) {
        int relX = pos.x() - hexColX();
        if (relX > 8 * 3 * cw) relX -= cw;
        col = relX / (3 * cw);
    }
    col = qBound(0, col, kBytesPerRow - 1);
    return qBound<qint64>(0, row * kBytesPerRow + col, sz - 1);
}

void HexView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && !buffer_.isEmpty()) {
        cursor_ = offsetFromPoint(event->pos());
        high_nibble_ = true;
        if (!(event->modifiers() & Qt::ShiftModifier)) {
            sel_anchor_ = cursor_;
        }
        viewport()->update();
        emit cursorChanged(cursor_);
    }
}

void HexView::mouseMoveEvent(QMouseEvent* event) {
    if ((event->buttons() & Qt::LeftButton) && !buffer_.isEmpty()) {
        cursor_ = offsetFromPoint(event->pos());
        high_nibble_ = true;
        viewport()->update();
        emit cursorChanged(cursor_);
    }
}

void HexView::keyPressEvent(QKeyEvent* event) {
    qint64 sz = buffer_.size();
    if (sz <= 0) return;

    // Direct Hex Nibble Editing (0-9, A-F)
    if (!(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
        QString txt = event->text().toUpper();
        if (txt.size() == 1) {
            QChar ch = txt[0];
            int nibble = -1;
            if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) nibble = ch.unicode() - '0';
            else if (ch >= QLatin1Char('A') && ch <= QLatin1Char('F')) nibble = 10 + (ch.unicode() - 'A');

            if (nibble >= 0) {
                uchar oldByte = static_cast<uchar>(buffer_[static_cast<int>(cursor_)]);
                uchar newByte = high_nibble_
                    ? static_cast<uchar>((nibble << 4) | (oldByte & 0x0F))
                    : static_cast<uchar>((oldByte & 0xF0) | nibble);

                bool wasClean = dirty_offsets_.isEmpty();
                undo_stack_.append({cursor_, oldByte, newByte});
                buffer_[static_cast<int>(cursor_)] = static_cast<char>(newByte);
                dirty_offsets_.insert(cursor_);

                if (high_nibble_) {
                    high_nibble_ = false;
                } else {
                    high_nibble_ = true;
                    if (cursor_ + 1 < sz) ++cursor_;
                }
                sel_anchor_ = cursor_;
                ensureCursorVisible();
                viewport()->update();
                emit cursorChanged(cursor_);
                if (wasClean) emit modificationChanged(true);
                return;
            }
        }
    }

    qint64 next = cursor_;
    switch (event->key()) {
        case Qt::Key_Left:  next = qMax<qint64>(0, cursor_ - 1); break;
        case Qt::Key_Right: next = qMin<qint64>(sz - 1, cursor_ + 1); break;
        case Qt::Key_Up:    next = qMax<qint64>(0, cursor_ - kBytesPerRow); break;
        case Qt::Key_Down:  next = qMin<qint64>(sz - 1, cursor_ + kBytesPerRow); break;
        case Qt::Key_PageUp:   next = qMax<qint64>(0, cursor_ - kBytesPerRow * 16); break;
        case Qt::Key_PageDown: next = qMin<qint64>(sz - 1, cursor_ + kBytesPerRow * 16); break;
        default: QAbstractScrollArea::keyPressEvent(event); return;
    }
    cursor_ = next;
    high_nibble_ = true;
    if (!(event->modifiers() & Qt::ShiftModifier)) sel_anchor_ = cursor_;
    ensureCursorVisible();
    viewport()->update();
    emit cursorChanged(cursor_);
}

void HexView::paintEvent(QPaintEvent*) {
    QPainter p(viewport());
    p.fillRect(viewport()->rect(), QColor(17, 19, 23));

    int cw = charWidth();
    int lh = lineHeight();
    int ox = offsetColX();
    int hx = hexColX();
    int ax = asciiColX();
    qint64 sz = buffer_.size();

    p.fillRect(0, 0, viewport()->width(), lh, QColor(24, 26, 31));
    p.setPen(QColor(235, 135, 45));
    p.drawText(ox, lh - 5, QStringLiteral("Offset"));
    p.drawText(hx, lh - 5, QStringLiteral("00 01 02 03 04 05 06 07  08 09 0A 0B 0C 0D 0E 0F"));
    p.drawText(ax, lh - 5, cyrillic_mode_ ? QStringLiteral("CP1251") : QStringLiteral("ASCII"));

    if (sz <= 0) {
        p.setPen(QColor(110, 118, 130));
        p.drawText(viewport()->rect(), Qt::AlignCenter, QStringLiteral("Drop binary files here or press Ctrl+O (type 0-9 / A-F to edit bytes)"));
        return;
    }

    qint64 firstRow = verticalScrollBar()->value();
    int visibleRows = viewport()->height() / lh;
    qint64 selMin = qMin(cursor_, sel_anchor_);
    qint64 selMax = qMax(cursor_, sel_anchor_);

    for (int r = 0; r < visibleRows; ++r) {
        qint64 row = firstRow + r;
        qint64 base = row * kBytesPerRow;
        if (base >= sz) break;

        int y = (r + 1) * lh;
        int baseline = y + lh - 5;

        if (cursor_ / kBytesPerRow == row) {
            p.fillRect(0, y, viewport()->width(), lh, QColor(28, 31, 38));
        }

        p.setPen(QColor(115, 125, 140));
        p.drawText(ox, baseline, QStringLiteral("%1").arg(base, 8, 16, QLatin1Char('0')).toUpper());

        for (int c = 0; c < kBytesPerRow; ++c) {
            qint64 off = base + c;
            if (off >= sz) break;

            uchar b = static_cast<uchar>(buffer_[static_cast<int>(off)]);
            int bx = hx + c * 3 * cw + (c >= 8 ? cw : 0);
            int cx = ax + c * cw;
            bool selected = (off >= selMin && off <= selMax);
            bool dirty = dirty_offsets_.contains(off);

            if (selected) {
                p.fillRect(bx - 2, y + 1, cw * 2 + 4, lh - 2, QColor(235, 135, 45));
                p.fillRect(cx, y + 1, cw, lh - 2, QColor(90, 60, 35));
                p.setPen(QColor(15, 15, 15));
            } else if (dirty) {
                p.setPen(QColor(255, 85, 85));
            } else if (b == 0x00) {
                p.setPen(QColor(72, 78, 90));
            } else if (b >= 0x20 && b <= 0x7E) {
                p.setPen(QColor(135, 205, 160));
            } else {
                p.setPen(QColor(215, 220, 228));
            }

            p.drawText(bx, baseline, QStringLiteral("%1").arg(b, 2, 16, QLatin1Char('0')).toUpper());

            QChar ch = QLatin1Char('.');
            if (cyrillic_mode_ && cp1251_ && b >= 0x20) {
                QString s = cp1251_->toUnicode(reinterpret_cast<const char*>(&b), 1);
                if (!s.isEmpty() && s[0].isPrint()) ch = s[0];
            } else if (b >= 0x20 && b <= 0x7E) {
                ch = QLatin1Char(static_cast<char>(b));
            }
            p.setPen(selected ? QColor(255, 220, 170) : (dirty ? QColor(255, 110, 110) : QColor(185, 192, 204)));
            p.drawText(cx, baseline, QString(ch));
        }
    }
}

#include "moc_hex_view.cpp"
