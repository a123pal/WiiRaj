// copies the 320x240 canvas to the 640x480 hstx framebuffer, doubling every pixel
#include <string.h>

#include "canvas.h"
#include "video.h"

_Static_assert(VIDEO_WIDTH == 2 * CANVAS_W && VIDEO_HEIGHT == 2 * CANVAS_H,
               "canvas must be half the video size");

void canvas_present() {
    // start at vblank so the copy stays ahead of the scanout and the frame doesn't tear
    video_wait_vblank();
    const uint8_t* src = canvas;
    for (int y = 0; y < CANVAS_H; ++y) {
        uint8_t* row = &video_fb[(2 * y) * VIDEO_WIDTH];
        for (int x = 0; x < CANVAS_W; ++x) {
            row[2 * x] = row[2 * x + 1] = *src++;
        }
        memcpy(row + VIDEO_WIDTH, row, VIDEO_WIDTH); // same row again underneath
    }
}
