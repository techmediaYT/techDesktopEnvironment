#pragma once

// tDE Moonlight adaptive application icons, painted with plain QPainter on a
// 100x100 canvas so they stay sharp at any size and follow the accent colour.
// tWallpaper is intentionally not part of this family.

#include <QColor>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QString>
#include <QTime>
#include <QtMath>

namespace MoonlightIcons {

inline QString key(QString name)
{
    if (name.endsWith(QLatin1String("-symbolic"))) name.chop(9);
    static const QStringList names{QStringLiteral("tsettings"), QStringLiteral("tfiles"),
        QStringLiteral("tterminal"), QStringLiteral("tdisplay"), QStringLiteral("tclock")};
    return names.contains(name) ? name : QString();
}

inline qreal luminance(const QColor &c)
{
    auto lin = [](qreal v) { return v <= 0.04045 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
}

// A tone of the accent, darkened until it is at most `maxLum` so white artwork
// keeps its contrast on yellow or lime accents. A negative `shift` pulls the hue
// up to that many degrees towards moonlight indigo; positive rotates it.
inline QColor tone(const QColor &accent, int shift, qreal lightness, qreal maxLum = 1.0)
{
    const qreal hue = accent.hslHueF() < 0 ? 0.68 : accent.hslHueF();
    const qreal sat = accent.hslSaturationF();
    qreal turn = shift / 360.0;
    if (shift < 0) {
        const qreal toIndigo = std::remainder(250.0 / 360.0 - hue, 1.0);
        turn = qBound(turn, toIndigo, -turn);
    }
    const qreal h = std::fmod(hue + turn + 1.0, 1.0);
    QColor c = QColor::fromHslF(h, sat, lightness);
    while (luminance(c) > maxLum && lightness > 0.05) {
        lightness -= 0.02;
        c = QColor::fromHslF(h, sat, lightness);
    }
    return c;
}

inline QColor alpha(QColor c, qreal a) { c.setAlphaF(a); return c; }

// Superellipse: softer than a rounded rectangle, and tDE's own shape.
inline QPainterPath tile()
{
    QPainterPath path;
    for (int i = 0; i <= 240; ++i) {
        const qreal t = i * 2 * M_PI / 240, c = qCos(t), s = qSin(t);
        const QPointF p(50 + 48 * std::copysign(qPow(qAbs(c), 0.42), c),
                        50 + 48 * std::copysign(qPow(qAbs(s), 0.42), s));
        i ? path.lineTo(p) : path.moveTo(p);
    }
    path.closeSubpath();
    return path;
}

inline QPainterPath rounded(qreal x, qreal y, qreal w, qreal h, qreal r)
{
    QPainterPath p;
    p.addRoundedRect(QRectF(x, y, w, h), r, r);
    return p;
}

inline QLinearGradient fade(qreal y1, const QColor &a, qreal y2, const QColor &b)
{
    QLinearGradient g(0, y1, 0, y2);
    g.setColorAt(0, a);
    g.setColorAt(1, b);
    return g;
}

inline void line(QPainter &p, QPointF a, QPointF b, qreal width, const QColor &c)
{
    p.setPen(QPen(c, width, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(a, b);
    p.setPen(Qt::NoPen);
}

// Filled shape with a soft offset shadow underneath.
inline void solid(QPainter &p, const QPainterPath &path, const QBrush &brush, const QColor &shade)
{
    for (int i = 3; i >= 1; --i)
        p.fillPath(path.translated(0, i * 1.1), alpha(shade, 0.13));
    p.fillPath(path, brush);
}

inline void background(QPainter &p, const QColor &accent)
{
    const QPainterPath shape = tile();
    p.setClipPath(shape);

    QLinearGradient base(8, 4, 88, 100);
    base.setColorAt(0.0, tone(accent, -70, 0.34, 0.10));   // blue side
    base.setColorAt(0.55, tone(accent, -35, 0.27, 0.07));  // violet
    base.setColorAt(1.0, tone(accent, 0, 0.17, 0.04));     // deep accent
    p.fillRect(0, 0, 100, 100, base);

    auto glow = [&p](qreal x, qreal y, qreal r, const QColor &c, qreal a) {
        QRadialGradient g(x, y, r);
        g.setColorAt(0, alpha(c, a));
        g.setColorAt(1, alpha(c, 0));
        p.fillRect(0, 0, 100, 100, g);
    };
    glow(78, 14, 52, tone(accent, -45, 0.72), 0.55);   // moonlight
    glow(14, 96, 60, tone(accent, 8, 0.55), 0.55);    // accent ambience

    // Two aurora ridges for depth.
    QPainterPath back(QPointF(0, 70));
    back.cubicTo(25, 52, 55, 84, 100, 56);
    back.lineTo(100, 100);
    back.lineTo(0, 100);
    p.fillPath(back, alpha(tone(accent, 10, 0.55), 0.16));
    QPainterPath front(QPointF(0, 84));
    front.cubicTo(32, 70, 62, 96, 100, 76);
    front.lineTo(100, 100);
    front.lineTo(0, 100);
    p.fillPath(front, alpha(tone(accent, -80, 0.10), 0.35));

    QRandomGenerator stars(7);  // fixed seed: the same sky every time
    for (int i = 0; i < 46; ++i) {
        const qreal x = stars.generateDouble() * 100, y = stars.generateDouble() * 62;
        const qreal r = 0.18 + stars.generateDouble() * 0.42;
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(Qt::white, 0.10 + stars.generateDouble() * 0.30));
        p.drawEllipse(QPointF(x, y), r, r);
    }

    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QBrush(fade(2, alpha(Qt::white, 0.45), 98, alpha(Qt::white, 0.04))), 1.4));
    p.drawPath(shape);
    p.setPen(Qt::NoPen);
}

inline void symbol(QPainter &p, const QString &name, const QColor &accent, const QTime &time)
{
    const QColor white(0xfb, 0xfa, 0xff);
    const QColor pale = tone(accent, -30, 0.84);
    const QColor ink = tone(accent, -55, 0.13, 0.03);
    const QColor vivid = tone(accent, 0, 0.62);
    const QBrush paper = fade(20, white, 82, pale);
    p.setPen(Qt::NoPen);

    if (name == QLatin1String("tsettings")) {
        const qreal ys[] = {31, 50, 69}, knobs[] = {63, 37, 56};
        for (int i = 0; i < 3; ++i) {
            solid(p, rounded(21, ys[i] - 3.5, 58, 7, 3.5), alpha(white, 0.55), ink);
            p.fillPath(rounded(21, ys[i] - 3.5, knobs[i] - 21, 7, 3.5), white);
            QPainterPath knob;
            knob.addEllipse(QPointF(knobs[i], ys[i]), 9.5, 9.5);
            solid(p, knob, paper, ink);
            p.setBrush(vivid);
            p.drawEllipse(QPointF(knobs[i], ys[i]), 4, 4);
        }
    } else if (name == QLatin1String("tfiles")) {
        solid(p, rounded(19, 25, 32, 20, 6) + rounded(19, 32, 62, 43, 7),
              fade(25, tone(accent, -40, 0.74), 75, tone(accent, -10, 0.55)), ink);
        solid(p, rounded(27, 33, 46, 30, 4), white, ink);
        solid(p, rounded(17, 43, 66, 34, 8), paper, ink);
        p.fillPath(rounded(39, 56, 22, 6, 3), vivid);
    } else if (name == QLatin1String("tterminal")) {
        solid(p, rounded(16, 22, 68, 56, 10), ink, ink);
        p.fillPath(rounded(16, 22, 68, 13, 6), alpha(pale, 0.28));
        for (int i = 0; i < 3; ++i) {
            p.setBrush(i ? alpha(white, 0.55) : vivid);
            p.drawEllipse(QPointF(24 + i * 7, 28.5), 2.2, 2.2);
        }
        line(p, {28, 46}, {40, 55}, 7, white);
        line(p, {40, 55}, {28, 64}, 7, white);
        line(p, {47, 65}, {66, 65}, 7, vivid);
    } else if (name == QLatin1String("tdisplay")) {
        solid(p, rounded(44, 68, 12, 12, 2) + rounded(33, 77, 34, 7, 3.5), paper, ink);
        solid(p, rounded(16, 21, 68, 50, 9), paper, ink);
        const QPainterPath screen = rounded(21, 26, 58, 40, 5);
        p.fillPath(screen, fade(26, tone(accent, -60, 0.22, 0.05), 66, vivid));
        p.save();
        p.setClipPath(screen);
        p.setBrush(white);
        p.drawEllipse(QPointF(64, 38), 6, 6);
        QPainterPath hills(QPointF(21, 66));
        hills.lineTo(37, 46);
        hills.lineTo(48, 58);
        hills.lineTo(58, 50);
        hills.lineTo(79, 66);
        p.fillPath(hills, alpha(ink, 0.85));
        p.restore();
    } else if (name == QLatin1String("tclock")) {
        QPainterPath face;
        face.addEllipse(QPointF(50, 50), 34, 34);
        solid(p, face, fade(16, white, 84, pale), ink);
        for (int i = 0; i < 12; ++i) {
            const qreal a = i * M_PI / 6;
            const QPointF d(qSin(a), -qCos(a));
            line(p, QPointF(50, 50) + d * (i % 3 ? 28 : 26), QPointF(50, 50) + d * 29.5,
                 i % 3 ? 1.6 : 3.2, alpha(ink, 0.65));
        }
        const qreal h = ((time.hour() % 12) + time.minute() / 60.0) * M_PI / 6;
        const qreal m = time.minute() * M_PI / 30;
        line(p, {50, 50}, {50 + 16 * qSin(h), 50 - 16 * qCos(h)}, 6, ink);
        line(p, {50, 50}, {50 + 25 * qSin(m), 50 - 25 * qCos(m)}, 4, tone(accent, 0, 0.42, 0.16));
        p.setBrush(ink);
        p.drawEllipse(QPointF(50, 50), 4.5, 4.5);
        p.setBrush(white);
        p.drawEllipse(QPointF(50, 50), 1.6, 1.6);
    }
}

inline QImage render(const QString &name, const QColor &accent, int size,
                     const QTime &time = QTime::currentTime())
{
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 100.0, size / 100.0);
    const QColor c = accent.isValid() ? accent : QColor(0xd8, 0x5b, 0xd5);
    background(p, c);
    symbol(p, key(name), c, time);
    return image;
}

} // namespace MoonlightIcons
