#include "pin_icon.h"

#include <math.h>

/* Shape in unit coordinates; y grows downwards. */
#define DT_PIN_TIP_X 0.08f
#define DT_PIN_TIP_Y 0.92f
#define DT_PIN_NEEDLE_END_X 0.52f
#define DT_PIN_NEEDLE_END_Y 0.48f
#define DT_PIN_NEEDLE_HALF_WIDTH 0.04f
#define DT_PIN_HEAD_X 0.62f
#define DT_PIN_HEAD_Y 0.38f
#define DT_PIN_HEAD_RADIUS 0.29f
#define DT_PIN_RIM_WIDTH 0.07f
#define DT_PIN_SHINE_X 0.53f
#define DT_PIN_SHINE_Y 0.29f
#define DT_PIN_SHINE_RADIUS 0.08f

#define DT_PIN_OUTLINE_COLOR 0xE6FFFFFFu
#define DT_PIN_NEEDLE_COLOR 0xFF5F6368u
#define DT_PIN_RIM_COLOR 0xFFB71C1Cu
#define DT_PIN_HEAD_COLOR 0xFFE53935u
#define DT_PIN_SHINE_COLOR 0xB3FFFFFFu

typedef struct DtColor {
    float red;
    float green;
    float blue;
    float alpha;
} DtColor;

static float dt_clamp_unit(float value) {
    if (value < 0.0f) {
        return 0.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

/* Coverage of a pixel whose center is edge_distance pixels outside a shape. */
static float dt_coverage(float edge_distance) {
    return dt_clamp_unit(0.5f - edge_distance);
}

static void dt_blend(DtColor *destination, uint32_t argb, float coverage) {
    float source_alpha = (float)((argb >> 24) & 0xFFu) / 255.0f * coverage;
    float remaining;
    float out_alpha;

    if (source_alpha <= 0.0f) {
        return;
    }

    remaining = destination->alpha * (1.0f - source_alpha);
    out_alpha = source_alpha + remaining;
    destination->red = ((float)((argb >> 16) & 0xFFu) / 255.0f * source_alpha +
                        destination->red * remaining) / out_alpha;
    destination->green = ((float)((argb >> 8) & 0xFFu) / 255.0f * source_alpha +
                          destination->green * remaining) / out_alpha;
    destination->blue = ((float)(argb & 0xFFu) / 255.0f * source_alpha +
                         destination->blue * remaining) / out_alpha;
    destination->alpha = out_alpha;
}

static float dt_segment_distance(float px, float py,
                                 float ax, float ay, float bx, float by) {
    float dx = bx - ax;
    float dy = by - ay;
    float length_squared = dx * dx + dy * dy;
    float t = length_squared > 0.0f
                  ? dt_clamp_unit(((px - ax) * dx + (py - ay) * dy) / length_squared)
                  : 0.0f;
    float cx = ax + t * dx - px;
    float cy = ay + t * dy - py;

    return sqrtf(cx * cx + cy * cy);
}

static uint32_t dt_channel(float value) {
    return (uint32_t)(dt_clamp_unit(value) * 255.0f + 0.5f);
}

void dt_pin_icon_render(uint32_t *pixels, int size) {
    float scale = (float)size;
    float needle_half = DT_PIN_NEEDLE_HALF_WIDTH * scale;
    float head_radius = DT_PIN_HEAD_RADIUS * scale;
    float outline = scale >= 24.0f ? 1.5f : 1.0f;
    int x;
    int y;

    if (pixels == NULL || size <= 0) {
        return;
    }
    if (needle_half < 0.75f) {
        needle_half = 0.75f;
    }

    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            float px = (float)x + 0.5f;
            float py = (float)y + 0.5f;
            float needle = dt_segment_distance(
                px, py,
                DT_PIN_TIP_X * scale, DT_PIN_TIP_Y * scale,
                DT_PIN_NEEDLE_END_X * scale, DT_PIN_NEEDLE_END_Y * scale
            ) - needle_half;
            float head = hypotf(px - DT_PIN_HEAD_X * scale,
                                py - DT_PIN_HEAD_Y * scale) - head_radius;
            float shine = hypotf(px - DT_PIN_SHINE_X * scale,
                                 py - DT_PIN_SHINE_Y * scale) -
                          DT_PIN_SHINE_RADIUS * scale;
            DtColor color = {0.0f, 0.0f, 0.0f, 0.0f};
            float outline_distance = needle < head ? needle : head;

            /* A light halo keeps the pin readable on dark backgrounds. */
            dt_blend(&color, DT_PIN_OUTLINE_COLOR, dt_coverage(outline_distance - outline));
            dt_blend(&color, DT_PIN_NEEDLE_COLOR, dt_coverage(needle));
            dt_blend(&color, DT_PIN_RIM_COLOR, dt_coverage(head));
            dt_blend(&color, DT_PIN_HEAD_COLOR,
                     dt_coverage(head + DT_PIN_RIM_WIDTH * scale));
            dt_blend(&color, DT_PIN_SHINE_COLOR, dt_coverage(shine));

            pixels[(size_t)y * (size_t)size + (size_t)x] =
                (dt_channel(color.alpha) << 24) |
                (dt_channel(color.red) << 16) |
                (dt_channel(color.green) << 8) |
                dt_channel(color.blue);
        }
    }
}

void dt_pin_icon_premultiply(uint32_t *pixels, size_t count) {
    size_t index;

    if (pixels == NULL) {
        return;
    }

    for (index = 0; index < count; ++index) {
        uint32_t pixel = pixels[index];
        uint32_t alpha = pixel >> 24;
        uint32_t red = (((pixel >> 16) & 0xFFu) * alpha + 127u) / 255u;
        uint32_t green = (((pixel >> 8) & 0xFFu) * alpha + 127u) / 255u;
        uint32_t blue = ((pixel & 0xFFu) * alpha + 127u) / 255u;

        pixels[index] = (alpha << 24) | (red << 16) | (green << 8) | blue;
    }
}

void dt_pin_icon_hotspot(int size, int *x, int *y) {
    if (x != NULL) {
        *x = (int)(DT_PIN_TIP_X * (float)size);
    }
    if (y != NULL) {
        *y = (int)(DT_PIN_TIP_Y * (float)size);
    }
}
