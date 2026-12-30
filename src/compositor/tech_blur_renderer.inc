/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * techBlur's wlroots 0.19 renderer integration.
 *
 * Capture uses the public scene-output state builder and texture readback
 * interfaces. The blurred result is a normal shared-memory scene buffer,
 * so the compositor's normal render-pass path handles final composition.
 */

struct tc_blur_buffer {
    struct wlr_buffer base;
    int fd;
    void *pixels;
    size_t stride;
    size_t size;
};

static bool tc_blur_buffer_get_shm(struct wlr_buffer *base,
                                   struct wlr_shm_attributes *attributes)
{
    struct tc_blur_buffer *buffer =
        wl_container_of(base, buffer, base);
    *attributes = (struct wlr_shm_attributes) {
        .fd = buffer->fd,
        .format = DRM_FORMAT_ARGB8888,
        .width = base->width,
        .height = base->height,
        .stride = (int)buffer->stride,
        .offset = 0,
    };
    return true;
}

static bool tc_blur_buffer_begin_access(struct wlr_buffer *base,
                                        uint32_t flags, void **data,
                                        uint32_t *format, size_t *stride)
{
    struct tc_blur_buffer *buffer =
        wl_container_of(base, buffer, base);
    (void)flags;
    *data = buffer->pixels;
    *format = DRM_FORMAT_ARGB8888;
    *stride = buffer->stride;
    return true;
}

static void tc_blur_buffer_end_access(struct wlr_buffer *base)
{
    (void)base;
}

static void tc_blur_buffer_destroy(struct wlr_buffer *base)
{
    struct tc_blur_buffer *buffer =
        wl_container_of(base, buffer, base);
    wlr_buffer_finish(base);
    if (buffer->pixels && buffer->pixels != MAP_FAILED) {
        munmap(buffer->pixels, buffer->size);
    }
    if (buffer->fd >= 0) {
        close(buffer->fd);
    }
    free(buffer);
}

static const struct wlr_buffer_impl tc_blur_buffer_impl = {
    .destroy = tc_blur_buffer_destroy,
    .get_shm = tc_blur_buffer_get_shm,
    .begin_data_ptr_access = tc_blur_buffer_begin_access,
    .end_data_ptr_access = tc_blur_buffer_end_access,
};

static struct tc_blur_buffer *tc_blur_buffer_create(
    int width, int height, const uint8_t *pixels)
{
    if (width <= 0 || height <= 0 || (size_t)width > SIZE_MAX / 4) {
        return NULL;
    }

    const size_t stride = (size_t)width * 4;
    if ((size_t)height > SIZE_MAX / stride || stride > INT32_MAX) {
        return NULL;
    }
    const size_t size = stride * (size_t)height;

    struct tc_blur_buffer *buffer = calloc(1, sizeof(*buffer));
    if (!buffer) {
        return NULL;
    }
    buffer->fd = -1;
    buffer->stride = stride;
    buffer->size = size;

    char path[] = "/tmp/tde-techblur-XXXXXX";
    buffer->fd = mkstemp(path);
    if (buffer->fd < 0) {
        free(buffer);
        return NULL;
    }
    (void)unlink(path);
    (void)fcntl(buffer->fd, F_SETFD, FD_CLOEXEC);
    if (ftruncate(buffer->fd, (off_t)size) < 0) {
        close(buffer->fd);
        free(buffer);
        return NULL;
    }

    buffer->pixels = mmap(NULL, size, PROT_READ | PROT_WRITE,
                          MAP_SHARED, buffer->fd, 0);
    if (buffer->pixels == MAP_FAILED) {
        close(buffer->fd);
        free(buffer);
        return NULL;
    }
    memcpy(buffer->pixels, pixels, size);
    wlr_buffer_init(&buffer->base, &tc_blur_buffer_impl, width, height);
    return buffer;
}

static bool blur_surface_scene_node(struct tc_server *server,
                                    struct wlr_surface *surface,
                                    struct tc_output *output,
                                    struct wlr_scene_node **node_out)
{
    struct tc_layer *layer;
    wl_list_for_each(layer, &server->layers, link) {
        if (layer->mapped && layer->output == output &&
            layer->surface->surface == surface) {
            *node_out = &layer->scene->tree->node;
            return true;
        }
    }

