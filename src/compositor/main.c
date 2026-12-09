#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <getopt.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <linux/input-event-codes.h>

#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/render/wlr_texture.h>
#include <wlr/util/box.h>
#include <wlr/util/log.h>
#include <drm_fourcc.h>
#include <xkbcommon/xkbcommon.h>

#include "ext-background-effect-v1-protocol.h"

enum tc_cursor_mode {
    TC_CURSOR_PASSTHROUGH,
    TC_CURSOR_MOVE,
    TC_CURSOR_RESIZE,
};

struct tc_server;
struct tc_view;

struct tc_blur_surface {
    struct wl_list link;
    struct tc_server *server;
    struct wlr_surface *surface;
    struct wl_resource *resource;
    struct wl_listener commit;
    struct wl_listener destroy;
    pixman_region32_t pending_region;
    pixman_region32_t current_region;
    bool region_pending;
};

struct tc_output {
    struct wl_list link;
    struct tc_server *server;
    struct wlr_output *wlr;
    struct wl_listener frame;
    struct wl_listener destroy;
    struct wlr_texture *blur_texture;
    uint32_t blur_texture_format;
    uint8_t *blur_capture;
    uint32_t blur_capture_format;
    uint32_t blur_capture_flags;
    int blur_capture_width;
    int blur_capture_height;
    size_t blur_capture_stride;
    bool blur_settle_pending;
    bool blur_logged;
};

struct tc_keyboard {
    struct wl_list link;
    struct tc_server *server;
    struct wlr_input_device *device;
    struct wlr_keyboard *wlr_keyboard;
    struct wl_listener modifiers;
    struct wl_listener key;
    struct wl_listener destroy;
};

struct tc_view {
    struct wl_list link;
    struct tc_server *server;
    struct wlr_xdg_surface *xdg;
    struct wlr_xdg_toplevel *toplevel;
    struct wlr_scene_tree *tree;
    struct wlr_scene_node *node;
    struct wl_listener map;
    struct wl_listener unmap;
    struct wl_listener commit;
    struct wl_listener destroy;
    struct wl_listener request_move;
    struct wl_listener request_resize;
    struct wl_listener request_maximize;
    struct wl_listener request_fullscreen;
    int x;
    int y;
    bool mapped;
};

struct tc_popup {
    struct wlr_xdg_popup *popup;
    struct wl_listener commit;
    struct wl_listener destroy;
};

struct tc_layer {
    struct wl_list link;
    struct tc_server *server;
    struct wlr_layer_surface_v1 *surface;
    struct wlr_scene_layer_surface_v1 *scene;
    struct tc_output *output;
    struct wl_listener commit;
    struct wl_listener map;
    struct wl_listener unmap;
    struct wl_listener destroy;
    struct wl_listener new_popup;
    bool mapped;
};

struct tc_server {
    struct wl_display *display;
    struct wlr_backend *backend;
    struct wlr_renderer *renderer;
    struct wlr_allocator *allocator;

    struct wlr_scene *scene;
    struct wlr_scene_output_layout *scene_layout;
    struct wlr_scene_tree *background_layer;
    struct wlr_scene_tree *bottom_layer;
    struct wlr_scene_tree *windows_layer;
    struct wlr_scene_tree *top_layer;
    struct wlr_scene_tree *overlay_layer;

    struct wlr_output_layout *output_layout;
    struct wl_list outputs;
    struct wl_listener new_output;

    struct wlr_xdg_shell *xdg_shell;
    struct wl_listener new_xdg_toplevel;
    struct wl_listener new_xdg_popup;
    struct wl_list views;

    struct wlr_layer_shell_v1 *layer_shell;
    struct wl_listener new_layer_surface;
    struct wl_list layers;
    struct wlr_layer_surface_v1 *keyboard_layer;

    struct wl_global *background_effect_global;
    struct wl_list blur_surfaces;

    struct wlr_cursor *cursor;
    struct wlr_xcursor_manager *cursor_manager;
    struct wl_listener cursor_motion;
    struct wl_listener cursor_motion_absolute;
    struct wl_listener cursor_button;
    struct wl_listener cursor_axis;
    struct wl_listener cursor_frame;

    struct wlr_seat *seat;
    struct wl_listener new_input;
    struct wl_listener request_cursor;
    struct wl_listener request_selection;
    struct wl_list keyboards;
    struct wl_event_source *sigint_source;
    struct wl_event_source *sigterm_source;
    bool scene_frame_verified;

    enum tc_cursor_mode cursor_mode;
    struct tc_view *grabbed_view;
    double grab_x;
    double grab_y;
    struct wlr_box grab_box;
    uint32_t resize_edges;
};


static void blur_schedule_outputs(struct tc_server *server)
{
    struct tc_output *output;
    wl_list_for_each(output, &server->outputs, link) {
        wlr_output_schedule_frame(output->wlr);
    }
}

static void blur_surface_resource_destroy(struct wl_resource *resource)
{
    struct tc_blur_surface *effect = wl_resource_get_user_data(resource);
    if (!effect) {
        return;
    }

    struct tc_server *server = effect->server;
    if (effect->surface) {
        wl_list_remove(&effect->commit.link);
        wl_list_remove(&effect->destroy.link);
        effect->surface = NULL;
    }
    wl_list_remove(&effect->link);
    pixman_region32_fini(&effect->pending_region);
    pixman_region32_fini(&effect->current_region);
    free(effect);
    blur_schedule_outputs(server);
}

static void blur_surface_commit(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_blur_surface *effect =
        wl_container_of(listener, effect, commit);
    if (!effect->region_pending) {
        return;
    }

    pixman_region32_copy(&effect->current_region, &effect->pending_region);
    effect->region_pending = false;
    wlr_log(WLR_INFO,
            "techCompositor: committed background blur region rectangles=%d",
            pixman_region32_n_rects(&effect->current_region));
    blur_schedule_outputs(effect->server);
}

static void blur_surface_destroy(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_blur_surface *effect =
        wl_container_of(listener, effect, destroy);

    if (effect->surface) {
        wl_list_remove(&effect->commit.link);
        wl_list_remove(&effect->destroy.link);
        effect->surface = NULL;
    }
    pixman_region32_clear(&effect->pending_region);
    pixman_region32_clear(&effect->current_region);
    blur_schedule_outputs(effect->server);
}

static void blur_surface_destroy_request(struct wl_client *client,
                                          struct wl_resource *resource)
{
    (void)client;
    wl_resource_destroy(resource);
}

static void blur_surface_set_region(struct wl_client *client,
                                    struct wl_resource *resource,
                                    struct wl_resource *region_resource)
{
    (void)client;
    struct tc_blur_surface *effect = wl_resource_get_user_data(resource);
    if (!effect || !effect->surface) {
        wl_resource_post_error(resource, 0,
                               "the associated wl_surface has been destroyed");
        return;
    }

    if (region_resource) {
        pixman_region32_t *region = wlr_region_from_resource(region_resource);
        pixman_region32_copy(&effect->pending_region, region);
    } else {
        pixman_region32_clear(&effect->pending_region);
    }
    effect->region_pending = true;
}

static const struct ext_background_effect_surface_v1_interface
    background_effect_surface_impl = {
        .destroy = blur_surface_destroy_request,
        .set_blur_region = blur_surface_set_region,
    };

static void background_effect_manager_destroy(struct wl_client *client,
                                               struct wl_resource *resource)
{
    (void)client;
    wl_resource_destroy(resource);
}

static void background_effect_manager_get_surface(
    struct wl_client *client, struct wl_resource *manager_resource,
    uint32_t id, struct wl_resource *surface_resource)
{
    struct tc_server *server = wl_resource_get_user_data(manager_resource);
    struct wlr_surface *surface = wlr_surface_from_resource(surface_resource);
    if (!server || !surface) {
        wl_client_post_no_memory(client);
        return;
    }

    struct tc_blur_surface *existing;
    wl_list_for_each(existing, &server->blur_surfaces, link) {
        if (existing->surface == surface) {
            /* Protocol error background_effect_exists (value 0). */
            wl_resource_post_error(manager_resource, 0,
                                   "wl_surface already has a background effect");
            return;
        }
    }

    struct tc_blur_surface *effect = calloc(1, sizeof(*effect));
    if (!effect) {
        wl_client_post_no_memory(client);
        return;
    }
    effect->server = server;
    effect->surface = surface;
    pixman_region32_init(&effect->pending_region);
    pixman_region32_init(&effect->current_region);

    effect->resource = wl_resource_create(
        client, &ext_background_effect_surface_v1_interface, 1, id);
    if (!effect->resource) {
        pixman_region32_fini(&effect->pending_region);
        pixman_region32_fini(&effect->current_region);
        free(effect);
        wl_client_post_no_memory(client);
        return;
    }

    wl_resource_set_implementation(effect->resource,
        &background_effect_surface_impl, effect,
        blur_surface_resource_destroy);
    effect->commit.notify = blur_surface_commit;
    wl_signal_add(&surface->events.commit, &effect->commit);
    effect->destroy.notify = blur_surface_destroy;
    wl_signal_add(&surface->events.destroy, &effect->destroy);
    wl_list_insert(server->blur_surfaces.prev, &effect->link);

    wlr_log(WLR_INFO,
            "techCompositor: registered background effect surface client=%p",
            (void *)client);
}

static const struct ext_background_effect_manager_v1_interface
    background_effect_manager_impl = {
        .destroy = background_effect_manager_destroy,
        .get_background_effect = background_effect_manager_get_surface,
    };

static void background_effect_manager_bind(struct wl_client *client,
                                            void *data, uint32_t version,
                                            uint32_t id)
{
    struct tc_server *server = data;
    struct wl_resource *resource = wl_resource_create(
        client, &ext_background_effect_manager_v1_interface,
        version < 1 ? version : 1, id);
    if (!resource) {
        wl_client_post_no_memory(client);
        return;
    }

    wl_resource_set_implementation(resource, &background_effect_manager_impl,
                                   server, NULL);
    ext_background_effect_manager_v1_send_capabilities(resource, 1);
}

