#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#define PROTOCOL_SYNC_BYTE   0xA5
#define PROTOCOL_MAX_PAYLOAD 32
#define PROTOCOL_OVERHEAD    5
#define PROTOCOL_MAX_PACKET  (PROTOCOL_MAX_PAYLOAD + PROTOCOL_OVERHEAD)

#define FIXED_POINT_SCALE_FACTOR 32767.0f

#define PROTOCOL_VERSION 1

#define BUTTON_A_MASK (1u << 0)
#define BUTTON_B_MASK (1u << 1)

typedef enum {
    MSG_TYPE_STATE = 0x01,
    MSG_TYPE_INIT = 0x02,
    MSG_TYPE_CALIBRATE = 0x81,
    MSG_TYPE_SFX = 0x82,
} msg_type_t;

typedef struct {
    uint8_t type;
    uint8_t seq;
    uint8_t payload_len;
    uint8_t payload[PROTOCOL_MAX_PAYLOAD];
} protocol_packet_t;

typedef struct {
    uint8_t buttons;
    int16_t tilt_x;
    int16_t tilt_y;
} state_msg_t;

#define STATE_MSG_LEN     5
#define INIT_MSG_LEN      1
#define SFX_MSG_LEN       1
#define CALIBRATE_MSG_LEN 0

typedef enum {
    PARSE_SYNC,
    PARSE_TYPE,
    PARSE_SEQ,
    PARSE_LEN,
    PARSE_PAYLOAD,
    PARSE_CRC,
} parse_step_t;

typedef struct {
    parse_step_t step;
    uint8_t crc;
    uint32_t crc_errors;
    uint8_t index;
    protocol_packet_t packet;
} protocol_parser_t;

uint32_t protocol_encode_state(uint8_t seq, const state_msg_t* msg,
                               uint8_t out[PROTOCOL_MAX_PACKET]);

uint32_t protocol_encode_init(uint8_t seq, uint8_t protocol_version,
                              uint8_t out[PROTOCOL_MAX_PACKET]);

uint32_t protocol_encode_sfx(uint8_t seq, uint8_t sound_id, uint8_t out[PROTOCOL_MAX_PACKET]);

uint32_t protocol_encode_calibrate(uint8_t seq, uint8_t out[PROTOCOL_MAX_PACKET]);

bool protocol_decode_state(const protocol_packet_t* packet, state_msg_t* out);

bool protocol_decode_init(const protocol_packet_t* packet, uint8_t* protocol_version);

bool protocol_decode_sfx(const protocol_packet_t* packet, uint8_t* sound_id);

bool protocol_decode_calibrate(const protocol_packet_t* packet);

void protocol_parser_init(protocol_parser_t* parser);

bool protocol_parse_byte(protocol_parser_t* parser, uint8_t byte, protocol_packet_t* out);

#endif