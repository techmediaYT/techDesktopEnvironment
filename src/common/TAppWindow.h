#pragma once

#include <QQuickWindow>
#include <QPainterPath>
#include <QRegion>
#include <QtMath>
#include <QSettings>
#include <QTimer>

#ifdef TDE_BLUR_ENABLED
#include "PanelBlur.h"
#endif

// Shared appearance contract for every ordinary tDE application window.
// Shell surfaces (wallpaper, topbar, dock) intentionally do not use this.
inline void configureTAppWindow(QQuickWindow *window,
#ifdef TDE_BLUR_ENABLED
                                TechBlurManager *blurManager,
                                TechBlurCompositor *blurCompositor,
#endif
                                qreal cornerRadius = 18.0)
{
    if (!window) return;

    // Apply opacity to the complete Qt Quick scene. QWindow::setOpacity is
    // not consistently implemented by Wayland platform plugins; the root
    // content item is rendered with real alpha into the transparent surface.
    auto applyTransparency = [window] {
        QSettings settings(QStringLiteral("tDE"), QStringLiteral("Moonlight"));
        const int percent = qBound(10, settings.value(
            QStringLiteral("appearance/windowTransparency"), 70).toInt(), 100);
        if (window->contentItem())
            window->contentItem()->setOpacity(percent / 100.0);
    };
    applyTransparency();
    auto *appearanceTimer = new QTimer(window);
    appearanceTimer->setInterval(400);
    QObject::connect(appearanceTimer, &QTimer::timeout, window, applyTransparency);
    appearanceTimer->start();

    // Clip the native window to the same rounded geometry requested from
    // techBlur. The compositor owns the actual blur algorithm.
    const int radius = qMax(0, qRound(cornerRadius));
    auto updateMask = [window, radius] {
        const int width = qMax(1, window->width());
        const int height = qMax(1, window->height());
        QPainterPath path;
        path.addRoundedRect(QRectF(0, 0, width, height), radius, radius);
        window->setMask(QRegion(path.toFillPolygon().toPolygon()));
    };
    updateMask();
    QObject::connect(window, &QQuickWindow::widthChanged, window, updateMask);
    QObject::connect(window, &QQuickWindow::heightChanged, window, updateMask);

#ifdef TDE_BLUR_ENABLED
    if (blurManager && blurCompositor)
        applyPanelBlur(window, blurManager, blurCompositor, cornerRadius);
#endif
}
