#ifndef SCREEN_PILOT_PIN_ICON_H
#define SCREEN_PILOT_PIN_ICON_H

#include <stddef.h>
#include <stdint.h>

/*
 * Draws an anti-aliased push pin into a size x size top-down image of
 * 0xAARRGGBB pixels with straight (non-premultiplied) alpha. The needle
 * points to the bottom-left corner.
 */
void dt_pin_icon_render(uint32_t *pixels, int size);

/* Converts straight-alpha pixels to premultiplied alpha in place. */
void dt_pin_icon_premultiply(uint32_t *pixels, size_t count);

/* Pixel the needle tip points at; used as the cursor hotspot. */
void dt_pin_icon_hotspot(int size, int *x, int *y);

#endif
