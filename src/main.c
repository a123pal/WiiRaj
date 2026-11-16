#include <stdio.h>
#include <stdint.h>

#include "pico/stdlib.h"
#include "adxl345.h"
#include "motion.h"
#include "controller_uart.h"

#define REG_DEVID 0x00
#define SAMPLE_PERIOD_US 10000

static const char *direction_name(
    uint8_t direction
) {
    switch (direction) {
        case MOTION_NEUTRAL:
            return "NEUTRAL";

        case MOTION_LEFT:
            return "LEFT";

        case MOTION_RIGHT:
            return "RIGHT";

        case MOTION_UP:
            return "UP";

        case MOTION_DOWN:
            return "DOWN";

        default:
            return "UNKNOWN";
    }
}

int main(void) {
    stdio_init_all();

    adxl345_init();
    controller_uart_init();

    sleep_ms(2000);

    uint8_t id = 0;

    if (adxl345_read_register(REG_DEVID, &id) != 0 ||
        id != 0xE5) {

        printf("ADXL345 not detected\n");

        while (true) {
            sleep_ms(1000);
        }
    }

    printf("ADXL345 detected: 0x%02X\n", id);

    if (adxl345_configure() != 0) {
        printf("ADXL345 configuration failed\n");

        while (true) {
            sleep_ms(1000);
        }
    }

    printf("Keep controller flat and stationary\n");
    sleep_ms(2000);

    printf("Calibrating...\n");

    if (motion_calibrate() != 0) {
        printf("Calibration failed\n");

        while (true) {
            sleep_ms(1000);
        }
    }

    printf("Calibration complete\n");
    printf("UART loopback test started\n");

    uint32_t packets_sent = 0;
    uint32_t packets_received = 0;
    uint32_t missed_packets = 0;

    int previous_direction = -1;

    uint8_t previous_sequence = 0;
    bool first_packet = true;

    uint64_t next_sample = time_us_64();
    uint64_t last_report = time_us_64();

    while (true) {
        float x, y, z;

        // Read accelerometer and transmit packet
        if (motion_read(&x, &y, &z) == 0) {

            motion_direction_t direction =
                motion_get_direction(x, y);

            controller_uart_send(
                (uint8_t)direction,
                x, y, z
            );

            packets_sent++;

        } else {
            printf("Acceleration read failed\n");
        }

        // Allow time for UART transmission
        sleep_us(1200);

        // Receive loopback packets
        controller_packet_t packet;

        while (controller_uart_receive(&packet)) {
            packets_received++;

            if (!first_packet) {
                uint8_t expected_sequence =
                    (uint8_t)(previous_sequence + 1);

                if (packet.sequence != expected_sequence) {
                    missed_packets += (uint8_t)(
                        packet.sequence - expected_sequence
                    );
                }
            }

            first_packet = false;
            previous_sequence = packet.sequence;

            // Print when direction changes
            if ((int)packet.direction != previous_direction) {
                printf(
                    "RX: %s | X: %.3f Y: %.3f Z: %.3f\n",
                    direction_name(packet.direction),
                    packet.x / 1000.0f,
                    packet.y / 1000.0f,
                    packet.z / 1000.0f
                );

                previous_direction = packet.direction;
            }
        }

        // Print communication statistics every second
        if (time_us_64() - last_report >= 1000000) {
            printf(
                "TX: %lu | RX: %lu | Missed: %lu\n",
                (unsigned long)packets_sent,
                (unsigned long)packets_received,
                (unsigned long)missed_packets
            );

            last_report = time_us_64();
        }

        next_sample += SAMPLE_PERIOD_US;

        int64_t remaining =
            (int64_t)(next_sample - time_us_64());

        if (remaining > 0) {
            sleep_us((uint64_t)remaining);
        } else {
            next_sample = time_us_64();
        }
    }
}