#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QStringList>
#include <deque>
#include <vector>
#include <vterm.h>

class QSocketNotifier;

// A terminal: libvterm does the escape-code emulation, a pty runs the shell,
// and this item paints the cells.
class TerminalItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QColor accent MEMBER m_accent NOTIFY accentChanged)

public:
    explicit TerminalItem(QQuickItem *parent = nullptr);
    ~TerminalItem() override;
    void paint(QPainter *painter) override;

signals:
    void accentChanged();
    void exited();

protected:
    void componentComplete() override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    using Line = std::vector<VTermScreenCell>;
    void start();
    void readShell();
    void writeShell(const char *data, size_t length);
    void resizeGrid();
    VTermScreenCell cellAt(int row, int col) const;  // row counts scrollback first
    QColor toColor(VTermColor color) const;
    QPoint gridPos(const QPointF &p) const;
    QString selectedText() const;

    static int onDamage(VTermRect, void *user);
    static int onCursor(VTermPos pos, VTermPos, int visible, void *user);
    static int onPushLine(int cols, const VTermScreenCell *cells, void *user);

    VTerm *m_vt = nullptr;
    VTermScreen *m_screen = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    int m_fd = -1;
    int m_pid = -1;
    int m_rows = 24, m_cols = 80;
    qreal m_cellW = 9, m_cellH = 18;
    int m_scroll = 0;  // lines scrolled back from the bottom
    std::deque<Line> m_history;
    VTermPos m_cursor{0, 0};
    bool m_cursorVisible = true;
    QPoint m_selStart{-1, -1}, m_selEnd{-1, -1};  // x = column, y = absolute row
    QColor m_accent{0xd8, 0x5b, 0xd5};
    QFont m_font;
};
