#pragma once

#include <QQuickWindow>
#include <QPainterPath>
#include <QRegion>
#include <QtMath>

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

    // Apply opacity to the native window surface, not to individual QML
    // controls. This makes the complete tApp consistently translucent.
    window->setOpacity(0.70);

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
