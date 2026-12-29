// render-icons <outdir>: writes the default-accent PNGs and a preview sheet.
#include <QGuiApplication>
#include "../src/common/MoonlightIcons.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(".");
    const QStringList names{"tsettings", "tfiles", "tterminal", "tdisplay", "tclock"};
    const QTime time(10, 9);
    for (const QString &n : names)
        MoonlightIcons::render(n, QColor("#D85BD5"), 256, time).save(out + "/" + n + ".png");

    const QStringList accents{"#D85BD5", "#579CFF", "#42CDB7", "#FFD21F", "#8A8A8A"};
    QImage sheet(5 * 180 + 20, 5 * 180 + 110, QImage::Format_ARGB32_Premultiplied);
    sheet.fill(QColor("#15131f"));
    QPainter p(&sheet);
    for (int r = 0; r < accents.size(); ++r)
        for (int c = 0; c < names.size(); ++c)
            p.drawImage(20 + c * 180, 20 + r * 180,
                        MoonlightIcons::render(names[c], QColor(accents[r]), 160, time));
    int x = 20;
    for (int size : {24, 32, 48, 64})
        for (const QString &n : names) {
            p.drawImage(x, 940, MoonlightIcons::render(n, QColor("#D85BD5"), size, time));
            x += size + 5;
        }
    p.end();
    sheet.save(out + "/sheet.png");
}