    return false;
}

/* Read the shared QSettings INI preference at a low rate so tSettings
 * can disable every compositor blur surface without restarting the session. */
static bool blur_global_preference_enabled(void)
{
    static bool cached_enabled = true;
    static time_t last_check = 0;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (last_check != 0 && now.tv_sec - last_check < 1) {
        return cached_enabled;
    }
    last_check = now.tv_sec;

    const char *config_home = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    char path[PATH_MAX];
    if (config_home && config_home[0]) {
        snprintf(path, sizeof(path), "%s/tDE/Moonlight.conf", config_home);
    } else if (home && home[0]) {
        snprintf(path, sizeof(path), "%s/.config/tDE/Moonlight.conf", home);
    } else {
        return cached_enabled;
    }

    FILE *file = fopen(path, "r");
    if (!file) {
        return cached_enabled; /* Existing installs default to blur enabled. */
    }

    bool in_appearance = false;
    char line[256];
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == '[') {
            in_appearance = strncmp(line, "[appearance]", 12) == 0;
            continue;
        }
        if (!in_appearance || strncmp(line, "blurEnabled=", 12) != 0) {
            continue;
        }
        const char *value = line + 12;
        cached_enabled = strncmp(value, "true", 4) == 0 ||
                         strncmp(value, "1", 1) == 0 ||
                         strncmp(value, "yes", 3) == 0;
        break;
    }
    fclose(file);
    return cached_enabled;
}

static bool output_has_blur(struct tc_output *output)
{
    if (!blur_global_preference_enabled()) {\n        return false;\n    }\n    struct tc_blur_surface *effect;
    wl_list_for_each(effect, &output->server->blur_surfaces, link) {
        struct wlr_scene_node *node = NULL;
        if (effect->surface &&
            pixman_region32_not_empty(&effect->current_region) &&
            blur_surface_scene_node(output->server, effect->surface,
                                    output, &node)) {
            return true;
        }
    }
    return false;
}

/* Read the built underlay state back through wlroots' texture API. */
static bool blur_readback(struct tc_server *server, struct wlr_buffer *buffer,
                          uint8_t **pixels_out, size_t *stride_out,
                          int *width_out, int *height_out)
{
    struct wlr_texture *texture =
        wlr_texture_from_buffer(server->renderer, buffer);
    if (!texture) {
        return false;
    }

    const int width = (int)texture->width;
    const int height = (int)texture->height;
    if (width <= 0 || height <= 0 || (size_t)width > SIZE_MAX / 4 ||
        (size_t)width * 4 > UINT32_MAX ||
        (size_t)height > SIZE_MAX / ((size_t)width * 4)) {
        wlr_texture_destroy(texture);
        return false;
    }

    const size_t stride = (size_t)width * 4;
    const uint32_t preferred = wlr_texture_preferred_read_format(texture);
    const uint32_t formats[] = {
        preferred,
        DRM_FORMAT_ARGB8888,
        DRM_FORMAT_XRGB8888,
        DRM_FORMAT_ABGR8888,
        DRM_FORMAT_XBGR8888,
    };

    uint8_t *pixels = NULL;
    uint32_t selected = DRM_FORMAT_INVALID;
    for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); ++i) {
        const uint32_t format = formats[i];
        if (format == DRM_FORMAT_INVALID) {
            continue;
        }
        bool duplicate = false;
        for (size_t j = 0; j < i; ++j) {
            if (formats[j] == format) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            continue;
        }

        pixels = malloc((size_t)height * stride);
        if (!pixels) {
            break;
        }
        const struct wlr_texture_read_pixels_options options = {
            .data = pixels,
            .format = format,
            .stride = (uint32_t)stride,
            .dst_x = 0,
            .dst_y = 0,
            .src_box = { .x = 0, .y = 0, .width = width, .height = height },
        };
        if (wlr_texture_read_pixels(texture, &options)) {
            selected = format;
            break;
        }
        free(pixels);
        pixels = NULL;
    }
    wlr_texture_destroy(texture);

    if (!pixels || selected == DRM_FORMAT_INVALID) {
        free(pixels);
        return false;
    }

    /* Normalize to little-endian ARGB8888 bytes (B, G, R, A). */
    const bool swap_red_blue =
        selected == DRM_FORMAT_ABGR8888 ||
        selected == DRM_FORMAT_XBGR8888;
    const bool has_alpha =
        selected == DRM_FORMAT_ARGB8888 ||
        selected == DRM_FORMAT_ABGR8888;
    for (int y = 0; y < height; ++y) {
        uint8_t *row = pixels + (size_t)y * stride;
        for (int x = 0; x < width; ++x) {
            uint8_t *pixel = row + (size_t)x * 4;
            if (swap_red_blue) {
                const uint8_t red = pixel[0];
                pixel[0] = pixel[2];
                pixel[2] = red;
            }
            if (!has_alpha) {
                pixel[3] = 255;
            }
        }
    }

    *pixels_out = pixels;
    *stride_out = stride;
    *width_out = width;
    *height_out = height;
    return true;
}

