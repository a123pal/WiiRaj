#ifndef CONTROLLER_UART_H
#define CONTROLLER_UART_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t sequence;
    uint8_t direction;

    int16_t x;
    int16_t y;
    int16_t z;
} controller_packet_t;

void controller_uart_init(void);

void controller_uart_send(
    uint8_t direction,
    float x,
    float y,
    float z
);

bool controller_uart_receive(
    controller_packet_t *packet
);

#endif