static bool background_effect_manager_create(struct tc_server *server)
{
    server->background_effect_global = wl_global_create(
        server->display, &ext_background_effect_manager_v1_interface,
        1, server, background_effect_manager_bind);
    if (!server->background_effect_global) {
        wlr_log(WLR_ERROR,
                "techCompositor: failed to create background effect global");
        return false;
    }

    wlr_log(WLR_INFO,
            "techCompositor: ext-background-effect-v1 advertised (blur capability enabled)");
    return true;
}

static struct wlr_scene_tree *tree_for_layer(struct tc_server *server,
                                              enum zwlr_layer_shell_v1_layer layer)
{
    switch (layer) {
    case ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND:
        return server->background_layer;
    case ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM:
        return server->bottom_layer;
    case ZWLR_LAYER_SHELL_V1_LAYER_TOP:
        return server->top_layer;
    case ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY:
    default:
        return server->overlay_layer;
    }
}

static struct tc_output *find_output(struct tc_server *server,
                                     struct wlr_output *wlr_output)
{
    struct tc_output *output;
    wl_list_for_each(output, &server->outputs, link) {
        if (output->wlr == wlr_output) {
            return output;
        }
    }
    return NULL;
}

static struct tc_view *view_from_node(struct wlr_scene_node *node)
{
    while (node != NULL && node->data == NULL) {
        node = node->parent ? &node->parent->node : NULL;
    }
    return node ? node->data : NULL;
}

static void focus_layer(struct tc_server *server,
                        struct wlr_layer_surface_v1 *layer)
{
    if (!layer) {
        return;
    }
    server->keyboard_layer = layer;
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
    if (keyboard) {
        wlr_seat_keyboard_notify_enter(server->seat, layer->surface,
                                       keyboard->keycodes,
                                       keyboard->num_keycodes,
                                       &keyboard->modifiers);
    } else {
        wlr_seat_keyboard_notify_enter(server->seat, layer->surface, NULL, 0, NULL);
    }
}

static void focus_view(struct tc_view *view)
{
    if (!view || !view->mapped) {
        return;
    }

    struct tc_server *server = view->server;
    struct wlr_surface *previous = server->seat->keyboard_state.focused_surface;
    if (previous && previous != view->xdg->surface) {
        struct wlr_xdg_toplevel *previous_toplevel =
            wlr_xdg_toplevel_try_from_wlr_surface(previous);
        if (previous_toplevel) {
            wlr_xdg_toplevel_set_activated(previous_toplevel, false);
        }
    }

    server->keyboard_layer = NULL;
    wlr_scene_node_raise_to_top(view->node);
    wl_list_remove(&view->link);
    wl_list_insert(&server->views, &view->link);
    wlr_xdg_toplevel_set_activated(view->xdg->toplevel, true);

    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
    if (keyboard) {
        wlr_seat_keyboard_notify_enter(server->seat, view->xdg->surface,
                                       keyboard->keycodes,
                                       keyboard->num_keycodes,
                                       &keyboard->modifiers);
    } else {
        wlr_seat_keyboard_notify_enter(server->seat, view->xdg->surface, NULL, 0, NULL);
    }
}

static void restore_keyboard_focus(struct tc_server *server)
{
    server->keyboard_layer = NULL;
    if (!wl_list_empty(&server->views)) {
        struct tc_view *view = wl_container_of(server->views.next, view, link);
        focus_view(view);
    } else {
        wlr_seat_keyboard_notify_clear_focus(server->seat);
    }
}

static void arrange_layers(struct tc_output *output)
{
    if (!output) {
        return;
    }

    struct wlr_box full = {0};
    wlr_output_layout_get_box(output->server->output_layout, output->wlr, &full);
    if (full.width <= 0 || full.height <= 0) {
        full.width = output->wlr->width;
        full.height = output->wlr->height;
        full.x = 0;
        full.y = 0;
    }

    struct wlr_box usable = full;
    const enum zwlr_layer_shell_v1_layer order[] = {
        ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY,
        ZWLR_LAYER_SHELL_V1_LAYER_TOP,
        ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM,
        ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND
    };

    /* Exclusive surfaces reserve space first; non-exclusive surfaces are
     * then placed against the full output geometry. */
    for (int exclusive_pass = 1; exclusive_pass >= 0; --exclusive_pass) {
        for (size_t layer_index = 0;
             layer_index < sizeof(order) / sizeof(order[0]);
             ++layer_index) {
            struct tc_layer *layer;
            wl_list_for_each(layer, &output->server->layers, link) {
                if (layer->output != output || !layer->surface->initialized ||
                    layer->surface->current.layer != order[layer_index]) {
                    continue;
                }
                const bool exclusive = layer->surface->current.exclusive_zone > 0;
                if (exclusive != (exclusive_pass == 1)) {
                    continue;
                }
                wlr_scene_layer_surface_v1_configure(layer->scene, &full, &usable);
            }
        }
    }
}

static void layer_commit(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_layer *layer = wl_container_of(listener, layer, commit);
    struct wlr_layer_surface_v1 *surface = layer->surface;

    /* wlroots only accepts configure requests after the client's mandatory
     * empty initial commit has initialized this layer_surface. Do not wait
     * for a mapped buffer here: this commit is what we must answer in order
     * for the client to be allowed to send that buffer. */
    if (!surface->initialized) {
        return;
    }

    struct wlr_scene_tree *target = tree_for_layer(layer->server,
                                                    surface->current.layer);
    wlr_scene_node_set_enabled(&target->node, true);
    if (layer->scene->tree->node.parent != target) {
        wlr_scene_node_reparent(&layer->scene->tree->node, target);
    }

    /* The helper computes the real requested size from the current anchors:
     * all four wallpaper anchors resolve to the full output width x height.
     * This is required on initial_commit for BACKGROUND just as for TOP. */
    arrange_layers(layer->output);
    if (surface->initial_commit) {
        struct wlr_box output_box = {0};
        if (layer->output) {
            wlr_output_layout_get_box(layer->server->output_layout,
                                      layer->output->wlr, &output_box);
        }
        if (output_box.width <= 0 || output_box.height <= 0) {
            output_box.width = layer->output ? layer->output->wlr->width : 0;
            output_box.height = layer->output ? layer->output->wlr->height : 0;
        }
        wlr_log(WLR_INFO,
                "techCompositor: configured layer namespace=%s layer=%u output=%dx%d parent=%s",
                surface->namespace ? surface->namespace : "(unset)",
                (unsigned)surface->current.layer,
                output_box.width, output_box.height,
                layer->scene->tree->node.parent == target ? "correct" : "wrong");
    }
}

static void layer_map(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_layer *layer = wl_container_of(listener, layer, map);
    struct wlr_scene_tree *target = tree_for_layer(
        layer->server, layer->surface->current.layer);

    wlr_scene_node_set_enabled(&target->node, true);
    if (layer->scene->tree->node.parent != target) {
        wlr_scene_node_reparent(&layer->scene->tree->node, target);
    }
    wlr_scene_node_set_enabled(&layer->scene->tree->node, true);
    layer->mapped = true;
    arrange_layers(layer->output);

    const int width = layer->surface->surface->current.width;
    const int height = layer->surface->surface->current.height;
    wlr_log(WLR_INFO,
            "techCompositor: mapped layer namespace=%s layer=%u size=%dx%d exclusive_zone=%d enabled=%d parent=%s",
            layer->surface->namespace ? layer->surface->namespace : "(unset)",
            (unsigned)layer->surface->current.layer, width, height,
            layer->surface->current.exclusive_zone,
            layer->scene->tree->node.enabled,
            layer->scene->tree->node.parent == target &&
            target->node.parent == &layer->server->scene->tree ? "scene-root" : "wrong");

    if (layer->surface->current.keyboard_interactive ==
        ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE) {
        focus_layer(layer->server, layer->surface);
    }
}

static void layer_unmap(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_layer *layer = wl_container_of(listener, layer, unmap);
    layer->mapped = false;
    wlr_scene_node_set_enabled(&layer->scene->tree->node, false);
    if (layer->server->keyboard_layer == layer->surface) {
        restore_keyboard_focus(layer->server);
    }
    arrange_layers(layer->output);
}

static void layer_destroy(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_layer *layer = wl_container_of(listener, layer, destroy);
    struct tc_output *output = layer->output;

    if (layer->server->keyboard_layer == layer->surface) {
        restore_keyboard_focus(layer->server);
    }

    wl_list_remove(&layer->commit.link);
    wl_list_remove(&layer->map.link);
    wl_list_remove(&layer->unmap.link);
    wl_list_remove(&layer->new_popup.link);
    wl_list_remove(&layer->link);
    wl_list_remove(&layer->destroy.link);
    free(layer);
    arrange_layers(output);
}

static void layer_new_popup(struct wl_listener *listener, void *data)
{
    struct tc_layer *layer = wl_container_of(listener, layer, new_popup);
    struct wlr_xdg_popup *popup = data;
    popup->base->data = wlr_scene_xdg_surface_create(layer->scene->tree,
                                                     popup->base);
}

