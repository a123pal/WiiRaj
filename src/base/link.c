#include "hardware/irq.h"
#include "pico/stdlib.h"

#include "protocol.h"
#include "link.h"

#define RX_RING_SIZE    256
#define LINK_TIMEOUT_US (100 * 1000)

static uint8_t rx_ring[RX_RING_SIZE];
// interrupt writes at head, link_poll reads at tail
static volatile uint rx_ring_head;
static volatile uint rx_ring_tail;

static uart_inst_t* link_uart;
static protocol_parser_t parser;
static input_t input;
static link_stats_t stats;

static uint8_t tx_seq = 0;
static uint8_t last_rx_seq;
static absolute_time_t last_rx_time;

static void rx_ring_push(uint8_t byte) {
    uint next = (rx_ring_head + 1) % RX_RING_SIZE;
    if (next == rx_ring_tail) {
        stats.ring_full++;
        return;
    }
    rx_ring[rx_ring_head] = byte;
    rx_ring_head = next;
}

static bool rx_ring_pop(uint8_t* byte) {
    if (rx_ring_head == rx_ring_tail)
        return false;
    *byte = rx_ring[rx_ring_tail];
    rx_ring_tail = (rx_ring_tail + 1) % RX_RING_SIZE;
    return true;
}

// move rx FIFO data into ring buffer (processed by link_poll())
static void uart_rx_handler() {
    while (uart_is_readable(link_uart)) {
        rx_ring_push(uart_getc(link_uart));
    }
}

// detect controller disconnect
static void check_timeout() {
    if (input.connected &&
        absolute_time_diff_us(last_rx_time, get_absolute_time()) > LINK_TIMEOUT_US) {
        input.connected = false;
        input.held = 0;
        input.tilt_x = 0.0f;
        input.tilt_y = 0.0f;
        stats.timeouts++;
    }
}

static void handle_init(protocol_packet_t* packet) {
    stats.inits++;
    uint8_t version;
    if (!protocol_decode_init(packet, &version)) {
        stats.bad_packets++;
        return;
    }
    if (version != PROTOCOL_VERSION) {
        stats.version_mismatch = true;
    }
    input.connected = false;
    input.held = 0; // reset old state
}

static void handle_state(protocol_packet_t* packet) {
    state_msg_t msg;
    if (!protocol_decode_state(packet, &msg)) {
        stats.bad_packets++;
        return;
    }
    // seq wraps from 255 to 0
    uint8_t expected_seq = (uint8_t)(last_rx_seq + 1);
    uint8_t packets_missed = (uint8_t)(packet->seq - expected_seq);
    if (input.connected) {
        stats.seq_gaps += packets_missed;
    }
    last_rx_seq = packet->seq;

    uint8_t prev_held = input.held;
    input.held = msg.buttons;
    // or: saved over multiple cycles until read and cleared by game
    input.pressed |= msg.buttons & ~prev_held;
    input.released |= ~msg.buttons & prev_held;

    input.tilt_x = msg.tilt_x / FIXED_POINT_SCALE_FACTOR;
    input.tilt_y = msg.tilt_y / FIXED_POINT_SCALE_FACTOR;

    input.connected = true;
    last_rx_time = get_absolute_time();
}

void link_init(uart_inst_t* uart) {
    link_uart = uart;
    protocol_parser_init(&parser);

    irq_set_exclusive_handler(UART_IRQ_NUM(link_uart), uart_rx_handler);
    irq_set_enabled(UART_IRQ_NUM(link_uart), true);
    uart_set_irqs_enabled(link_uart, true, false);
}

void link_poll() {
    uint8_t byte;
    protocol_packet_t packet;

    while (rx_ring_pop(&byte)) {
        if (!protocol_parse_byte(&parser, byte, &packet))
            continue;

        switch (packet.type) {
        case MSG_TYPE_INIT:
            handle_init(&packet);
            break;
        case MSG_TYPE_STATE:
            handle_state(&packet);
            break;
        default:
            stats.bad_packets++;
        }
    }
    check_timeout();
}

input_t link_get_input() {
    input_t copy = input;

    // read only once
    input.pressed = 0;
    input.released = 0;
    return copy;
}

link_stats_t link_get_stats() {
    stats.crc_errors = parser.crc_errors;
    return stats;
}

void link_send_calibrate() {
    uint8_t packet[PROTOCOL_MAX_PACKET];
    uint32_t len = protocol_encode_calibrate(tx_seq++, packet);
    uart_write_blocking(link_uart, packet, len);
}

void link_send_sfx(uint8_t sound_id) {
    uint8_t packet[PROTOCOL_MAX_PACKET];
    uint32_t len = protocol_encode_sfx(tx_seq++, sound_id, packet);
    uart_write_blocking(link_uart, packet, len);
}