/* Downsample 4x and apply a separable box blur. */
static uint8_t *blur_pixels(const uint8_t *source,
                            int source_width, int source_height,
                            size_t source_stride,
                            int *width_out, int *height_out,
                            size_t *stride_out)
{
    const int factor = 4;
    const int width = (source_width + factor - 1) / factor;
    const int height = (source_height + factor - 1) / factor;
    const size_t stride = (size_t)width * 4;
    uint8_t *small = calloc((size_t)height, stride);
    uint8_t *horizontal = calloc((size_t)height, stride);
    uint8_t *result = calloc((size_t)height, stride);
    if (!small || !horizontal || !result) {
        free(small);
        free(horizontal);
        free(result);
        return NULL;
    }

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned sums[3] = {0, 0, 0};
            unsigned samples = 0;
            for (int oy = 0; oy < factor; ++oy) {
                const int sy = y * factor + oy;
                if (sy >= source_height) {
                    continue;
                }
                for (int ox = 0; ox < factor; ++ox) {
                    const int sx = x * factor + ox;
                    if (sx >= source_width) {
                        continue;
                    }
                    const uint8_t *pixel =
                        source + (size_t)sy * source_stride + (size_t)sx * 4;
                    for (int channel = 0; channel < 3; ++channel) {
                        sums[channel] += pixel[channel];
                    }
                    ++samples;
                }
            }
            uint8_t *pixel = small + (size_t)y * stride + (size_t)x * 4;
            for (int channel = 0; channel < 3; ++channel) {
                pixel[channel] = (uint8_t)(sums[channel] / samples);
            }
            pixel[3] = 255;
        }
    }

    /* Radius 4 at 4x downsample was excessively broad; keep the underlay clearer. */
    const int radius = 2;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t *out = horizontal + (size_t)y * stride + (size_t)x * 4;
            unsigned sums[3] = {0, 0, 0};
            int samples = 0;
            for (int dx = -radius; dx <= radius; ++dx) {
                const int sx = x + dx;
                if (sx < 0 || sx >= width) {
                    continue;
                }
                const uint8_t *in = small + (size_t)y * stride + (size_t)sx * 4;
                for (int channel = 0; channel < 3; ++channel) {
                    sums[channel] += in[channel];
                }
                ++samples;
            }
            for (int channel = 0; channel < 3; ++channel) {
                out[channel] = (uint8_t)(sums[channel] / samples);
            }
            out[3] = 255;
        }
    }

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t *out = result + (size_t)y * stride + (size_t)x * 4;
            unsigned sums[3] = {0, 0, 0};
            int samples = 0;
            for (int dy = -radius; dy <= radius; ++dy) {
                const int sy = y + dy;
                if (sy < 0 || sy >= height) {
                    continue;
                }
                const uint8_t *in = horizontal + (size_t)sy * stride + (size_t)x * 4;
                for (int channel = 0; channel < 3; ++channel) {
                    sums[channel] += in[channel];
                }
                ++samples;
            }
            for (int channel = 0; channel < 3; ++channel) {
                out[channel] = (uint8_t)(sums[channel] / samples);
            }
            out[3] = 255;
        }
    }

    free(small);
    free(horizontal);
    *width_out = width;
    *height_out = height;
    *stride_out = stride;
    return result;
}