static void new_layer_surface(struct wl_listener *listener, void *data)
{
    struct tc_server *server = wl_container_of(listener, server, new_layer_surface);
    struct wlr_layer_surface_v1 *surface = data;

    struct tc_output *output = surface->output
        ? find_output(server, surface->output)
        : NULL;
    if (!output && !wl_list_empty(&server->outputs)) {
        output = wl_container_of(server->outputs.next, output, link);
        surface->output = output->wlr;
    }
    if (!output) {
        wlr_log(WLR_ERROR, "techCompositor: layer surface arrived before an output");
        wlr_layer_surface_v1_destroy(surface);
        return;
    }

    struct tc_layer *layer = calloc(1, sizeof(*layer));
    if (!layer) {
        wlr_layer_surface_v1_destroy(surface);
        return;
    }

    layer->server = server;
    layer->surface = surface;
    layer->output = output;
    layer->scene = wlr_scene_layer_surface_v1_create(
        tree_for_layer(server, surface->pending.layer), surface);
    if (!layer->scene) {
        free(layer);
        wlr_layer_surface_v1_destroy(surface);
        return;
    }

    /* Popups opened by panels (for example QML combo boxes) must remain
     * children of the panel instead of becoming ordinary application windows. */
    surface->data = layer->scene->tree;
    layer->commit.notify = layer_commit;
    wl_signal_add(&surface->surface->events.commit, &layer->commit);
    layer->map.notify = layer_map;
    wl_signal_add(&surface->surface->events.map, &layer->map);
    layer->unmap.notify = layer_unmap;
    wl_signal_add(&surface->surface->events.unmap, &layer->unmap);
    layer->destroy.notify = layer_destroy;
    wl_signal_add(&surface->events.destroy, &layer->destroy);
    layer->new_popup.notify = layer_new_popup;
    wl_signal_add(&surface->events.new_popup, &layer->new_popup);

    wl_list_insert(server->layers.prev, &layer->link);
    if (surface->initialized) {
        arrange_layers(output);
    }
}

static void verify_scene_frame(struct tc_server *server)
{
    if (server->scene_frame_verified) {
        return;
    }

    unsigned xdg_visible = 0;
    unsigned background_visible = 0;

    struct tc_view *view;
    wl_list_for_each(view, &server->views, link) {
        const int width = view->xdg->surface->current.width;
        const int height = view->xdg->surface->current.height;
        if (view->mapped && view->node && view->node->enabled &&
            view->node->parent == server->windows_layer &&
            server->windows_layer->node.enabled &&
            server->windows_layer->node.parent == &server->scene->tree &&
            width > 0 && height > 0) {
            ++xdg_visible;
        }
    }

    struct tc_layer *layer;
    wl_list_for_each(layer, &server->layers, link) {
        const int width = layer->surface->surface->current.width;
        const int height = layer->surface->surface->current.height;
        if (layer->mapped &&
            layer->surface->current.layer == ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND &&
            layer->scene && layer->scene->tree->node.enabled &&
            layer->scene->tree->node.parent == server->background_layer &&
            server->background_layer->node.enabled &&
            server->background_layer->node.parent == &server->scene->tree &&
            width > 0 && height > 0) {
            ++background_visible;
        }
    }

    if (xdg_visible > 0 && background_visible > 0) {
        server->scene_frame_verified = true;
        wlr_log(WLR_INFO,
                "techCompositor: SCENE_FRAME_OK xdg_toplevel=%u background_layer=%u",
                xdg_visible, background_visible);
    }
}


static struct wlr_scene_node *blur_surface_scene_node(
    struct tc_server *server, struct wlr_surface *surface,
    struct tc_output *output)
{
    struct tc_layer *layer;
    wl_list_for_each(layer, &server->layers, link) {
        if (layer->mapped && layer->output == output &&
            layer->surface->surface == surface) {
            return &layer->scene->tree->node;
        }
    }
    return NULL;
}

static bool output_has_blur(struct tc_output *output)
{
    struct tc_blur_surface *effect;
    wl_list_for_each(effect, &output->server->blur_surfaces, link) {
        if (effect->surface &&
            pixman_region32_not_empty(&effect->current_region) &&
            blur_surface_scene_node(output->server, effect->surface, output)) {
            return true;
        }
    }
    return false;
}

static bool blur_format_supported(struct wlr_renderer *renderer,
                                  uint32_t format)
{
    if (format != DRM_FORMAT_ARGB8888 &&
        format != DRM_FORMAT_XRGB8888 &&
        format != DRM_FORMAT_ABGR8888 &&
        format != DRM_FORMAT_XBGR8888) {
        return false;
    }

    size_t count = 0;
    const uint32_t *formats =
        wlr_renderer_get_shm_texture_formats(renderer, &count);
    for (size_t i = 0; formats && i < count; ++i) {
        if (formats[i] == format) {
            return true;
        }
    }
    return false;
}

/* Downsample the captured underlay to one quarter size and apply a separable
 * box blur. Scaling the small texture back to output size gives a soft,
 * inexpensive acrylic blur that works with both Pixman and GLES2 renderers. */
static uint8_t *blur_downsample(const struct tc_output *output,
                                int *width_out, int *height_out,
                                size_t *stride_out)
{
    const int source_width = output->blur_capture_width;
    const int source_height = output->blur_capture_height;
    const int width = (source_width + 3) / 4;
    const int height = (source_height + 3) / 4;
    const size_t stride = (size_t)width * 4;
    uint8_t *small = calloc((size_t)height, stride);
    uint8_t *horizontal = calloc((size_t)height, stride);
    uint8_t *blurred = calloc((size_t)height, stride);
    if (!small || !horizontal || !blurred) {
        free(small);
        free(horizontal);
        free(blurred);
        return NULL;
    }

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned sums[4] = {0, 0, 0, 0};
            unsigned samples = 0;
            for (int oy = 0; oy < 4; ++oy) {
                int sy = y * 4 + oy;
                if (sy >= source_height) {
                    continue;
                }
                if (output->blur_capture_flags &
                    WLR_RENDERER_READ_PIXELS_Y_INVERT) {
                    sy = source_height - 1 - sy;
                }
                for (int ox = 0; ox < 4; ++ox) {
                    const int sx = x * 4 + ox;
                    if (sx >= source_width) {
                        continue;
                    }
                    const uint8_t *pixel = output->blur_capture +
                        (size_t)sy * output->blur_capture_stride +
                        (size_t)sx * 4;
                    for (int channel = 0; channel < 4; ++channel) {
                        sums[channel] += pixel[channel];
                    }
                    ++samples;
                }
            }
            uint8_t *pixel = small + (size_t)y * stride + (size_t)x * 4;
            for (int channel = 0; channel < 4; ++channel) {
                pixel[channel] = (uint8_t)(sums[channel] / samples);
            }
        }
    }

    const int radius = 4;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t *pixel = horizontal + (size_t)y * stride + (size_t)x * 4;
            int samples = 0;
            unsigned sums[4] = {0, 0, 0, 0};
            for (int offset = -radius; offset <= radius; ++offset) {
                const int sx = x + offset;
                if (sx < 0 || sx >= width) {
                    continue;
                }
                const uint8_t *source =
                    small + (size_t)y * stride + (size_t)sx * 4;
                for (int channel = 0; channel < 4; ++channel) {
                    sums[channel] += source[channel];
                }
                ++samples;
            }
            for (int channel = 0; channel < 4; ++channel) {
                pixel[channel] = (uint8_t)(sums[channel] / samples);
            }
        }
    }

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t *pixel = blurred + (size_t)y * stride + (size_t)x * 4;
            int samples = 0;
            unsigned sums[4] = {0, 0, 0, 0};
            for (int offset = -radius; offset <= radius; ++offset) {
                const int sy = y + offset;
                if (sy < 0 || sy >= height) {
                    continue;
                }
                const uint8_t *source =
                    horizontal + (size_t)sy * stride + (size_t)x * 4;
                for (int channel = 0; channel < 4; ++channel) {
                    sums[channel] += source[channel];
                }
                ++samples;
            }
            for (int channel = 0; channel < 4; ++channel) {
                pixel[channel] = (uint8_t)(sums[channel] / samples);
            }
        }
    }

    free(small);
    free(horizontal);
    *width_out = width;
    *height_out = height;
    *stride_out = stride;
    return blurred;
}

static void blur_prepare_texture(struct tc_output *output)
{
    if (!output->blur_capture) {
        return;
    }

    struct wlr_renderer *renderer = output->server->renderer;
    if (!blur_format_supported(renderer, output->blur_capture_format)) {
        wlr_log(WLR_ERROR,
                "techCompositor: renderer cannot sample the output readback format 0x%x",
                output->blur_capture_format);
        free(output->blur_capture);
        output->blur_capture = NULL;
        return;
    }

    int width = 0;
    int height = 0;
    size_t stride = 0;
    uint8_t *pixels = blur_downsample(output, &width, &height, &stride);
    if (!pixels) {
        free(output->blur_capture);
        output->blur_capture = NULL;
        return;
    }

    if (output->blur_texture &&
        output->blur_texture->width == (uint32_t)width &&
        output->blur_texture->height == (uint32_t)height &&
        output->blur_texture_format == output->blur_capture_format) {
        if (!wlr_texture_write_pixels(output->blur_texture,
                (uint32_t)stride, width, height, 0, 0, 0, 0, pixels)) {
            wlr_texture_destroy(output->blur_texture);
            output->blur_texture = NULL;
        }
    } else if (output->blur_texture) {
        wlr_texture_destroy(output->blur_texture);
        output->blur_texture = NULL;
    }

    if (!output->blur_texture) {
        output->blur_texture = wlr_texture_from_pixels(
            renderer, output->blur_capture_format, (uint32_t)stride,
            width, height, pixels);
    }
    if (output->blur_texture) {
        output->blur_texture_format = output->blur_capture_format;
    }

    free(pixels);
    free(output->blur_capture);
    output->blur_capture = NULL;
}

