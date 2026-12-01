#ifndef WIIRAJ_CANVAS_H
#define WIIRAJ_CANVAS_H

#include <stdint.h>

// 320x240 off-screen canvas, one RGB332 byte per pixel. everything draws here, then
// canvas_present() copies it to the 640x480 screen with every pixel doubled
#define CANVAS_W 320
#define CANVAS_H 240

#define C_BLACK   0x00
#define C_WHITE   0xff
#define C_RED     0xe0
#define C_GREEN   0x1c
#define C_BLUE    0x03
#define C_YELLOW  0xfc
#define C_CYAN    0x1f
#define C_MAGENTA 0xe3
#define C_ORANGE  0xf0
#define C_GRAY    0x92
#define C_DKGRAY  0x49
#define C_DKGREEN 0x0c
#define C_DKBLUE  0x01

extern uint8_t canvas[CANVAS_W * CANVAS_H];

void canvas_clear(uint8_t color);
void canvas_rect(int x, int y, int w, int h, uint8_t color);  // filled, clipped
void canvas_frame(int x, int y, int w, int h, uint8_t color); // 1 px outline
void canvas_circle(int cx, int cy, int r, uint8_t color);     // filled

// 5x7 font: 0-9 A-Z space - : ! . / < > +   (lower case is drawn as upper case)
int canvas_text(int x, int y, const char* text, int scale, uint8_t color);
int canvas_text_width(const char* text, int scale);
void canvas_text_center(int y, const char* text, int scale, uint8_t color);
void canvas_text_right(int right_x, int y, const char* text, int scale, uint8_t color);
void canvas_number(int x, int y, int value, int scale, uint8_t color);

// waits for vblank, then copies the canvas to the screen (video/video_out.c)
void canvas_present();

#endif