static bool blur_make_mask(struct tc_output *output,
                           struct wlr_scene_output *scene_output,
                           int source_width, int source_height,
                           pixman_region32_t *source_mask)
{
    int logical_width = 0;
    int logical_height = 0;
    wlr_output_effective_resolution(output->wlr,
                                    &logical_width, &logical_height);
    if (logical_width <= 0 || logical_height <= 0) {
        return false;
    }

    const float scale_x = (float)source_width / (float)logical_width;
    const float scale_y = (float)source_height / (float)logical_height;
    const enum wl_output_transform transform =
        wlr_output_transform_invert(output->wlr->transform);

    pixman_region32_t combined;
    pixman_region32_init(&combined);

    struct tc_blur_surface *effect;
    wl_list_for_each(effect, &output->server->blur_surfaces, link) {
        if (!effect->surface ||
            !pixman_region32_not_empty(&effect->current_region)) {
            continue;
        }

        struct wlr_scene_node *node = NULL;
        if (!blur_surface_scene_node(output->server, effect->surface,
                                     output, &node)) {
            continue;
        }

        int node_x = 0;
        int node_y = 0;
        if (!wlr_scene_node_coords(node, &node_x, &node_y)) {
            continue;
        }

        pixman_region32_t local;
        pixman_region32_t scaled;
        pixman_region32_t transformed;
        pixman_region32_init(&local);
        pixman_region32_init(&scaled);
        pixman_region32_init(&transformed);

        pixman_region32_copy(&local, &effect->current_region);
        pixman_region32_intersect_rect(
            &local, &local, 0, 0,
            effect->surface->current.width,
            effect->surface->current.height);
        pixman_region32_translate(&local,
            node_x - scene_output->x, node_y - scene_output->y);
        pixman_region32_intersect_rect(
            &local, &local, 0, 0, logical_width, logical_height);

        wlr_region_scale_xy(&scaled, &local, scale_x, scale_y);
        wlr_region_transform(&transformed, &scaled, transform,
                             source_width, source_height);
        pixman_region32_union(&combined, &combined, &transformed);

        pixman_region32_fini(&transformed);
        pixman_region32_fini(&scaled);
        pixman_region32_fini(&local);
    }

    pixman_region32_intersect_rect(
        &combined, &combined, 0, 0, source_width, source_height);
    pixman_region32_copy(source_mask, &combined);
    const bool has_mask = pixman_region32_not_empty(source_mask);
    pixman_region32_fini(&combined);
    return has_mask;
}

static bool blur_ignores_input(struct wlr_scene_buffer *buffer, double *sx, double *sy)
{
    (void)buffer;
    (void)sx;
    (void)sy;
    return false;
}

static bool blur_capture_underlay(struct tc_output *output,
                                  struct wlr_scene_output *scene_output)
{
    struct tc_server *server = output->server;
    struct wlr_output_state state;
    wlr_output_state_init(&state);

    const bool old_top = server->top_layer->node.enabled;
    const bool old_overlay = server->overlay_layer->node.enabled;
    const bool old_blur = server->blur_layer->node.enabled;
    server->top_layer->node.enabled = false;
    server->overlay_layer->node.enabled = false;
    server->blur_layer->node.enabled = false;

    const bool built = wlr_scene_output_build_state(scene_output, &state, NULL);
    uint8_t *capture = NULL;
    size_t capture_stride = 0;
    int capture_width = 0;
    int capture_height = 0;
    const bool read = built && state.buffer &&
        blur_readback(server, state.buffer,
                      &capture, &capture_stride,
                      &capture_width, &capture_height);

    server->top_layer->node.enabled = old_top;
    server->overlay_layer->node.enabled = old_overlay;
    server->blur_layer->node.enabled = old_blur;
    wlr_output_state_finish(&state);