static bool blur_capture_underlay(struct tc_output *output)
{
    struct wlr_output *wlr_output = output->wlr;
    struct wlr_renderer *renderer = output->server->renderer;
    const uint32_t format = wlr_output_preferred_read_format(wlr_output);
    if (!blur_format_supported(renderer, format)) {
        return false;
    }

    const int width = wlr_output->width;
    const int height = wlr_output->height;
    const size_t stride = (size_t)width * 4;
    if (width <= 0 || height <= 0 || stride > UINT32_MAX ||
        (size_t)height > SIZE_MAX / stride) {
        return false;
    }

    uint8_t *pixels = malloc((size_t)height * stride);
    if (!pixels) {
        return false;
    }

    uint32_t flags = 0;
    if (!wlr_renderer_read_pixels(renderer, format, &flags,
            (uint32_t)stride, (uint32_t)width, (uint32_t)height,
            0, 0, 0, 0, pixels)) {
        free(pixels);
        return false;
    }

    free(output->blur_capture);
    output->blur_capture = pixels;
    output->blur_capture_format = format;
    output->blur_capture_flags = flags;
    output->blur_capture_width = width;
    output->blur_capture_height = height;
    output->blur_capture_stride = stride;
    return true;
}

static void blur_render_regions(struct tc_output *output,
                                struct wlr_scene_output *scene_output)
{
    if (!output->blur_texture) {
        return;
    }

    struct wlr_output *wlr_output = output->wlr;
    struct wlr_renderer *renderer = output->server->renderer;
    /* The blur texture covers the complete output buffer, so its
     * destination transform is exactly the output's precomputed projection
     * matrix. wlroots 0.19 made the matrix helper private; do not include
     * internal headers just to project a full-output rectangle. */
    float matrix[9];
    memcpy(matrix, wlr_output->transform_matrix, sizeof(matrix));

    int transformed_width = 0;
    int transformed_height = 0;
    wlr_output_transformed_resolution(wlr_output,
        &transformed_width, &transformed_height);
    int logical_width = 0;
    int logical_height = 0;
    wlr_output_effective_resolution(wlr_output,
        &logical_width, &logical_height);
    const float scale = wlr_output->scale;

    struct tc_blur_surface *effect;
    wl_list_for_each(effect, &output->server->blur_surfaces, link) {
        if (!effect->surface ||
            !pixman_region32_not_empty(&effect->current_region)) {
            continue;
        }

        struct wlr_scene_node *node = blur_surface_scene_node(
            output->server, effect->surface, output);
        if (!node) {
            continue;
        }

        int node_x = 0;
        int node_y = 0;
        if (!wlr_scene_node_coords(node, &node_x, &node_y)) {
            continue;
        }
        node_x -= scene_output->x;
        node_y -= scene_output->y;

        int rect_count = 0;
        pixman_box32_t *rects =
            pixman_region32_rectangles(&effect->current_region, &rect_count);
        for (int i = 0; i < rect_count; ++i) {
            int local_left = rects[i].x1;
            int local_top = rects[i].y1;
            int local_right = rects[i].x2;
            int local_bottom = rects[i].y2;
            if (local_left < 0) local_left = 0;
            if (local_top < 0) local_top = 0;
            if (local_right > effect->surface->current.width) {
                local_right = effect->surface->current.width;
            }
            if (local_bottom > effect->surface->current.height) {
                local_bottom = effect->surface->current.height;
            }
            int left = node_x + local_left;
            int top = node_y + local_top;
            int right = node_x + local_right;
            int bottom = node_y + local_bottom;

            if (left < 0) left = 0;
            if (top < 0) top = 0;
            if (right > logical_width) right = logical_width;
            if (bottom > logical_height) bottom = logical_height;
            if (right <= left || bottom <= top) {
                continue;
            }

            struct wlr_box clip = {
                .x = (int)(left * scale + 0.5f),
                .y = (int)(top * scale + 0.5f),
                .width = (int)(right * scale + 0.5f) -
                         (int)(left * scale + 0.5f),
                .height = (int)(bottom * scale + 0.5f) -
                          (int)(top * scale + 0.5f),
            };
            struct wlr_box transformed_clip;
            wlr_box_transform(&transformed_clip, &clip,
                wlr_output_transform_invert(wlr_output->transform),
                transformed_width, transformed_height);
            wlr_renderer_scissor(renderer, &transformed_clip);
            wlr_render_texture_with_matrix(renderer, output->blur_texture,
                                           matrix, 1.0f);
        }
    }

    wlr_renderer_scissor(renderer, NULL);
}

static bool output_render_blur_frame(struct tc_output *output,
                                     struct wlr_scene_output *scene_output)
{
    struct tc_server *server = output->server;
    struct wlr_output *wlr_output = output->wlr;
    struct wlr_renderer *renderer = server->renderer;

    blur_prepare_texture(output);

    int buffer_age = -1;
    if (!wlr_output_attach_render(wlr_output, &buffer_age)) {
        wlr_log(WLR_ERROR,
                "techCompositor: could not attach render buffer for blur on %s",
                wlr_output->name);
        return false;
    }

    wlr_renderer_begin(renderer, wlr_output->width, wlr_output->height);

    const bool background_enabled = server->background_layer->node.enabled;
    const bool bottom_enabled = server->bottom_layer->node.enabled;
    const bool windows_enabled = server->windows_layer->node.enabled;
    const bool top_enabled = server->top_layer->node.enabled;
    const bool overlay_enabled = server->overlay_layer->node.enabled;

    /* First render and capture everything behind tDE's panels. The scene
     * nodes are temporarily hidden by changing their state directly; using
     * wlr_scene_node_set_enabled() here would generate artificial damage. */
    server->top_layer->node.enabled = false;
    server->overlay_layer->node.enabled = false;
    wlr_scene_render_output(server->scene, wlr_output,
        scene_output->x, scene_output->y, NULL);

    bool captured = false;
    if (output->blur_settle_pending) {
        output->blur_settle_pending = false;
    } else {
        captured = blur_capture_underlay(output);
        output->blur_settle_pending = captured;
    }

    /* Apply the previous frame's underlay capture. A one-frame settle pass
     * lets us update the texture outside renderer_begin()/end(), as required
     * by wlroots, while keeping the actual output presentation single-pass. */
    blur_render_regions(output, scene_output);

    server->background_layer->node.enabled = false;
    server->bottom_layer->node.enabled = false;
    server->windows_layer->node.enabled = false;
    server->top_layer->node.enabled = top_enabled;
    server->overlay_layer->node.enabled = overlay_enabled;
    wlr_scene_render_output(server->scene, wlr_output,
        scene_output->x, scene_output->y, NULL);

    server->background_layer->node.enabled = background_enabled;
    server->bottom_layer->node.enabled = bottom_enabled;
    server->windows_layer->node.enabled = windows_enabled;
    server->top_layer->node.enabled = top_enabled;
    server->overlay_layer->node.enabled = overlay_enabled;

    wlr_output_render_software_cursors(wlr_output, NULL);
    wlr_renderer_end(renderer);

    int damage_width = 0;
    int damage_height = 0;
    wlr_output_transformed_resolution(wlr_output,
        &damage_width, &damage_height);
    pixman_region32_t damage;
    pixman_region32_init_rect(&damage, 0, 0, damage_width, damage_height);
    wlr_output_set_damage(wlr_output, &damage);
    pixman_region32_fini(&damage);

    if (!wlr_output_commit(wlr_output)) {
        wlr_log(WLR_ERROR,
                "techCompositor: blur frame commit failed for %s",
                wlr_output->name);
        return false;
    }

    if (captured) {
        wlr_output_schedule_frame(wlr_output);
    }
    if (output->blur_texture && !output->blur_logged) {
        output->blur_logged = true;
        wlr_log(WLR_INFO,
                "techCompositor: compositor blur active on output %s (%dx%d capture)",
                wlr_output->name, output->blur_capture_width,
                output->blur_capture_height);
    }
    return true;
}

static void output_frame(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_output *output = wl_container_of(listener, output, frame);
    struct wlr_scene_output *scene_output =
        wlr_scene_get_scene_output(output->server->scene, output->wlr);
    if (!scene_output) {
        return;
    }

    if (output_has_blur(output)) {
        if (!output_render_blur_frame(output, scene_output)) {
            return;
        }
    } else if (!wlr_scene_output_commit(scene_output, NULL)) {
        wlr_log(WLR_ERROR, "techCompositor: scene frame commit failed for %s",
                output->wlr->name);
        return;
    }

    verify_scene_frame(output->server);

    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    wlr_scene_output_send_frame_done(scene_output, &now);
}

static void output_destroy(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_output *output = wl_container_of(listener, output, destroy);
    struct tc_layer *layer;
    wl_list_for_each(layer, &output->server->layers, link) {
        if (layer->output == output) {
            layer->output = NULL;
        }
    }
    if (output->blur_texture) {
        wlr_texture_destroy(output->blur_texture);
        output->blur_texture = NULL;
    }
    free(output->blur_capture);
    output->blur_capture = NULL;
    wl_list_remove(&output->frame.link);
    wl_list_remove(&output->destroy.link);
    wl_list_remove(&output->link);
    free(output);
}

static void new_output(struct wl_listener *listener, void *data)
{
    struct tc_server *server = wl_container_of(listener, server, new_output);
    struct wlr_output *wlr_output = data;

    if (!wlr_output_init_render(wlr_output, server->allocator, server->renderer)) {
        wlr_log(WLR_ERROR, "techCompositor: could not initialize output renderer");
        return;
    }

    struct wlr_output_state state;
    wlr_output_state_init(&state);
    wlr_output_state_set_enabled(&state, true);
    struct wlr_output_mode *mode = wlr_output_preferred_mode(wlr_output);
    if (mode) {
        wlr_output_state_set_mode(&state, mode);
    }
    if (!wlr_output_commit_state(wlr_output, &state)) {
        wlr_output_state_finish(&state);
        wlr_log(WLR_ERROR, "techCompositor: could not enable output %s",
                wlr_output->name);
        return;
    }
    wlr_output_state_finish(&state);

    struct tc_output *output = calloc(1, sizeof(*output));
    if (!output) {
        return;
    }
    output->server = server;
    output->wlr = wlr_output;
    output->frame.notify = output_frame;
    wl_signal_add(&wlr_output->events.frame, &output->frame);
    output->destroy.notify = output_destroy;
    wl_signal_add(&wlr_output->events.destroy, &output->destroy);
    wl_list_insert(server->outputs.prev, &output->link);

    struct wlr_output_layout_output *layout_output =
        wlr_output_layout_add_auto(server->output_layout, wlr_output);
    struct wlr_scene_output *scene_output =
        wlr_scene_output_create(server->scene, wlr_output);
    if (!layout_output || !scene_output) {
        wlr_log(WLR_ERROR, "techCompositor: could not add output to scene");
        return;
    }
    wlr_scene_output_layout_add_output(server->scene_layout,
                                       layout_output, scene_output);
    arrange_layers(output);
    wlr_log(WLR_INFO, "techCompositor: output %s ready (%dx%d)",
            wlr_output->name, wlr_output->width, wlr_output->height);
}

