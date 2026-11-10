#ifndef LINK_H
#define LINK_H

#include "hardware/uart.h"
#include "tilt.h"

// uart and pins must already be initialized
void link_init(uart_inst_t* uart);
void link_send_state(const tilt_input_t* tilt, uint8_t buttons);

#endif