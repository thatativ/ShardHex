#pragma once
#include <QAbstractScrollArea>
#include <QByteArray>
#include <QSet>
#include <QTextCodec>
#include <QVector>

struct HexEditOp {
    qint64 offset;
    uchar oldVal;
    uchar newVal;
};

class HexView : public QAbstractScrollArea {
    Q_OBJECT
public:
    explicit HexView(QWidget* parent = nullptr);

    bool loadFile(const QString& path);
    bool saveFile(const QString& path = QString());
    void setCyrillicMode(bool enabled);
    bool isCyrillicMode() const { return cyrillic_mode_; }
    void gotoOffset(qint64 offset);
    bool findBytes(const QByteArray& needle);
    void copySelectionHex() const;
    void undoEdit();

    qint64 fileSize() const { return buffer_.size(); }
    qint64 cursorOffset() const { return cursor_; }
    bool isModified() const { return !dirty_offsets_.isEmpty(); }
    QString filePath() const { return file_path_; }
    QByteArray readBytesAt(qint64 offset, int count) const;

signals:
    void cursorChanged(qint64 offset);
    void modificationChanged(bool modified);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    QString file_path_;
    QByteArray buffer_;
    QSet<qint64> dirty_offsets_;
    QVector<HexEditOp> undo_stack_;

    qint64 cursor_ = 0;
    qint64 sel_anchor_ = 0;
    bool high_nibble_ = true;
    bool cyrillic_mode_ = false;
    QTextCodec* cp1251_ = nullptr;

    static constexpr int kBytesPerRow = 16;

    int charWidth() const;
    int lineHeight() const;
    int offsetColX() const;
    int hexColX() const;
    int asciiColX() const;
    void updateScrollbars();
    void ensureCursorVisible();
    qint64 offsetFromPoint(const QPoint& pos) const;
};