static void view_map(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_view *view = wl_container_of(listener, view, map);
    struct tc_server *server = view->server;

    view->mapped = true;
    wl_list_insert(&server->views, &view->link);

    /* A scene xdg tree can be created before its first buffer is committed.
     * Explicitly enable both the application layer and this surface on map;
     * keep it above background/bottom surfaces and below top panels/overlays. */
    wlr_scene_node_set_enabled(&server->windows_layer->node, true);
    wlr_scene_node_set_enabled(view->node, true);

    struct wlr_box output_box = {0};
    wlr_output_layout_get_box(server->output_layout, NULL, &output_box);
    const int width = view->xdg->current.geometry.width > 0
        ? view->xdg->current.geometry.width : view->xdg->surface->current.width;
    const int height = view->xdg->current.geometry.height > 0
        ? view->xdg->current.geometry.height : view->xdg->surface->current.height;
    if (output_box.width > 0 && output_box.height > 0) {
        view->x = output_box.x + (output_box.width - width) / 2;
        view->y = output_box.y + (output_box.height - height) / 2;
    } else {
        view->x = 80;
        view->y = 60;
    }
    wlr_scene_node_set_position(view->node, view->x, view->y);
    wlr_scene_node_raise_to_top(view->node);
    wlr_log(WLR_INFO,
            "techCompositor: mapped xdg_toplevel at %d,%d (%dx%d) enabled=%d parent=%s",
            view->x, view->y, width, height, view->node->enabled,
            view->node->parent == server->windows_layer &&
            server->windows_layer->node.parent == &server->scene->tree
                ? "scene-root" : "wrong");
    focus_view(view);
}

static void view_unmap(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_view *view = wl_container_of(listener, view, unmap);
    view->mapped = false;
    if (view == view->server->grabbed_view) {
        view->server->cursor_mode = TC_CURSOR_PASSTHROUGH;
        view->server->grabbed_view = NULL;
    }
    wl_list_remove(&view->link);
    if (view->server->seat->keyboard_state.focused_surface == view->xdg->surface) {
        restore_keyboard_focus(view->server);
    }
}

static void view_surface_commit(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_view *view = wl_container_of(listener, view, commit);
    if (view->xdg->initial_commit) {
        /* wlroots 0.19 no longer sends this initial configure automatically.
         * Reply with an unconstrained size so the client can choose its size
         * and proceed to commit the first buffer (which will then map). */
        wlr_xdg_toplevel_set_size(view->toplevel, 0, 0);
        wlr_log(WLR_INFO, "techCompositor: sent initial configure toplevel app_id=%s",
                view->toplevel->app_id ? view->toplevel->app_id : "(unset)");
    }
}

static void view_destroy(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_view *view = wl_container_of(listener, view, destroy);
    wl_list_remove(&view->map.link);
    wl_list_remove(&view->unmap.link);
    wl_list_remove(&view->commit.link);
    wl_list_remove(&view->destroy.link);
    wl_list_remove(&view->request_move.link);
    wl_list_remove(&view->request_resize.link);
    wl_list_remove(&view->request_maximize.link);
    wl_list_remove(&view->request_fullscreen.link);
    if (view->mapped) {
        wl_list_remove(&view->link);
    }
    free(view);
}

static void begin_interactive(struct tc_view *view, enum tc_cursor_mode mode,
                              uint32_t edges)
{
    struct tc_server *server = view->server;
    struct wlr_surface *focused = server->seat->pointer_state.focused_surface;
    if (!focused || wlr_surface_get_root_surface(focused) != view->xdg->surface) {
        return;
    }

    server->grabbed_view = view;
    server->cursor_mode = mode;
    if (mode == TC_CURSOR_MOVE) {
        server->grab_x = server->cursor->x - view->x;
        server->grab_y = server->cursor->y - view->y;
        return;
    }

    struct wlr_box geometry;
    geometry = view->xdg->current.geometry;
    double edge_x = view->x + geometry.x +
        ((edges & WLR_EDGE_RIGHT) ? geometry.width : 0);
    double edge_y = view->y + geometry.y +
        ((edges & WLR_EDGE_BOTTOM) ? geometry.height : 0);
    server->grab_x = server->cursor->x - edge_x;
    server->grab_y = server->cursor->y - edge_y;
    server->grab_box = geometry;
    server->grab_box.x += view->x;
    server->grab_box.y += view->y;
    server->resize_edges = edges;
}

static void view_request_move(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_view *view = wl_container_of(listener, view, request_move);
    begin_interactive(view, TC_CURSOR_MOVE, 0);
}

static void view_request_resize(struct wl_listener *listener, void *data)
{
    struct wlr_xdg_toplevel_resize_event *event = data;
    struct tc_view *view = wl_container_of(listener, view, request_resize);
    begin_interactive(view, TC_CURSOR_RESIZE, event->edges);
}

static void view_request_maximize(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_view *view = wl_container_of(listener, view, request_maximize);
    wlr_xdg_toplevel_set_maximized(view->xdg->toplevel,
                                   view->xdg->toplevel->requested.maximized);
}

static void view_request_fullscreen(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_view *view = wl_container_of(listener, view, request_fullscreen);
    wlr_xdg_toplevel_set_fullscreen(view->xdg->toplevel,
                                    view->xdg->toplevel->requested.fullscreen);
}

static void new_xdg_toplevel(struct wl_listener *listener, void *data)
{
    struct tc_server *server =
        wl_container_of(listener, server, new_xdg_toplevel);
    struct wlr_xdg_toplevel *toplevel = data;
    struct wlr_xdg_surface *xdg = toplevel->base;

    /* wlroots 0.19 emits shell.events.new_surface when the xdg_surface is
     * first created, before it has a role. Application windows arrive later
     * through shell.events.new_toplevel; listening to new_surface and
     * checking role there silently drops every normal application window. */
    struct tc_view *view = calloc(1, sizeof(*view));
    if (!view) {
        wl_client_post_no_memory(xdg->client->client);
        return;
    }

    view->server = server;
    view->xdg = xdg;
    view->toplevel = toplevel;

    view->tree = wlr_scene_xdg_surface_create(server->windows_layer, xdg);
    view->node = view->tree ? &view->tree->node : NULL;
    if (!view->node) {
        free(view);
        wl_client_post_no_memory(xdg->client->client);
        return;
    }
    view->node->data = view;
    xdg->data = view->tree;
    wlr_scene_node_set_enabled(view->node, false);

    view->map.notify = view_map;
    /* In wlroots 0.19, surface map/unmap are emitted by the underlying
     * wlr_surface; role creation itself is handled by new_toplevel above. */
    wl_signal_add(&xdg->surface->events.map, &view->map);
    view->unmap.notify = view_unmap;
    wl_signal_add(&xdg->surface->events.unmap, &view->unmap);
    view->commit.notify = view_surface_commit;
    wl_signal_add(&xdg->surface->events.commit, &view->commit);
    view->destroy.notify = view_destroy;
    /* In wlroots 0.19 the role object's destroy signal, not
     * xdg_surface.events.destroy, is the lifetime boundary for a toplevel. */
    wl_signal_add(&toplevel->events.destroy, &view->destroy);

    view->request_move.notify = view_request_move;
    wl_signal_add(&toplevel->events.request_move, &view->request_move);
    view->request_resize.notify = view_request_resize;
    wl_signal_add(&toplevel->events.request_resize, &view->request_resize);
    view->request_maximize.notify = view_request_maximize;
    wl_signal_add(&toplevel->events.request_maximize, &view->request_maximize);
    view->request_fullscreen.notify = view_request_fullscreen;
    wl_signal_add(&toplevel->events.request_fullscreen, &view->request_fullscreen);

    wlr_log(WLR_INFO, "techCompositor: registered xdg_toplevel app_id=%s title=%s",
            toplevel->app_id ? toplevel->app_id : "(unset)",
            toplevel->title ? toplevel->title : "(unset)");
}

static void popup_surface_commit(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_popup *managed = wl_container_of(listener, managed, commit);
    if (managed->popup->base->initial_commit) {
        /* Popups also require an initial configure before their first buffer. */
        wlr_xdg_surface_schedule_configure(managed->popup->base);
    }
}

static void popup_destroy(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_popup *managed = wl_container_of(listener, managed, destroy);
    wl_list_remove(&managed->commit.link);
    wl_list_remove(&managed->destroy.link);
    free(managed);
}

static void new_xdg_popup(struct wl_listener *listener, void *data)
{
    struct tc_server *server =
        wl_container_of(listener, server, new_xdg_popup);
    struct wlr_xdg_popup *popup = data;
    struct tc_popup *managed = calloc(1, sizeof(*managed));
    if (!managed) {
        wl_client_post_no_memory(popup->base->client->client);
        return;
    }
    managed->popup = popup;
    managed->commit.notify = popup_surface_commit;
    wl_signal_add(&popup->base->surface->events.commit, &managed->commit);
    managed->destroy.notify = popup_destroy;
    wl_signal_add(&popup->events.destroy, &managed->destroy);

    struct wlr_xdg_surface *parent =
        wlr_xdg_surface_try_from_wlr_surface(popup->parent);
    if (parent && parent->data) {
        popup->base->data = wlr_scene_xdg_surface_create(parent->data, popup->base);
        wlr_log(WLR_DEBUG, "techCompositor: attached xdg_popup to its parent scene");
    } else {
        /* Layer-shell popups are attached by the owning layer surface's
         * new_popup listener. A popup with no known xdg scene parent must not
         * be inserted at the root where it could cover unrelated surfaces. */
        wlr_log(WLR_DEBUG, "techCompositor: xdg_popup is waiting for its layer-shell parent");
    }
}

