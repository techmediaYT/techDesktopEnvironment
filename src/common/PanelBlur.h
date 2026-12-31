#pragma once

#include <QObject>
#include <QWindow>
#include <QQuickWindow>
#include <QQuickItem>
#include <QGuiApplication>
#include <QHash>
#include <QRect>
#include <QRectF>
#include <QTimer>
#include <QDebug>
#include <QSettings>
#include <QtMath>
#include <qpa/qplatformnativeinterface.h>

#include <QtWaylandClient/QWaylandClientExtension>

#include "qwayland-tech-blur-v1.h"
#include "qwayland-wayland.h"
#ifdef TDE_LEGACY_BLUR_ENABLED
#include "qwayland-kde-blur.h"
#endif

// techBlur manager. isActive() == compositor advertises the
// global. supportsBlur() == its `capabilities` event reported the blur bit
// (that event arrives just after bind, hence blurSupportChanged()).
class TechBlurManager
    : public QWaylandClientExtensionTemplate<TechBlurManager>,
      public QtWayland::tech_blur_manager_v1
{
    Q_OBJECT

public:
    TechBlurManager() : QWaylandClientExtensionTemplate<TechBlurManager>(1) {}
    bool supportsBlur() const { return m_supportsBlur; }

signals:
    void blurSupportChanged();

protected:
    void tech_blur_manager_v1_capabilities(uint32_t flags) override
    {
        const bool blur = (flags & 1) != 0;
        if (blur != m_supportsBlur) {
            m_supportsBlur = blur;
            emit blurSupportChanged();
        }
    }

private:
    bool m_supportsBlur = false;
};

// Second wl_compositor handle, only used to create wl_region objects.
class TechBlurCompositor
    : public QWaylandClientExtensionTemplate<TechBlurCompositor>,
      public QtWayland::wl_compositor
{
    Q_OBJECT

public:
    TechBlurCompositor() : QWaylandClientExtensionTemplate<TechBlurCompositor>(4) {}
};

#ifdef TDE_LEGACY_BLUR_ENABLED
// KWin's legacy org_kde_kwin_blur_manager (Plasma <= 6.6). Only used when the
// build had TDE_LEGACY_BLUR=1 AND the process is started with TDE_LEGACY_BLUR=1,
// and only when the compositor lacks techBlur.
class KdeBlurManager
    : public QWaylandClientExtensionTemplate<KdeBlurManager>,
      public QtWayland::org_kde_kwin_blur_manager
{
    Q_OBJECT
public:
    KdeBlurManager() : QWaylandClientExtensionTemplate<KdeBlurManager>(1) {}
};

inline KdeBlurManager *kdeBlurManager()
{
    static KdeBlurManager *manager =
        qEnvironmentVariable("TDE_LEGACY_BLUR") == QLatin1String("1") ? new KdeBlurManager : nullptr;
    return manager;
}
#endif

// One per QWindow (child of it). Owns the window's single
// tech_blur_surface_v1 -- the protocol allows exactly one per
// wl_surface, a second get_surface() is a fatal protocol error,
// which is what the old fire-and-forget applyPanelBlur() risked.
//
// What it handles:
//  * blur region = union of tracked QQuickItems (rounded rects), or the whole
//    window; NOT the whole window by default (dock/topbar are mostly
//    transparent, blurring all of it draws a visible rectangle)
//  * region follows items (move/resize/visibility, also of ancestors)
//  * wl_surface is recreated whenever a Qt window is hidden/shown -> effect
//    object is dropped and re-created for the new surface
//  * waits for global + capability + surface, re-applies when any arrives
//
// Set TDE_BLUR_DEBUG=1 to log why blur isn't being applied.
class PanelBlurBinding : public QObject
{
    Q_OBJECT

public:
    static PanelBlurBinding *forWindow(QWindow *window, TechBlurManager *manager,
                                       TechBlurCompositor *compositor)
    {
        if (auto *existing = window->findChild<PanelBlurBinding *>(QString(), Qt::FindDirectChildrenOnly)) {
            return existing;
        }
        return new PanelBlurBinding(window, manager, compositor);
    }

    // Blur the entire window (rounded by `radius`), e.g. full-screen overlays.
    void setFullWindow(qreal radius)
    {
        m_full = true;
        m_fullRadius = radius;
        schedule();
    }

