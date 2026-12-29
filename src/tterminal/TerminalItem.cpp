#include "TerminalItem.h"

#include <QClipboard>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QSocketNotifier>

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <pty.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>

static const VTermColor kDefaultBg = [] { VTermColor c; vterm_color_rgb(&c, 0x14, 0x12, 0x20); return c; }();
static const VTermColor kDefaultFg = [] { VTermColor c; vterm_color_rgb(&c, 0xec, 0xe9, 0xf5); return c; }();

TerminalItem::TerminalItem(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    setAcceptedMouseButtons(Qt::LeftButton);
    setFlag(ItemIsFocusScope);
    setOpaquePainting(true);
    m_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_font.setPixelSize(15);
    m_font.setKerning(false);
    const QFontMetricsF metrics(m_font);
    m_cellW = metrics.horizontalAdvance(QLatin1Char('M'));
    m_cellH = std::ceil(metrics.height());
    connect(this, &TerminalItem::accentChanged, this, [this] { update(); });
}

TerminalItem::~TerminalItem()
{
    if (m_fd >= 0) close(m_fd);
    if (m_pid > 0) {
        kill(m_pid, SIGHUP);
        waitpid(m_pid, nullptr, WNOHANG);
    }
    if (m_vt) vterm_free(m_vt);
}

void TerminalItem::componentComplete()
{
    QQuickPaintedItem::componentComplete();
    start();
}

void TerminalItem::start()
{
    static const VTermScreenCallbacks callbacks = [] {
        VTermScreenCallbacks c{};
        c.damage = &TerminalItem::onDamage;
        c.movecursor = &TerminalItem::onCursor;
        c.sb_pushline = &TerminalItem::onPushLine;
        return c;
    }();
    m_cols = qMax(2, int(width() / m_cellW));
    m_rows = qMax(2, int(height() / m_cellH));
    m_vt = vterm_new(m_rows, m_cols);
    vterm_set_utf8(m_vt, 1);
    vterm_output_set_callback(m_vt, [](const char *s, size_t n, void *user) {
        static_cast<TerminalItem *>(user)->writeShell(s, n);
    }, this);
    m_screen = vterm_obtain_screen(m_vt);
    vterm_screen_set_callbacks(m_screen, &callbacks, this);
    vterm_screen_enable_altscreen(m_screen, 1);
    VTermColor fg = kDefaultFg, bg = kDefaultBg;
    vterm_state_set_default_colors(vterm_obtain_state(m_vt), &fg, &bg);
    vterm_screen_reset(m_screen, 1);
    // ANSI colours that stay readable on the dark background.
    static const uint32_t palette[16] = {0x2a2738, 0xf0607a, 0x63d494, 0xe8c268, 0x7c9cff, 0xd486e6, 0x5ccfe0, 0xd5d1e2,
                                         0x6b6680, 0xff8b9e, 0x8cf0b5, 0xffdc8a, 0xa3b9ff, 0xeaa8f7, 0x8ae6f2, 0xffffff};
    for (int i = 0; i < 16; ++i) {
        VTermColor c;
        vterm_color_rgb(&c, palette[i] >> 16, (palette[i] >> 8) & 0xff, palette[i] & 0xff);
        vterm_state_set_palette_color(vterm_obtain_state(m_vt), i, &c);
    }

    // Prepare everything before fork: only exec-safe calls belong in the child.
    const QByteArray shell = qEnvironmentVariable("SHELL", QStringLiteral("/bin/bash")).toLocal8Bit();
    winsize ws{ushort(m_rows), ushort(m_cols), 0, 0};
    qputenv("TERM", "xterm-256color");
    qputenv("COLORTERM", "truecolor");
    m_pid = forkpty(&m_fd, nullptr, nullptr, &ws);
    if (m_pid == 0) {
        execl(shell.constData(), shell.constData(), static_cast<char *>(nullptr));
        _exit(127);
    }
    if (m_pid < 0) {
        emit exited();
        return;
    }
    fcntl(m_fd, F_SETFL, O_NONBLOCK);
    fcntl(m_fd, F_SETFD, FD_CLOEXEC);
    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this] { readShell(); });
}

void TerminalItem::readShell()
{
    char buffer[8192];
    const ssize_t n = read(m_fd, buffer, sizeof buffer);
    if (n > 0) {
        vterm_input_write(m_vt, buffer, size_t(n));
        update();
    } else if (n == 0 || (errno != EAGAIN && errno != EINTR)) {
        m_notifier->setEnabled(false);
        waitpid(m_pid, nullptr, WNOHANG);
        m_pid = -1;
        emit exited();
    }
}