    if (!read || !capture) {
        free(capture);
        if (!output->blur_readback_warned) {
            output->blur_readback_warned = true;
            wlr_log(WLR_ERROR,
                    "techCompositor: techBlur could not read the underlay on %s",
                    output->wlr->name);
        }
        return false;
    }

    int small_width = 0;
    int small_height = 0;
    size_t small_stride = 0;
    uint8_t *blurred = blur_pixels(
        capture, capture_width, capture_height, capture_stride,
        &small_width, &small_height, &small_stride);
    free(capture);
    if (!blurred) {
        return false;
    }

    /*
     * Keep the mask at capture resolution until the very last step. The
     * blur texture is downsampled 4x, so a binary low-resolution mask makes
     * rounded corners jagged and lets bilinear texture filtering reveal
     * square-looking fringes. Compute 4x4 coverage per blur texel instead,
     * then premultiply RGB by that coverage for correct Wayland blending.
     * PanelBlur already submits rounded scanline regions for every tracked
     * pill, so this preserves the exact union of dock/topbar/popup shapes.
     */
    pixman_region32_t mask;
    pixman_region32_init(&mask);
    if (!blur_make_mask(output, scene_output,
            capture_width, capture_height, &mask)) {
        pixman_region32_fini(&mask);
        free(blurred);
        return false;
    }

    const int mask_samples = 4;
    for (int y = 0; y < small_height; ++y) {
        for (int x = 0; x < small_width; ++x) {
            uint8_t *pixel = blurred + (size_t)y * small_stride + (size_t)x * 4;
            unsigned covered = 0;
            for (int sy = 0; sy < mask_samples; ++sy) {
                for (int sx = 0; sx < mask_samples; ++sx) {
                    const int source_x = x * mask_samples + sx;
                    const int source_y = y * mask_samples + sy;
                    if (source_x < capture_width && source_y < capture_height &&
                        pixman_region32_contains_point(&mask, source_x,
                                                       source_y, NULL)) {
                        ++covered;
                    }
                }
            }
            const uint8_t alpha = (uint8_t)(
                (covered * 255u + (mask_samples * mask_samples / 2u)) /
                (mask_samples * mask_samples));
            for (int channel = 0; channel < 3; ++channel) {
                pixel[channel] = (uint8_t)(
                    ((unsigned)pixel[channel] * alpha + 127u) / 255u);
            }
            pixel[3] = alpha;
        }
    }
    pixman_region32_fini(&mask);

    struct tc_blur_buffer *buffer =
        tc_blur_buffer_create(small_width, small_height, blurred);
    free(blurred);
    if (!buffer) {
        return false;
    }

    if (!output->blur_scene_buffer) {
        output->blur_scene_buffer =
            wlr_scene_buffer_create(server->blur_layer, &buffer->base);
        if (!output->blur_scene_buffer) {
            wlr_buffer_drop(&buffer->base);
            return false;
        }
        wlr_scene_buffer_set_filter_mode(output->blur_scene_buffer,
                                         WLR_SCALE_FILTER_BILINEAR);
        /* This picture sits above the windows. Without this it takes every
         * click and no application ever receives pointer input. */
        output->blur_scene_buffer->point_accepts_input = blur_ignores_input;
    } else {
        wlr_scene_buffer_set_buffer(output->blur_scene_buffer, &buffer->base);
    }
    wlr_buffer_drop(&buffer->base);

    int logical_width = 0;
    int logical_height = 0;
    wlr_output_effective_resolution(output->wlr,
                                    &logical_width, &logical_height);
    wlr_scene_buffer_set_dest_size(output->blur_scene_buffer,
                                   logical_width, logical_height);
    wlr_scene_node_set_position(&output->blur_scene_buffer->node,
                                scene_output->x, scene_output->y);
    wlr_scene_node_set_enabled(&output->blur_scene_buffer->node, true);

    if (!output->blur_logged) {
        output->blur_logged = true;
        wlr_log(WLR_INFO,
                "techCompositor: techBlur rendered on %s (%dx%d underlay, %dx%d blur buffer)",
                output->wlr->name, capture_width, capture_height,
                small_width, small_height);
    }
    return true;
}