    // Blur this item's scene rect (rounded by `radius`).
    void track(QQuickItem *item, qreal radius)
    {
        if (!item || m_items.contains(item)) {
            return;
        }
        m_items.insert(item, radius);
        for (QQuickItem *p = item; p; p = p->parentItem()) {
            connect(p, &QQuickItem::xChanged, this, &PanelBlurBinding::schedule, Qt::UniqueConnection);
            connect(p, &QQuickItem::yChanged, this, &PanelBlurBinding::schedule, Qt::UniqueConnection);
            connect(p, &QQuickItem::widthChanged, this, &PanelBlurBinding::schedule, Qt::UniqueConnection);
            connect(p, &QQuickItem::heightChanged, this, &PanelBlurBinding::schedule, Qt::UniqueConnection);
            connect(p, &QQuickItem::visibleChanged, this, &PanelBlurBinding::schedule, Qt::UniqueConnection);
        }
        connect(item, &QObject::destroyed, this, [this, item]() {
            m_items.remove(item);
            schedule();
        });
        schedule();
    }

public slots:
    void schedule()
    {
        if (!m_timer.isActive()) {
            m_timer.start();
        }
    }

private:
    PanelBlurBinding(QWindow *window, TechBlurManager *manager,
                     TechBlurCompositor *compositor)
        : QObject(window), m_window(window), m_manager(manager), m_compositor(compositor)
    {
        m_timer.setSingleShot(true);
        m_timer.setInterval(8); // coalesce bursts (layout, slide animations)
        connect(&m_timer, &QTimer::timeout, this, &PanelBlurBinding::apply);
        m_blurEnabled = QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight"))
            .value(QStringLiteral("appearance/blurEnabled"), true).toBool();
        m_preferenceTimer.setInterval(350);
        connect(&m_preferenceTimer, &QTimer::timeout, this, [this] {
            const bool enabled = QSettings(QStringLiteral("tDE"), QStringLiteral("Moonlight"))
                .value(QStringLiteral("appearance/blurEnabled"), true).toBool();
            if (enabled != m_blurEnabled) {
                m_blurEnabled = enabled;
                schedule();
            }
        });
        m_preferenceTimer.start();

        connect(manager, &QWaylandClientExtension::activeChanged, this, &PanelBlurBinding::schedule);
        connect(manager, &TechBlurManager::blurSupportChanged, this, &PanelBlurBinding::schedule);
        connect(compositor, &QWaylandClientExtension::activeChanged, this, &PanelBlurBinding::schedule);
#ifdef TDE_LEGACY_BLUR_ENABLED
        if (auto *kde = kdeBlurManager()) {
            connect(kde, &QWaylandClientExtension::activeChanged, this, &PanelBlurBinding::schedule);
        }
#endif
        connect(window, &QWindow::widthChanged, this, &PanelBlurBinding::schedule);
        connect(window, &QWindow::heightChanged, this, &PanelBlurBinding::schedule);
        connect(window, &QWindow::visibleChanged, this, [this](bool visible) {
            if (!visible) {
                releaseEffect(); // wl_surface goes away with the hide
            } else {
                schedule();
            }
        });
        // Early on, the window may already be visible.
        schedule();
    }

    ~PanelBlurBinding() override { releaseEffect(); }

    void debug(const char *why) const
    {
        static const bool on = qEnvironmentVariableIsSet("TDE_BLUR_DEBUG");
        if (on) {
            qInfo("tde blur [%s]: %s", qPrintable(m_window->title()), why);
        }
    }

    void releaseEffect()
    {
        if (m_effect) {
            tech_blur_surface_v1_destroy(m_effect);
            m_effect = nullptr;
        }
#ifdef TDE_LEGACY_BLUR_ENABLED
        if (m_kdeBlur) {
            org_kde_kwin_blur_release(m_kdeBlur);
            m_kdeBlur = nullptr;
        }
#endif
        m_surface = nullptr;
    }

    static void addRounded(::wl_region *region, const QRect &r, int radius)
    {
        if (r.width() <= 0 || r.height() <= 0) {
            return;
        }
        radius = qBound(0, radius, qMin(r.width(), r.height()) / 2);
        if (radius == 0) {
            wl_region_add(region, r.x(), r.y(), r.width(), r.height());
            return;
        }
        // Scanline-approximate the rounded corners (top & bottom `radius` rows).
        for (int row = 0; row < radius; ++row) {
            const qreal dy = radius - row - 0.5;
            const int inset = radius - int(std::floor(std::sqrt(qreal(radius) * radius - dy * dy)));
            const int w = r.width() - 2 * inset;
            if (w <= 0) {
                continue;
            }
            wl_region_add(region, r.x() + inset, r.y() + row, w, 1);
            wl_region_add(region, r.x() + inset, r.y() + r.height() - 1 - row, w, 1);
        }
        wl_region_add(region, r.x(), r.y() + radius, r.width(), r.height() - 2 * radius);
    }

