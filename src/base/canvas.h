#ifndef CANVAS_H
#define CANVAS_H

#include <stdint.h>

// 320x240 off-screen drawing area, one RGB332 byte (rrrgggbb) per pixel.
// everything draws here, then canvas_present() copies it to the 640x480 screen
#define CANVAS_WIDTH  320
#define CANVAS_HEIGHT 240

#define COLOR_BLACK      0x00
#define COLOR_WHITE      0xff
#define COLOR_GRAY       0x92
#define COLOR_DARK_GRAY  0x49
#define COLOR_RED        0xe0
#define COLOR_ORANGE     0xf0
#define COLOR_YELLOW     0xfc
#define COLOR_GREEN      0x1c
#define COLOR_CYAN       0x1f
#define COLOR_BLUE       0x03
#define COLOR_MAGENTA    0xe3
#define COLOR_DARK_GREEN 0x0c
#define COLOR_DARK_BLUE  0x01

extern uint8_t canvas[CANVAS_WIDTH * CANVAS_HEIGHT];

void canvas_clear(uint8_t color);
// shapes are clipped to the canvas
void canvas_rect(int x, int y, int width, int height, uint8_t color);
void canvas_outline(int x, int y, int width, int height, uint8_t color); // 1 px border
void canvas_circle(int center_x, int center_y, int radius, uint8_t color);

// 5x7 font with 0-9, A-Z, space and - : ! . / < > +  (lower case draws as upper case)
// scale 1 is 6 px per character, scale 2 is 12 px, and so on
void canvas_text(int x, int y, const char* text, int scale, uint8_t color);
void canvas_text_centered(int y, const char* text, int scale, uint8_t color);
void canvas_text_right_aligned(int right_x, int y, const char* text, int scale, uint8_t color);
void canvas_number(int x, int y, int value, int scale, uint8_t color);
int canvas_text_width(const char* text, int scale);

// waits for the next frame, then copies the canvas to the screen (video/video_out.c)
void canvas_present();

#endif
