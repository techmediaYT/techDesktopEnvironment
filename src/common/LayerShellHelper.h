#pragma once

#include <QObject>
#include <QQuickWindow>
#include <QQuickItem>

#include <LayerShellQt/Window>

#ifdef TDE_BLUR_ENABLED
#include "PanelBlur.h"
#endif

// Converts a plain QML Window into a wlr-layer-shell "overlay" surface.
// Shared by AppMenu.qml (dock) and ControlPanel.qml (topbar) -- both are
// plain QML Windows instantiated as children of another QML file's root
// Window, not something main.cpp's objectCreated handler ever sees (that
// callback only fires for the root object of an engine.load()/
// loadFromModule() call, not a Window nested inside that root's QML
// tree). So there's no existing hook to run the same "create() ->
// configure layer-shell -> show()" sequence main.cpp runs for the
// topbar/dock's own root windows. This class is that hook, callable
// directly from QML.
//
// Without this, a window like AppMenu stays a plain xdg_toplevel --
// which is exactly why it was showing up with a Sway title bar and
// getting tiled into half the screen like any ordinary app window: a
// regular toplevel is fair game for the compositor's normal window
// management. A layer-shell surface on the overlay layer never is, by
// protocol design -- no decorations, no tiling, always on top, same as
// the topbar and dock.
class LayerShellHelper : public QObject
{
    Q_OBJECT

public:
#ifdef TDE_BLUR_ENABLED
    LayerShellHelper(BackgroundEffectManager *manager, BackgroundEffectCompositor *compositor,
                      QObject *parent = nullptr)
        : QObject(parent), m_effectManager(manager), m_effectCompositor(compositor)
    {
    }
#else
    explicit LayerShellHelper(QObject *parent = nullptr) : QObject(parent) {}
#endif

    Q_INVOKABLE void configureOverlay(QQuickWindow *window, const QString &scope)
    {
        if (!window) {
            return;
        }

        // Same ordering constraint as main.cpp's own layer-shell setup:
        // the underlying wl_surface has to exist (create()) before
        // LayerShellQt can convert it, and that conversion has to
        // happen before the surface is ever mapped/shown -- this is
        // called from Component.onCompleted, while isOpen (and
        // therefore visible) is still false, so that ordering holds.
        window->create();

        if (auto *layerWindow = LayerShellQt::Window::get(window)) {
            layerWindow->setLayer(LayerShellQt::Window::LayerOverlay);
            layerWindow->setAnchors(
                LayerShellQt::Window::Anchors(
                    LayerShellQt::Window::AnchorTop |
                    LayerShellQt::Window::AnchorBottom |
                    LayerShellQt::Window::AnchorLeft |
                    LayerShellQt::Window::AnchorRight));
            // -1 means "ignore other surfaces' exclusive zones" -- this
            // overlay should cover the whole screen, including the
            // strips the topbar/dock reserve for themselves, since it's
            // meant to sit visually above both of them when open.
            layerWindow->setExclusiveZone(-1);
            // Each surface using this helper needs its own distinct
            // scope name (this used to be hardcoded to
            // "tde-moonlight-appmenu", which was fine when AppMenu was
            // the only caller, but silently wrong now that ControlPanel
            // shares this same helper -- two different layer-shell
            // surfaces reporting the same scope is a real bug, not just
            // a cosmetic label).
            layerWindow->setScope(scope);
            // Exclusive: the overlay is modal while open, and with OnDemand
            // Escape / typing in the search box did nothing until the user
            // clicked into the window (Sway only focuses on click).
            layerWindow->setKeyboardInteractivity(
                LayerShellQt::Window::KeyboardInteractivityExclusive);
        }

    }

    // Blur the area behind `item` (rounded by `radius`). Safe to call from
    // Component.onCompleted; follows the item as it moves/resizes and
    // survives the window being hidden/shown. No-op without TDE_ENABLE_BLUR
    // or on compositors without ext-background-effect-v1.
    Q_INVOKABLE void trackBlur(QQuickItem *item, qreal radius = 0)
    {
#ifdef TDE_BLUR_ENABLED
        if (!item || !m_effectManager || !m_effectCompositor) {
            return;
        }
        auto attach = [this, item, radius](QQuickWindow *w) {
            if (w) {
                PanelBlurBinding::forWindow(w, m_effectManager, m_effectCompositor)->track(item, radius);
            }
        };
        if (item->window()) {
            attach(item->window());
        } else {
            connect(item, &QQuickItem::windowChanged, this, attach, Qt::SingleShotConnection);
        }
#else
        Q_UNUSED(item) Q_UNUSED(radius)
#endif
    }

    // Blur the whole window (e.g. the dimmed full-screen power menu).
    Q_INVOKABLE void blurWindow(QQuickWindow *window, qreal radius = 0)
    {
#ifdef TDE_BLUR_ENABLED
        if (window && m_effectManager && m_effectCompositor) {
            applyPanelBlur(window, m_effectManager, m_effectCompositor, radius);
        }
#else
        Q_UNUSED(window) Q_UNUSED(radius)
#endif
    }

private:
#ifdef TDE_BLUR_ENABLED
    BackgroundEffectManager *m_effectManager = nullptr;
    BackgroundEffectCompositor *m_effectCompositor = nullptr;
#endif
};
