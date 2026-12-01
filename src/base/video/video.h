#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>

// 640x480 DVI output over HSTX, one byte per pixel in RGB332 (rrrgggbb)
#define VIDEO_WIDTH  640
#define VIDEO_HEIGHT 480

#define RGB332(r, g, b) ((uint8_t)(((r) & 0xe0) | (((g) & 0xe0) >> 3) | (((b) & 0xc0) >> 6)))

#define COLOR_BLACK  0x00
#define COLOR_WHITE  0xff
#define COLOR_RED    0xe0
#define COLOR_GREEN  0x1c
#define COLOR_BLUE   0x03
#define COLOR_YELLOW 0xfc
#define COLOR_CYAN   0x1f
#define COLOR_GRAY   0x92

// framebuffer scanned out continuously by DMA; draw into it directly
extern uint8_t video_fb[VIDEO_HEIGHT * VIDEO_WIDTH];

// starts HSTX + DMA, with the scanout interrupt running on core 1
void video_init();
// number of frames scanned out since video_init
uint32_t video_frame_count();
// blocks until the start of the next vertical blanking interval
void video_wait_vblank();

void video_clear(uint8_t color);
void video_fill_rect(int x, int y, int w, int h, uint8_t color);

#endif
