#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>

// 640x480 DVI output over HSTX, one byte per pixel in RGB332 (rrrgggbb)
#define VIDEO_WIDTH  640
#define VIDEO_HEIGHT 480

// framebuffer scanned out continuously by DMA. the canvas is copied into it (video_out.c)
extern uint8_t video_fb[VIDEO_HEIGHT * VIDEO_WIDTH];

// starts HSTX + DMA, with the scanout interrupt running on core 1
void video_init();
// blocks until the start of the next vertical blanking interval
void video_wait_vblank();

#endif
