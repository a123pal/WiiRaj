// copies the 320x240 canvas to the 640x480 framebuffer, doubling every pixel both ways
#include <string.h>

#include "canvas.h"
#include "video.h"

_Static_assert(VIDEO_WIDTH == 2 * CANVAS_WIDTH && VIDEO_HEIGHT == 2 * CANVAS_HEIGHT,
               "canvas must be half the video size");

void canvas_present() {
    // start at vblank so the copy stays ahead of the scanout and the frame doesn't tear
    video_wait_vblank();

    const uint8_t* canvas_pixel = canvas;
    for (int canvas_y = 0; canvas_y < CANVAS_HEIGHT; ++canvas_y) {
        uint8_t* screen_row = &video_fb[(2 * canvas_y) * VIDEO_WIDTH];
        for (int canvas_x = 0; canvas_x < CANVAS_WIDTH; ++canvas_x) {
            screen_row[2 * canvas_x] = *canvas_pixel;
            screen_row[2 * canvas_x + 1] = *canvas_pixel;
            ++canvas_pixel;
        }
        memcpy(screen_row + VIDEO_WIDTH, screen_row, VIDEO_WIDTH); // same row again underneath
    }
}