    void apply()
    {
        if (!m_window->isVisible()) {
            return;
        }
        if (!m_compositor->isActive()) {
            debug("wl_compositor not bound yet");
            return;
        }
        const bool techBlurBound = m_manager->isActive();
        const bool useTechBlur = techBlurBound && m_manager->supportsBlur();
        if (techBlurBound && !m_loggedTechBlurBind) {
            debug("bound tech_blur_manager_v1; waiting for/using blur capability");
            m_loggedTechBlurBind = true;
        }
        bool useKde = false;
#ifdef TDE_LEGACY_BLUR_ENABLED
        KdeBlurManager *kde = kdeBlurManager();
        useKde = !useTechBlur && kde && kde->isActive();
#endif
        if (!useTechBlur && !useKde && m_blurEnabled) {
            if (!m_manager->isActive()) {
                debug("compositor does not advertise tech_blur_manager_v1 "
                      "(Plasma <= 6.6, Sway); set TDE_LEGACY_BLUR=1 (build + run) for KWin's legacy protocol");
            } else {
                debug("techBlur present but no blur capability (yet)");
            }
            return;
        }

        auto *native = QGuiApplication::platformNativeInterface();
        if (!native) {
            return;
        }
        auto *surface = static_cast<::wl_surface *>(native->nativeResourceForWindow("surface", m_window));
        if (!surface) {
            debug("window has no wl_surface yet");
            return;
        }

        // Qt recreates the wl_surface on every hide/show; the old effect
        // object is useless then -- drop it and make one for the new surface.
        if (surface != m_surface) {
            releaseEffect();
            m_surface = surface;
        }
        if (m_blurEnabled && useTechBlur && !m_effect) {
            m_effect = m_manager->get_surface(surface);
            if (!m_effect) {
                return;
            }
        }
#ifdef TDE_LEGACY_BLUR_ENABLED
        if (m_blurEnabled && useKde && !m_kdeBlur) {
            m_kdeBlur = kde->create(surface);
            if (!m_kdeBlur) {
                return;
            }
        }
#endif

        if (!m_blurEnabled) {
            if (m_effect) tech_blur_surface_v1_set_blur_region(m_effect, nullptr);
#ifdef TDE_LEGACY_BLUR_ENABLED
            if (m_kdeBlur) {
                ::wl_region *empty = m_compositor->create_region();
                org_kde_kwin_blur_set_region(m_kdeBlur, empty);
                org_kde_kwin_blur_commit(m_kdeBlur);
                wl_region_destroy(empty);
            }
#endif
            if (auto *qw = qobject_cast<QQuickWindow *>(m_window)) qw->update();
            else m_window->requestUpdate();
            debug("blur disabled by tSettings");
            return;
        }

        const QRect bounds(0, 0, m_window->width(), m_window->height());
        ::wl_region *region = m_compositor->create_region();

        if (m_full) {
            addRounded(region, bounds, qRound(m_fullRadius));
        }
        for (auto it = m_items.constBegin(); it != m_items.constEnd(); ++it) {
            QQuickItem *item = it.key();
            if (!item->isVisible() || item->width() <= 0 || item->height() <= 0 || item->window() != m_window) {
                continue;
            }
            const QRectF sceneRect = item->mapRectToScene(item->boundingRect());
            const QRect r = QRect(qRound(sceneRect.x()), qRound(sceneRect.y()),
                                  qRound(sceneRect.width()), qRound(sceneRect.height()));
            // Not clipped to the window: Qt's window size can lag the item
            // (content-sized dock), and the compositor clips to the surface.
            addRounded(region, r, qRound(it.value()));
            if (qEnvironmentVariableIsSet("TDE_BLUR_DEBUG")) {
                qInfo() << "tde blur rect" << r << "window" << m_window->size();
            }
        }

        if (useTechBlur) {
            tech_blur_surface_v1_set_blur_region(m_effect, region);
        }
#ifdef TDE_LEGACY_BLUR_ENABLED
        if (useKde) {
            org_kde_kwin_blur_set_region(m_kdeBlur, region);
            org_kde_kwin_blur_commit(m_kdeBlur);
        }
#endif
        wl_region_destroy(region); // regions have copy semantics

        // blur region is double-buffered; make Qt produce a commit.
        if (auto *qw = qobject_cast<QQuickWindow *>(m_window)) {
            qw->update();
        } else {
            m_window->requestUpdate();
        }
        debug("blur region applied");
    }

    QWindow *m_window;
    TechBlurManager *m_manager;
    TechBlurCompositor *m_compositor;
    ::tech_blur_surface_v1 *m_effect = nullptr;
    ::wl_surface *m_surface = nullptr;
#ifdef TDE_LEGACY_BLUR_ENABLED
    ::org_kde_kwin_blur *m_kdeBlur = nullptr;
#endif
    QHash<QQuickItem *, qreal> m_items;
    bool m_full = false;
    qreal m_fullRadius = 0;
    bool m_loggedTechBlurBind = false;
    QTimer m_timer;
    QTimer m_preferenceTimer;
    bool m_blurEnabled = true;
};

// Convenience: blur the whole window. Idempotent, safe to call repeatedly.
inline void applyPanelBlur(QWindow *window, TechBlurManager *manager,
                           TechBlurCompositor *compositor, qreal radius = 0)
{
    if (window && manager && compositor) {
        PanelBlurBinding::forWindow(window, manager, compositor)->setFullWindow(radius);
    }
}