static void process_cursor_move(struct tc_server *server)
{
    struct tc_view *view = server->grabbed_view;
    if (!view) {
        return;
    }
    view->x = (int)(server->cursor->x - server->grab_x);
    view->y = (int)(server->cursor->y - server->grab_y);
    wlr_scene_node_set_position(view->node, view->x, view->y);
}

static void process_cursor_resize(struct tc_server *server)
{
    struct tc_view *view = server->grabbed_view;
    if (!view) {
        return;
    }

    int left = server->grab_box.x;
    int right = server->grab_box.x + server->grab_box.width;
    int top = server->grab_box.y;
    int bottom = server->grab_box.y + server->grab_box.height;
    const int cursor_x = (int)(server->cursor->x - server->grab_x);
    const int cursor_y = (int)(server->cursor->y - server->grab_y);

    if (server->resize_edges & WLR_EDGE_LEFT) {
        left = cursor_x;
    } else if (server->resize_edges & WLR_EDGE_RIGHT) {
        right = cursor_x;
    }
    if (server->resize_edges & WLR_EDGE_TOP) {
        top = cursor_y;
    } else if (server->resize_edges & WLR_EDGE_BOTTOM) {
        bottom = cursor_y;
    }
    if (right <= left) right = left + 1;
    if (bottom <= top) bottom = top + 1;

    struct wlr_box geometry;
    geometry = view->xdg->current.geometry;
    view->x = left - geometry.x;
    view->y = top - geometry.y;
    wlr_scene_node_set_position(view->node, view->x, view->y);
    wlr_xdg_toplevel_set_size(view->xdg->toplevel,
                              (uint32_t)(right - left),
                              (uint32_t)(bottom - top));
}

static struct wlr_surface *surface_at(struct tc_server *server,
                                      double lx, double ly,
                                      double *sx, double *sy,
                                      struct wlr_scene_node **hit_node)
{
    struct wlr_scene_node *node =
        wlr_scene_node_at(&server->scene->tree.node, lx, ly, sx, sy);
    if (hit_node) {
        *hit_node = node;
    }
    if (!node || node->type != WLR_SCENE_NODE_BUFFER) {
        return NULL;
    }
    struct wlr_scene_buffer *buffer = wlr_scene_buffer_from_node(node);
    struct wlr_scene_surface *scene_surface =
        wlr_scene_surface_try_from_buffer(buffer);
    return scene_surface ? scene_surface->surface : NULL;
}

static void process_cursor_motion(struct tc_server *server, uint32_t time)
{
    if (server->cursor_mode == TC_CURSOR_MOVE) {
        process_cursor_move(server);
        return;
    }
    if (server->cursor_mode == TC_CURSOR_RESIZE) {
        process_cursor_resize(server);
        return;
    }

    double sx = 0;
    double sy = 0;
    struct wlr_surface *surface = surface_at(server, server->cursor->x,
                                              server->cursor->y, &sx, &sy, NULL);
    if (surface) {
        wlr_seat_pointer_notify_enter(server->seat, surface, sx, sy);
        wlr_seat_pointer_notify_motion(server->seat, time, sx, sy);
    } else {
        wlr_seat_pointer_clear_focus(server->seat);
        wlr_cursor_set_xcursor(server->cursor, server->cursor_manager, "left_ptr");
    }
}

static void cursor_motion(struct wl_listener *listener, void *data)
{
    struct tc_server *server = wl_container_of(listener, server, cursor_motion);
    struct wlr_pointer_motion_event *event = data;
    wlr_cursor_move(server->cursor, &event->pointer->base, event->delta_x, event->delta_y);
    process_cursor_motion(server, event->time_msec);
}

static void cursor_motion_absolute(struct wl_listener *listener, void *data)
{
    struct tc_server *server =
        wl_container_of(listener, server, cursor_motion_absolute);
    struct wlr_pointer_motion_absolute_event *event = data;
    wlr_cursor_warp_absolute(server->cursor, &event->pointer->base, event->x, event->y);
    process_cursor_motion(server, event->time_msec);
}

static void cursor_button(struct wl_listener *listener, void *data)
{
    struct tc_server *server = wl_container_of(listener, server, cursor_button);
    struct wlr_pointer_button_event *event = data;

    /* Alt+left-drag moves undecorated windows; Alt+right-drag resizes them.
     * This gives a usable basic window manager without depending on client
     * decorations or a host desktop's window manager. */
    if (event->state == WLR_BUTTON_RELEASED &&
        server->cursor_mode != TC_CURSOR_PASSTHROUGH) {
        server->cursor_mode = TC_CURSOR_PASSTHROUGH;
        server->grabbed_view = NULL;
        return;
    }

    double sx = 0;
    double sy = 0;
    struct wlr_scene_node *node = NULL;
    struct wlr_surface *surface = surface_at(server, server->cursor->x,
                                              server->cursor->y, &sx, &sy, &node);
    struct tc_view *view = node ? view_from_node(node) : NULL;
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
    const uint32_t modifiers = keyboard
        ? wlr_keyboard_get_modifiers(keyboard) : 0;

    if (event->state == WLR_BUTTON_PRESSED &&
        (modifiers & WLR_MODIFIER_ALT) && view &&
        (event->button == BTN_LEFT || event->button == BTN_RIGHT)) {
        if (surface) {
            wlr_seat_pointer_notify_enter(server->seat, surface, sx, sy);
        }
        focus_view(view);
        if (event->button == BTN_LEFT) {
            begin_interactive(view, TC_CURSOR_MOVE, 0);
        } else {
            const struct wlr_box geometry = view->xdg->current.geometry;
            const double local_x = server->cursor->x - (view->x + geometry.x);
            const double local_y = server->cursor->y - (view->y + geometry.y);
            const uint32_t edges =
                (local_x < geometry.width / 2.0 ? WLR_EDGE_LEFT : WLR_EDGE_RIGHT) |
                (local_y < geometry.height / 2.0 ? WLR_EDGE_TOP : WLR_EDGE_BOTTOM);
            begin_interactive(view, TC_CURSOR_RESIZE, edges);
        }
        return;
    }

    wlr_seat_pointer_notify_button(server->seat, event->time_msec,
                                   event->button, event->state);
    if (event->state != WLR_BUTTON_PRESSED) {
        return;
    }

    if (view) {
        focus_view(view);
        return;
    }

    struct wlr_layer_surface_v1 *layer =
        surface ? wlr_layer_surface_v1_try_from_wlr_surface(surface) : NULL;
    if (layer && layer->current.keyboard_interactive !=
                 ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
        focus_layer(server, layer);
    }
}

static void cursor_axis(struct wl_listener *listener, void *data)
{
    struct tc_server *server = wl_container_of(listener, server, cursor_axis);
    struct wlr_pointer_axis_event *event = data;
    wlr_seat_pointer_notify_axis(server->seat, event->time_msec,
                                 event->orientation, event->delta,
                                 event->delta_discrete, event->source,
                                 WL_POINTER_AXIS_RELATIVE_DIRECTION_IDENTICAL);
}

static void cursor_frame(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_server *server = wl_container_of(listener, server, cursor_frame);
    wlr_seat_pointer_notify_frame(server->seat);
}

static void keyboard_modifiers(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_keyboard *keyboard = wl_container_of(listener, keyboard, modifiers);
    wlr_seat_set_keyboard(keyboard->server->seat, keyboard->wlr_keyboard);
    wlr_seat_keyboard_notify_modifiers(keyboard->server->seat,
                                        &keyboard->wlr_keyboard->modifiers);
}

static void spawn_command(const char *command)
{
    if (!command || !*command) {
        return;
    }
    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        execl("/bin/sh", "sh", "-lc", command, (char *)NULL);
        _exit(127);
    }
}

static bool spawn_first_available(const char *const *commands)
{
    for (size_t i = 0; commands[i]; ++i) {
        char probe[256];
        const char *separator = strchr(commands[i], ' ');
        size_t length = separator ? (size_t)(separator - commands[i])
                                  : strlen(commands[i]);
        if (length == 0 || length >= sizeof(probe)) {
            continue;
        }
        memcpy(probe, commands[i], length);
        probe[length] = '\0';
        /* command -v checks PATH without launching a shell command string
         * containing any externally supplied input. */
        char check[320];
        snprintf(check, sizeof(check), "command -v '%s' >/dev/null 2>&1", probe);
        if (system(check) == 0) {
            spawn_command(commands[i]);
            return true;
        }
    }
    return false;
}

