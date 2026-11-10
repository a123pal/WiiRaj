#include "protocol.h"
#include "link.h"

static uart_inst_t* link_uart;

static uint8_t tx_seq = 0;

void link_init(uart_inst_t* uart) {
    link_uart = uart;

    uint8_t packet[PROTOCOL_MAX_PACKET];
    uint32_t len = protocol_encode_init(tx_seq++, PROTOCOL_VERSION, packet);
    uart_write_blocking(link_uart, packet, len);
}

void link_send_state(const tilt_input_t* tilt, uint8_t buttons) {
    state_msg_t msg = {
        .buttons = buttons,
        .tilt_x = (int16_t)(tilt->x * FIXED_POINT_SCALE_FACTOR),
        .tilt_y = (int16_t)(tilt->y * FIXED_POINT_SCALE_FACTOR),
    };
    uint8_t packet[PROTOCOL_MAX_PACKET];
    uint32_t len = protocol_encode_state(tx_seq++, &msg, packet);
    uart_write_blocking(link_uart, packet, len);
}