#ifndef LINK_H
#define LINK_H

#include "hardware/uart.h"
#include "tilt.h"

typedef struct {
    uint32_t calibrates;
    uint32_t sfx;
    uint8_t last_sfx_id;
    uint32_t crc_errors;
    uint32_t bad_packets;
} link_stats_t;

// uart and pins must already be initialized
void link_init(uart_inst_t* uart);
void link_send_state(const tilt_input_t* tilt, uint8_t buttons);
// parse bytes waiting in the rx fifo
void link_poll();
// true once per CALIBRATE received then cleared
bool link_take_calibrate();
link_stats_t link_get_stats();

#endif