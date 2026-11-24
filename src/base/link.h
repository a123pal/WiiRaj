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
    uint32_t crc_errors;
    uint32_t bad_packets;
    uint32_t seq_gaps;
    uint32_t timeouts;
} link_stats_t;

// uart and pins must already be initialized
void link_init(uart_inst_t* uart);
// process received data from ring buffer
void link_poll();
input_t link_get_input();
link_stats_t link_get_stats();
void link_send_calibrate();
void link_send_sfx(uint8_t sound_id);

#endif