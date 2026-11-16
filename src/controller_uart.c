#include "controller_uart.h"
#include "pico/stdlib.h"
#include "hardware/uart.h"

#define UART_PORT uart1
#define UART_TX_PIN 36
#define UART_RX_PIN 37
#define UART_BAUD 115200

#define HEADER_1 0xAA
#define HEADER_2 0x55
#define PACKET_SIZE 11

static uint8_t sequence = 0;

static uint8_t rx_buffer[PACKET_SIZE];
static uint8_t rx_index = 0;

static uint8_t calculate_checksum(
    const uint8_t *data,
    uint8_t length
) {
    uint8_t checksum = 0;

    for (uint8_t i = 0; i < length; i++) {
        checksum ^= data[i];
    }

    return checksum;
}

void controller_uart_init(void) {
    uart_init(UART_PORT, UART_BAUD);

    gpio_set_function(
        UART_TX_PIN, GPIO_FUNC_UART
    );

    gpio_set_function(
        UART_RX_PIN, GPIO_FUNC_UART
    );

    uart_set_format(
        UART_PORT, 8, 1, UART_PARITY_NONE
    );

    uart_set_hw_flow(
        UART_PORT, false, false
    );

    uart_set_fifo_enabled(UART_PORT, true);

    sequence = 0;
    rx_index = 0;

    gpio_pull_up(UART_RX_PIN);
}

void controller_uart_send(
    uint8_t direction,
    float x,
    float y,
    float z
) {
    // Convert acceleration from g to milli-g
    int16_t x_mg = (int16_t)(x * 1000.0f);
    int16_t y_mg = (int16_t)(y * 1000.0f);
    int16_t z_mg = (int16_t)(z * 1000.0f);

    uint8_t packet[PACKET_SIZE];

    packet[0] = HEADER_1;
    packet[1] = HEADER_2;

    packet[2] = sequence++;
    packet[3] = direction;

    packet[4] = (uint8_t)x_mg;
    packet[5] = (uint8_t)((uint16_t)x_mg >> 8);

    packet[6] = (uint8_t)y_mg;
    packet[7] = (uint8_t)((uint16_t)y_mg >> 8);

    packet[8] = (uint8_t)z_mg;
    packet[9] = (uint8_t)((uint16_t)z_mg >> 8);

    packet[10] = calculate_checksum(
        &packet[2], 8
    );

    uart_write_blocking(
        UART_PORT, packet, PACKET_SIZE
    );
}

bool controller_uart_receive(
    controller_packet_t *packet
) {
    while (uart_is_readable(UART_PORT)) {
        uint8_t byte = uart_getc(UART_PORT);

        // Find the first header byte
        if (rx_index == 0) {
            if (byte == HEADER_1) {
                rx_buffer[rx_index++] = byte;
            }

            continue;
        }

        // Find the second header byte
        if (rx_index == 1) {
            if (byte == HEADER_2) {
                rx_buffer[rx_index++] = byte;
            } else if (byte != HEADER_1) {
                rx_index = 0;
            }

            continue;
        }

        rx_buffer[rx_index++] = byte;

        if (rx_index == PACKET_SIZE) {
            rx_index = 0;

            uint8_t expected_checksum =
                calculate_checksum(
                    &rx_buffer[2], 8
                );

            if (expected_checksum != rx_buffer[10]) {
                continue;
            }

            if (rx_buffer[3] > 4) {
                continue;
            }

            packet->sequence = rx_buffer[2];
            packet->direction = rx_buffer[3];

            packet->x = (int16_t)(
                (uint16_t)rx_buffer[4] |
                ((uint16_t)rx_buffer[5] << 8)
            );

            packet->y = (int16_t)(
                (uint16_t)rx_buffer[6] |
                ((uint16_t)rx_buffer[7] << 8)
            );

            packet->z = (int16_t)(
                (uint16_t)rx_buffer[8] |
                ((uint16_t)rx_buffer[9] << 8)
            );

            return true;
        }
    }

    return false;
}