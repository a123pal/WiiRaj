#ifndef LINK_H
#define LINK_H

#include "hardware/uart.h"

typedef struct {
    uint8_t held, pressed, released; // button bitmasks
    float tilt_x, tilt_y;            // -1..1
    bool connected;
} input_t;

typedef struct {
    uint32_t inits;
    bool version_mismatch;
    uint32_t ring_full;
    uint32_t bad_frames;
    uint32_t seq_gaps;
    uint32_t timeouts;
} link_stats_t;

// uart and pins must already be initialized
void link_init(uart_inst_t* uart);
// process received data from ring buffer
void link_poll();

#endif