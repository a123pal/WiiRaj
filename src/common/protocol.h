#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#define PROTOCOL_SYNC_BYTE   0xA5
#define PROTOCOL_MAX_PAYLOAD 32
#define PROTOCOL_OVERHEAD    5
#define PROTOCOL_MAX_FRAME   (PROTOCOL_MAX_PAYLOAD + PROTOCOL_OVERHEAD)

#define CRC_INIT 0x00

// 'type' byte in frame that selects payload schema
typedef enum {
    MSG_TYPE_STATE = 0x01,
    MSG_TYPE_INIT = 0x02,
    MSG_TYPE_CALIBRATE = 0x81,
    MSG_TYPE_SFX = 0x82,
} msg_type_t;

// decoded frame
typedef struct {
    uint8_t type;
    uint8_t seq;
    uint8_t payload_len;
    uint8_t payload[PROTOCOL_MAX_PAYLOAD];
} protocol_frame_t;

/*
payload schemas
*/

// mask of buttons pressed + tilt (controller -> base)
typedef struct {
    uint8_t buttons;
    uint16_t tilt_x;
    uint16_t tilt_y;
} state_msg_t;
#define STATE_MSG_LEN 5

// signal ready + ensure protocol version matches (controller -> base)
typedef struct {
    uint8_t fw_version;
} init_msg_t;
#define INIT_MSG_LEN 1

// play sound effect (base -> controller)
typedef struct {
    uint8_t sound_id; // id of sound track
} sfx_msg_t;
#define SFX_MSG_LEN 1

// user chooses to recenter controller (base -> controller, no payload)
#define CALIBRATE_MSG_LEN 0

/*
parsing
*/

// which field the next byte belongs to
typedef enum {
    PARSE_SYNC,
    PARSE_TYPE,
    PARSE_SEQ,
    PARSE_LEN,
    PARSE_PAYLOAD,
    PARSE_CRC,
} parse_step_t;

// receiver state carried between bytes
typedef struct {
    parse_step_t step;
    uint8_t crc;            // running crc
    uint8_t index;          // payload bytes received so far
    protocol_frame_t frame; // frame being assembled
} protocol_parser_t;

uint32_t protocol_encode(const protocol_frame_t* frame, uint8_t out[PROTOCOL_MAX_FRAME]);

void protocol_parser_init(protocol_parser_t* parser);
// feed one byte. returns true when a frame is complete
bool protocol_parse_byte(protocol_parser_t* parser, uint8_t byte, protocol_frame_t* out);

void state_pack(const state_msg_t* in, uint8_t* payload);
void state_unpack(const uint8_t* payload, state_msg_t* out);

#endif