void TerminalItem::writeShell(const char *data, size_t length)
{
    while (m_fd >= 0 && length > 0) {
        const ssize_t n = write(m_fd, data, length);
        if (n > 0) {
            data += n;
            length -= size_t(n);
        } else if (errno == EAGAIN) {
            readShell();   // drain echo so the shell can take more of a big paste
            usleep(1000);
        } else if (errno != EINTR) {
            return;
        }
    }
}

void TerminalItem::resizeGrid()
{
    if (!m_vt || m_fd < 0) return;
    const int cols = qMax(2, int(width() / m_cellW)), rows = qMax(2, int(height() / m_cellH));
    if (cols == m_cols && rows == m_rows) return;
    m_cols = cols;
    m_rows = rows;
    vterm_set_size(m_vt, rows, cols);
    winsize ws{ushort(rows), ushort(cols), 0, 0};
    ioctl(m_fd, TIOCSWINSZ, &ws);
    update();
}

void TerminalItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    resizeGrid();
}

int TerminalItem::onDamage(VTermRect, void *user)
{
    static_cast<TerminalItem *>(user)->update();
    return 1;
}

int TerminalItem::onCursor(VTermPos pos, VTermPos, int visible, void *user)
{
    auto *self = static_cast<TerminalItem *>(user);
    self->m_cursor = pos;
    self->m_cursorVisible = visible;
    self->update();
    return 1;
}

int TerminalItem::onPushLine(int cols, const VTermScreenCell *cells, void *user)
{
    auto *self = static_cast<TerminalItem *>(user);
    self->m_history.emplace_back(cells, cells + cols);
    if (self->m_history.size() > 3000) self->m_history.pop_front();
    else if (self->m_scroll > 0) ++self->m_scroll;  // keep the view still
    return 1;
}

VTermScreenCell TerminalItem::cellAt(int row, int col) const
{
    VTermScreenCell cell{};
    cell.width = 1;
    cell.fg = kDefaultFg;
    cell.bg = kDefaultBg;
    const int history = int(m_history.size());
    if (row < history) {
        if (col < int(m_history[row].size())) cell = m_history[row][col];
    } else if (m_screen) {
        vterm_screen_get_cell(m_screen, VTermPos{row - history, col}, &cell);
    }
    return cell;
}

QColor TerminalItem::toColor(VTermColor color) const
{
    vterm_screen_convert_color_to_rgb(m_screen, &color);
    return QColor(color.rgb.red, color.rgb.green, color.rgb.blue);
}

void TerminalItem::paint(QPainter *p)
{
    p->fillRect(boundingRect(), toColor(kDefaultBg));
    if (!m_screen) return;
    const int top = int(m_history.size()) - m_scroll;
    QPoint a = m_selStart, b = m_selEnd;
    if (b.y() < a.y() || (b.y() == a.y() && b.x() < a.x())) std::swap(a, b);

    for (int y = 0; y < m_rows; ++y) {
        const int row = top + y;
        for (int x = 0; x < m_cols; ++x) {
            const VTermScreenCell cell = cellAt(row, x);
            QColor fg = toColor(cell.fg), bg = toColor(cell.bg);
            if (cell.attrs.reverse) std::swap(fg, bg);
            const bool selected = a.y() >= 0 && (row > a.y() || (row == a.y() && x >= a.x()))
                                  && (row < b.y() || (row == b.y() && x <= b.x()));
            const QRectF rect(x * m_cellW, y * m_cellH, m_cellW * qMax(1, int(cell.width)), m_cellH);
            if (selected) bg = m_accent.darker(180);
            if (bg != toColor(kDefaultBg)) p->fillRect(rect, bg);
            if (cell.chars[0] && cell.chars[0] != uint32_t(-1)) {
                QString text;
                for (int i = 0; i < VTERM_MAX_CHARS_PER_CELL && cell.chars[i]; ++i) {
                    const char32_t ch = cell.chars[i];
                    text += QString::fromUcs4(&ch, 1);
                }
                QFont font = m_font;
                font.setBold(cell.attrs.bold);
                font.setItalic(cell.attrs.italic);
                font.setUnderline(cell.attrs.underline);
                p->setFont(font);
                p->setPen(fg);
                p->drawText(rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip, text);
            }
            if (cell.width > 1) x += cell.width - 1;
        }
    }
    if (m_cursorVisible && m_scroll == 0) {
        QColor c = m_accent;
        c.setAlphaF(hasActiveFocus() ? 0.6 : 0.3);
        p->fillRect(QRectF(m_cursor.col * m_cellW, m_cursor.row * m_cellH, m_cellW, m_cellH), c);
    }
}

