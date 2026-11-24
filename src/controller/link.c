#include "protocol.h"
#include "link.h"

static uart_inst_t* link_uart;
static protocol_parser_t parser;
static link_stats_t stats;
static bool calibrate_pending;

static uint8_t tx_seq = 0;

static void handle_sfx(protocol_packet_t* packet) {
    uint8_t sound_id;
    if (!protocol_decode_sfx(packet, &sound_id)) {
        stats.bad_packets++;
        return;
    }
    stats.sfx++;
    stats.last_sfx_id = sound_id;
}

static void handle_calibrate(protocol_packet_t* packet) {
    if (!protocol_decode_calibrate(packet)) {
        stats.bad_packets++;
        return;
    }
    stats.calibrates++;
    calibrate_pending = true;
}

void link_init(uart_inst_t* uart) {
    link_uart = uart;
    protocol_parser_init(&parser);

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

void link_poll() {
    protocol_packet_t packet;

    while (uart_is_readable(link_uart)) {
        if (!protocol_parse_byte(&parser, uart_getc(link_uart), &packet))
            continue;

        switch (packet.type) {
        case MSG_TYPE_SFX:
            handle_sfx(&packet);
            break;
        case MSG_TYPE_CALIBRATE:
            handle_calibrate(&packet);
            break;
        default:
            stats.bad_packets++;
        }
    }
}

bool link_take_calibrate() {
    bool pending = calibrate_pending;
    calibrate_pending = false;
    return pending;
}

link_stats_t link_get_stats() {
    stats.crc_errors = parser.crc_errors;
    return stats;
}