static bool handle_keybinding(struct tc_server *server, xkb_keysym_t symbol,
                              uint32_t modifiers)
{
    const bool alt = (modifiers & WLR_MODIFIER_ALT) != 0;
    const bool shift = (modifiers & WLR_MODIFIER_SHIFT) != 0;
    if (!alt) {
        return false;
    }

    if (symbol == XKB_KEY_Escape && !shift) {
        wl_display_terminate(server->display);
        return true;
    }
    if (symbol == XKB_KEY_F4 && !shift && !wl_list_empty(&server->views)) {
        struct tc_view *view = wl_container_of(server->views.next, view, link);
        wlr_xdg_toplevel_send_close(view->xdg->toplevel);
        return true;
    }
    if (symbol == XKB_KEY_F1 && !wl_list_empty(&server->views)) {
        struct tc_view *view = wl_container_of(server->views.prev, view, link);
        focus_view(view);
        return true;
    }
    if (symbol == XKB_KEY_Return || symbol == XKB_KEY_KP_Enter) {
        const char *terminal = getenv("TDE_TERMINAL");
        if (terminal && *terminal) {
            spawn_command(terminal);
        } else {
            static const char *const terminals[] = {
                "foot", "konsole", "kitty", "alacritty",
                "gnome-terminal", "xterm", NULL
            };
            if (!spawn_first_available(terminals)) {
                wlr_log(WLR_INFO, "techCompositor: install a terminal (foot, kitty, alacritty or xterm), or set TDE_TERMINAL");
            }
        }
        return true;
    }
    if (symbol == XKB_KEY_space) {
        /* Prefer tDE's own dock launcher overlay. Fall back to a standalone
         * launcher only when the dock's D-Bus service is not available. */
        if (system("busctl --user status org.tde.Moonlight.Dock >/dev/null 2>&1") == 0) {
            spawn_command("dbus-send --session --type=method_call "
                          "--dest=org.tde.Moonlight.Dock "
                          "/org/tde/Moonlight/Dock "
                          "org.tde.Moonlight.Dock.toggleAppMenu");
        } else {
            static const char *const launchers[] = {
                "wofi --show drun", "rofi -show drun", "fuzzel",
                "bemenu-run", NULL
            };
            if (!spawn_first_available(launchers)) {
                wlr_log(WLR_INFO, "techCompositor: tDE dock launcher unavailable; install wofi, rofi, fuzzel or bemenu");
            }
        }
        return true;
    }
    return false;
}

static void keyboard_key(struct wl_listener *listener, void *data)
{
    struct tc_keyboard *keyboard = wl_container_of(listener, keyboard, key);
    struct tc_server *server = keyboard->server;
    struct wlr_keyboard_key_event *event = data;
    struct wlr_keyboard *wlr_keyboard = keyboard->wlr_keyboard;

    const xkb_keysym_t *symbols = NULL;
    const int count = xkb_state_key_get_syms(wlr_keyboard->xkb_state,
                                              event->keycode + 8, &symbols);
    const uint32_t modifiers = wlr_keyboard_get_modifiers(wlr_keyboard);
    bool handled = false;

    if (event->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
        for (int i = 0; i < count; ++i) {
            if (handle_keybinding(server, symbols[i], modifiers)) {
                handled = true;
                break;
            }
        }
    }

    if (!handled) {
        wlr_seat_set_keyboard(server->seat, keyboard->wlr_keyboard);
        wlr_seat_keyboard_notify_key(server->seat, event->time_msec,
                                     event->keycode, event->state);
    }
}

static void keyboard_destroy(struct wl_listener *listener, void *data)
{
    (void)data;
    struct tc_keyboard *keyboard = wl_container_of(listener, keyboard, destroy);
    wl_list_remove(&keyboard->modifiers.link);
    wl_list_remove(&keyboard->key.link);
    wl_list_remove(&keyboard->destroy.link);
    wl_list_remove(&keyboard->link);
    free(keyboard);
}

static void new_keyboard(struct tc_server *server,
                         struct wlr_input_device *device)
{
    struct tc_keyboard *keyboard = calloc(1, sizeof(*keyboard));
    if (!keyboard) {
        return;
    }
    keyboard->server = server;
    keyboard->device = device;
    keyboard->wlr_keyboard = wlr_keyboard_from_input_device(device);

    struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_rule_names rules = {
        .layout = getenv("XKB_DEFAULT_LAYOUT"),
        .variant = getenv("XKB_DEFAULT_VARIANT"),
        .options = getenv("XKB_DEFAULT_OPTIONS")
    };
    struct xkb_keymap *keymap = context
        ? xkb_keymap_new_from_names(context, &rules, XKB_KEYMAP_COMPILE_NO_FLAGS)
        : NULL;
    if (keymap) {
        wlr_keyboard_set_keymap(keyboard->wlr_keyboard, keymap);
        xkb_keymap_unref(keymap);
    } else {
        wlr_log(WLR_ERROR, "techCompositor: could not create XKB keymap");
    }
    if (context) {
        xkb_context_unref(context);
    }
    wlr_keyboard_set_repeat_info(keyboard->wlr_keyboard, 25, 600);

    keyboard->modifiers.notify = keyboard_modifiers;
    wl_signal_add(&keyboard->wlr_keyboard->events.modifiers, &keyboard->modifiers);
    keyboard->key.notify = keyboard_key;
    wl_signal_add(&keyboard->wlr_keyboard->events.key, &keyboard->key);
    keyboard->destroy.notify = keyboard_destroy;
    wl_signal_add(&device->events.destroy, &keyboard->destroy);
    wl_list_insert(server->keyboards.prev, &keyboard->link);

    wlr_seat_set_keyboard(server->seat, keyboard->wlr_keyboard);
}

static void new_input(struct wl_listener *listener, void *data)
{
    struct tc_server *server = wl_container_of(listener, server, new_input);
    struct wlr_input_device *device = data;

    switch (device->type) {
    case WLR_INPUT_DEVICE_KEYBOARD:
        new_keyboard(server, device);
        break;
    case WLR_INPUT_DEVICE_POINTER:
    case WLR_INPUT_DEVICE_TOUCH:
        wlr_cursor_attach_input_device(server->cursor, device);
        break;
    default:
        break;
    }

    uint32_t capabilities = 0;
    if (!wl_list_empty(&server->keyboards)) {
        capabilities |= WL_SEAT_CAPABILITY_KEYBOARD;
    }
    capabilities |= WL_SEAT_CAPABILITY_POINTER;
    wlr_seat_set_capabilities(server->seat, capabilities);
}

static void request_cursor(struct wl_listener *listener, void *data)
{
    struct tc_server *server = wl_container_of(listener, server, request_cursor);
    struct wlr_seat_pointer_request_set_cursor_event *event = data;
    if (server->seat->pointer_state.focused_client == event->seat_client) {
        wlr_cursor_set_surface(server->cursor, event->surface,
                               event->hotspot_x, event->hotspot_y);
    }
}

static void request_selection(struct wl_listener *listener, void *data)
{
    struct tc_server *server =
        wl_container_of(listener, server, request_selection);
    struct wlr_seat_request_set_selection_event *event = data;
    wlr_seat_set_selection(server->seat, event->source, event->serial);
}

static int handle_terminate_signal(int signal_number, void *data)
{
    (void)signal_number;
    struct tc_server *server = data;
    wl_display_terminate(server->display);
    return 0;
}

static void remove_listener(struct wl_listener *listener)
{
    if (listener->link.next != NULL && listener->link.prev != NULL &&
        listener->link.next != &listener->link) {
        wl_list_remove(&listener->link);
        wl_list_init(&listener->link);
    }
}

static void destroy_server(struct tc_server *server)
{
    /* Detach all listeners owned by tc_server before destroying wlroots
     * globals. xdg_shell and layer_shell require their new_surface signal
     * listener lists to be empty when those globals are destroyed. */
    remove_listener(&server->new_output);
    remove_listener(&server->new_xdg_toplevel);
    remove_listener(&server->new_xdg_popup);
    remove_listener(&server->new_layer_surface);
    remove_listener(&server->cursor_motion);
    remove_listener(&server->cursor_motion_absolute);
    remove_listener(&server->cursor_button);
    remove_listener(&server->cursor_axis);
    remove_listener(&server->cursor_frame);
    remove_listener(&server->new_input);
    remove_listener(&server->request_cursor);
    remove_listener(&server->request_selection);

    if (server->sigint_source) {
        wl_event_source_remove(server->sigint_source);
        server->sigint_source = NULL;
    }
    if (server->sigterm_source) {
        wl_event_source_remove(server->sigterm_source);
        server->sigterm_source = NULL;
    }

    /* Let clients release views and layer surfaces while their scene and
     * seat are still alive. Their destroy callbacks remove per-surface links. */
    if (server->display) {
        wl_display_destroy_clients(server->display);
    }

    if (server->scene) {
        wlr_scene_node_destroy(&server->scene->tree.node);
        server->scene = NULL;
    }
    if (server->cursor_manager) {
        wlr_xcursor_manager_destroy(server->cursor_manager);
        server->cursor_manager = NULL;
    }
    if (server->cursor) {
        wlr_cursor_destroy(server->cursor);
        server->cursor = NULL;
    }
    if (server->output_layout) {
        wlr_output_layout_destroy(server->output_layout);
        server->output_layout = NULL;
    }
    if (server->allocator) {
        wlr_allocator_destroy(server->allocator);
        server->allocator = NULL;
    }
    /* Textures belong to the renderer, so release them before the
     * renderer itself. Backend output destroy callbacks run later. */
    struct tc_output *blur_output;
    wl_list_for_each(blur_output, &server->outputs, link) {
        if (blur_output->blur_texture) {
            wlr_texture_destroy(blur_output->blur_texture);
            blur_output->blur_texture = NULL;
        }
        free(blur_output->blur_capture);
        blur_output->blur_capture = NULL;
    }

    if (server->background_effect_global) {
        wl_global_destroy(server->background_effect_global);
        server->background_effect_global = NULL;
    }

    if (server->renderer) {
        wlr_renderer_destroy(server->renderer);
        server->renderer = NULL;
    }
    if (server->backend) {
        /* Destroy the backend while the seat is still alive. Backend-owned
         * keyboard devices emit their final key releases as they are torn
         * down; our keyboard listeners forward those events through
         * server->seat. Destroying the seat first causes a use-after-free
         * during DRM/libinput teardown (and can abort before VT restoration).
         *
         * The global backend/new-input listener was detached above, and
         * per-device destroy callbacks remove their own listeners while the
         * backend releases keyboards and outputs. */
        wlr_backend_destroy(server->backend);
        server->backend = NULL;
    }
    if (server->seat) {
        wlr_seat_destroy(server->seat);
        server->seat = NULL;
    }
    if (server->display) {
        wl_display_destroy(server->display);
        server->display = NULL;
    }
}