void TerminalItem::keyPressEvent(QKeyEvent *event)
{
    if (!m_vt) return;
    const auto mods = event->modifiers();
    if ((mods & Qt::ControlModifier) && (mods & Qt::ShiftModifier)) {
        if (event->key() == Qt::Key_C) {
            QGuiApplication::clipboard()->setText(selectedText());
            return;
        }
        if (event->key() == Qt::Key_V) {
            vterm_keyboard_start_paste(m_vt);
            QByteArray text = QGuiApplication::clipboard()->text().toUtf8();
            text.replace("\x1b", "");  // pasted text must not end the paste bracket
            text.replace('\n', '\r');
            writeShell(text.constData(), size_t(text.size()));
            vterm_keyboard_end_paste(m_vt);
            return;
        }
    }
    int mod = VTERM_MOD_NONE;
    if (mods & Qt::ShiftModifier) mod |= VTERM_MOD_SHIFT;
    if (mods & Qt::AltModifier) mod |= VTERM_MOD_ALT;
    if (mods & Qt::ControlModifier) mod |= VTERM_MOD_CTRL;

    VTermKey key = VTERM_KEY_NONE;
    switch (event->key()) {
    case Qt::Key_Return: case Qt::Key_Enter: key = VTERM_KEY_ENTER; break;
    case Qt::Key_Backspace: key = VTERM_KEY_BACKSPACE; break;
    case Qt::Key_Tab: case Qt::Key_Backtab: key = VTERM_KEY_TAB; break;
    case Qt::Key_Escape: key = VTERM_KEY_ESCAPE; break;
    case Qt::Key_Up: key = VTERM_KEY_UP; break;
    case Qt::Key_Down: key = VTERM_KEY_DOWN; break;
    case Qt::Key_Left: key = VTERM_KEY_LEFT; break;
    case Qt::Key_Right: key = VTERM_KEY_RIGHT; break;
    case Qt::Key_Home: key = VTERM_KEY_HOME; break;
    case Qt::Key_End: key = VTERM_KEY_END; break;
    case Qt::Key_PageUp: key = VTERM_KEY_PAGEUP; break;
    case Qt::Key_PageDown: key = VTERM_KEY_PAGEDOWN; break;
    case Qt::Key_Insert: key = VTERM_KEY_INS; break;
    case Qt::Key_Delete: key = VTERM_KEY_DEL; break;
    default: break;
    }
    if (key == VTERM_KEY_NONE && event->key() >= Qt::Key_F1 && event->key() <= Qt::Key_F12)
        key = VTermKey(VTERM_KEY_FUNCTION(event->key() - Qt::Key_F1 + 1));

    if (key != VTERM_KEY_NONE) {
        vterm_keyboard_key(m_vt, key, VTermModifier(mod));
    } else if ((mods & Qt::ControlModifier) && event->key() >= Qt::Key_A && event->key() <= Qt::Key_Z) {
        vterm_keyboard_unichar(m_vt, uint32_t('a' + event->key() - Qt::Key_A), VTermModifier(mod & ~VTERM_MOD_SHIFT));
    } else if (!event->text().isEmpty()) {
        for (uint32_t ch : event->text().toUcs4())
            vterm_keyboard_unichar(m_vt, ch, VTermModifier(mod & VTERM_MOD_ALT));
    } else {
        return;
    }
    m_scroll = 0;
    m_selStart = m_selEnd = {-1, -1};
    update();
}

QPoint TerminalItem::gridPos(const QPointF &p) const
{
    return {qBound(0, int(p.x() / m_cellW), m_cols - 1),
            int(m_history.size()) - m_scroll + qBound(0, int(p.y() / m_cellH), m_rows - 1)};
}

void TerminalItem::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus();
    m_selStart = gridPos(event->position());
    m_selEnd = {-1, -1};
    update();
}

void TerminalItem::mouseMoveEvent(QMouseEvent *event)
{
    m_selEnd = gridPos(event->position());
    update();
}

void TerminalItem::wheelEvent(QWheelEvent *event)
{
    const int step = event->angleDelta().y() > 0 ? 3 : -3;
    m_scroll = qBound(0, m_scroll + step, int(m_history.size()));
    update();
}

QString TerminalItem::selectedText() const
{
    QPoint a = m_selStart, b = m_selEnd;
    if (a.y() < 0 || b.y() < 0) return {};
    if (b.y() < a.y() || (b.y() == a.y() && b.x() < a.x())) std::swap(a, b);
    QStringList lines;
    for (int row = a.y(); row <= b.y(); ++row) {
        QString line;
        const int to = row == b.y() ? b.x() : m_cols - 1;
        for (int x = row == a.y() ? a.x() : 0; x <= to; ++x) {
            const VTermScreenCell cell = cellAt(row, x);
            const char32_t ch = cell.chars[0] ? cell.chars[0] : U' ';
            if (ch != char32_t(-1)) line += QString::fromUcs4(&ch, 1);
        }
        while (line.endsWith(' ')) line.chop(1);
        lines << line;
    }
    return lines.join('\n');
}