static bool initialize_server(struct tc_server *server)
{
    wl_list_init(&server->outputs);
    wl_list_init(&server->views);
    wl_list_init(&server->layers);
    wl_list_init(&server->keyboards);
    wl_list_init(&server->blur_surfaces);

    server->display = wl_display_create();
    if (!server->display) {
        wlr_log(WLR_ERROR, "techCompositor: failed to create Wayland display");
        return false;
    }

    server->backend = wlr_backend_autocreate(
        wl_display_get_event_loop(server->display), NULL);
    if (!server->backend) {
        wlr_log(WLR_ERROR, "techCompositor: no usable display backend; check DRM/seat access or set WLR_BACKENDS=wayland for nested mode");
        return false;
    }

    server->renderer = wlr_renderer_autocreate(server->backend);
    if (!server->renderer) {
        wlr_log(WLR_ERROR, "techCompositor: failed to create renderer");
        return false;
    }
    if (!wlr_renderer_init_wl_display(server->renderer, server->display)) {
        wlr_log(WLR_ERROR, "techCompositor: failed to initialize Wayland renderer globals");
        return false;
    }

    server->allocator = wlr_allocator_autocreate(server->backend, server->renderer);
    if (!server->allocator) {
        wlr_log(WLR_ERROR, "techCompositor: failed to create output allocator");
        return false;
    }

    wlr_compositor_create(server->display, 6, server->renderer);
    wlr_subcompositor_create(server->display);
    wlr_data_device_manager_create(server->display);

    server->output_layout = wlr_output_layout_create(server->display);
    if (!server->output_layout) {
        wlr_log(WLR_ERROR, "techCompositor: failed to create output layout");
        return false;
    }

    server->scene = wlr_scene_create();
    if (!server->scene) {
        return false;
    }
    server->scene_layout =
        wlr_scene_attach_output_layout(server->scene, server->output_layout);

    /* Scene order is intentional: wallpapers, bottom panels, application
     * windows, top panels, then overlays/launchers. */
    server->background_layer = wlr_scene_tree_create(&server->scene->tree);
    server->bottom_layer = wlr_scene_tree_create(&server->scene->tree);
    server->windows_layer = wlr_scene_tree_create(&server->scene->tree);
    server->top_layer = wlr_scene_tree_create(&server->scene->tree);
    server->overlay_layer = wlr_scene_tree_create(&server->scene->tree);

    server->new_output.notify = new_output;
    wl_signal_add(&server->backend->events.new_output, &server->new_output);

    server->xdg_shell = wlr_xdg_shell_create(server->display, 6);
    if (!server->xdg_shell) {
        wlr_log(WLR_ERROR, "techCompositor: failed to create xdg-shell global");
        return false;
    }
    server->new_xdg_toplevel.notify = new_xdg_toplevel;
    wl_signal_add(&server->xdg_shell->events.new_toplevel,
                  &server->new_xdg_toplevel);
    server->new_xdg_popup.notify = new_xdg_popup;
    wl_signal_add(&server->xdg_shell->events.new_popup,
                  &server->new_xdg_popup);

    server->layer_shell = wlr_layer_shell_v1_create(server->display, 4);
    if (!server->layer_shell) {
        wlr_log(WLR_ERROR, "techCompositor: failed to create layer-shell global");
        return false;
    }
    if (!background_effect_manager_create(server)) {
        return false;
    }
    server->new_layer_surface.notify = new_layer_surface;
    wl_signal_add(&server->layer_shell->events.new_surface,
                  &server->new_layer_surface);

    server->cursor = wlr_cursor_create();
    wlr_cursor_attach_output_layout(server->cursor, server->output_layout);
    server->cursor_manager = wlr_xcursor_manager_create(NULL, 24);
    if (server->cursor_manager) {
        wlr_xcursor_manager_load(server->cursor_manager, 1);
    }

    server->cursor_motion.notify = cursor_motion;
    wl_signal_add(&server->cursor->events.motion, &server->cursor_motion);
    server->cursor_motion_absolute.notify = cursor_motion_absolute;
    wl_signal_add(&server->cursor->events.motion_absolute,
                  &server->cursor_motion_absolute);
    server->cursor_button.notify = cursor_button;
    wl_signal_add(&server->cursor->events.button, &server->cursor_button);
    server->cursor_axis.notify = cursor_axis;
    wl_signal_add(&server->cursor->events.axis, &server->cursor_axis);
    server->cursor_frame.notify = cursor_frame;
    wl_signal_add(&server->cursor->events.frame, &server->cursor_frame);

    server->seat = wlr_seat_create(server->display, "seat0");
    server->new_input.notify = new_input;
    wl_signal_add(&server->backend->events.new_input, &server->new_input);
    server->request_cursor.notify = request_cursor;
    wl_signal_add(&server->seat->events.request_set_cursor,
                  &server->request_cursor);
    server->request_selection.notify = request_selection;
    wl_signal_add(&server->seat->events.request_set_selection,
                  &server->request_selection);
    wlr_seat_set_capabilities(server->seat, WL_SEAT_CAPABILITY_POINTER);

    server->sigint_source = wl_event_loop_add_signal(
        wl_display_get_event_loop(server->display), SIGINT,
        handle_terminate_signal, server);
    server->sigterm_source = wl_event_loop_add_signal(
        wl_display_get_event_loop(server->display), SIGTERM,
        handle_terminate_signal, server);

    return true;
}

static void print_help(const char *program)
{
    printf("techCompositor - the native Wayland compositor for tDE Moonlight\n\n");
    printf("Usage: %s [options]\n\n", program);
    printf("Options:\n");
    printf("  -s, --startup COMMAND   Run COMMAND after the Wayland display is ready\n");
    printf("  -v, --version           Show version\n");
    printf("  -h, --help              Show this help\n\n");
    printf("Nested testing:\n");
    printf("  WLR_BACKENDS=wayland %s -s 'tde-session'\n", program);
    printf("  WLR_BACKENDS=x11 %s -s 'tde-session'\n", program);
}

int main(int argc, char **argv)
{
    const char *startup_command = NULL;
    static const struct option options[] = {
        {"startup", required_argument, NULL, 's'},
        {"version", no_argument, NULL, 'v'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    int option;
    while ((option = getopt_long(argc, argv, "s:vh", options, NULL)) != -1) {
        switch (option) {
        case 's':
            startup_command = optarg;
            break;
        case 'v':
            puts("techCompositor 0.1.0");
            return 0;
        case 'h':
        default:
            print_help(argv[0]);
            return option == 'h' ? 0 : 1;
        }
    }

    const bool vmwgfx_detected = access("/sys/module/vmwgfx", F_OK) == 0;
    if (vmwgfx_detected) {
        const char *renderer = getenv("WLR_RENDERER");
        if (!renderer || !*renderer) {
            setenv("WLR_RENDERER", "pixman", 1);
        }
        const char *hardware_cursors = getenv("WLR_NO_HARDWARE_CURSORS");
        if (!hardware_cursors || !*hardware_cursors) {
            setenv("WLR_NO_HARDWARE_CURSORS", "1", 1);
        }
        const char *no_modifiers = getenv("WLR_DRM_NO_MODIFIERS");
        if (!no_modifiers || !*no_modifiers) {
            setenv("WLR_DRM_NO_MODIFIERS", "1", 1);
        }
    }

    wlr_log_init(WLR_INFO, NULL);
    if (vmwgfx_detected) {
        wlr_log(WLR_INFO, "techCompositor: vmwgfx detected; WLR_RENDERER=%s, WLR_NO_HARDWARE_CURSORS=%s, WLR_DRM_NO_MODIFIERS=%s",
                getenv("WLR_RENDERER"), getenv("WLR_NO_HARDWARE_CURSORS"),
                getenv("WLR_DRM_NO_MODIFIERS"));
    }
    setenv("QT_QPA_PLATFORM", "wayland", 1);
    setenv("XDG_CURRENT_DESKTOP", "tDE", 1);
    setenv("XDG_SESSION_DESKTOP", "tDE", 1);
    setenv("XDG_SESSION_TYPE", "wayland", 1);
    setenv("DESKTOP_SESSION", "techcompositor", 1);
    setenv("TDE_NATIVE_SESSION", "1", 1);
    char compositor_pid[32];
    snprintf(compositor_pid, sizeof(compositor_pid), "%ld", (long)getpid());
    setenv("TDE_COMPOSITOR_PID", compositor_pid, 1);

    struct tc_server server = {0};
    if (!initialize_server(&server)) {
        wlr_log(WLR_ERROR, "techCompositor: initialization failed");
        destroy_server(&server);
        return 1;
    }

    const char *socket = wl_display_add_socket_auto(server.display);
    if (!socket) {
        wlr_log(WLR_ERROR, "techCompositor: could not create Wayland socket: %s",
                strerror(errno));
        destroy_server(&server);
        return 1;
    }

    if (!wlr_backend_start(server.backend)) {
        wlr_log(WLR_ERROR, "techCompositor: failed to start display backend");
        destroy_server(&server);
        return 1;
    }

    setenv("WAYLAND_DISPLAY", socket, 1);
    wlr_log(WLR_INFO, "techCompositor: running on WAYLAND_DISPLAY=%s", socket);
    wlr_log(WLR_INFO, "  Alt+Enter: terminal   Alt+Space: app launcher");
    wlr_log(WLR_INFO, "  Alt+F1: cycle windows  Alt+F4: close window");
    wlr_log(WLR_INFO, "  Alt+Escape: exit compositor");

    if (startup_command) {
        spawn_command(startup_command);
    }

    wl_display_run(server.display);
    destroy_server(&server);
    return 0;
}
