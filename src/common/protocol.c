#include "protocol.h"

// crc-8 checksum, init 0x00
#define CRC8_POLY 0x07
static uint8_t crc8_update(uint8_t crc, uint8_t byte) {
    crc ^= byte;
    for (int i = 0; i < 8; i++) {
        if (crc & 0x80) {
            crc = (crc << 1) ^ CRC8_POLY;
        }
        else {
            crc <<= 1;
        }
    }
    return crc;
}

static void put_i16(int16_t in, uint8_t* out) {
    out[0] = (uint8_t)(in & 0xFF);
    out[1] = (uint8_t)(in >> 8);
}
static int16_t get_i16(const uint8_t* in) {
    int16_t out = (uint16_t)in[0];
    out = out | (uint16_t)in[1] << 8;
    return out;
}

uint32_t protocol_encode(const protocol_frame_t* frame, uint8_t out[PROTOCOL_MAX_FRAME]) {
    // encode data
    uint32_t frame_len = frame->payload_len + PROTOCOL_OVERHEAD;
    out[0] = PROTOCOL_SYNC_BYTE;
    out[1] = frame->type;
    out[2] = frame->seq;
    out[3] = frame->payload_len;
    for (int i = 0; i < frame->payload_len; i++) {
        out[i + 4] = frame->payload[i];
    }

    // compute crc-8 checksum
    uint8_t crc = CRC_INIT;
    for (int i = 1; i < (frame_len - 1); i++) {
        crc = crc8_update(crc, out[i]);
    }
    out[frame_len - 1] = crc;

    return frame_len;
}

void protocol_parser_init(protocol_parser_t* parser) {
    parser->step = PARSE_SYNC;
}

bool protocol_parse_byte(protocol_parser_t* parser, uint8_t byte, protocol_frame_t* out) {
    switch (parser->step) {
    case PARSE_SYNC:
        if (byte == PROTOCOL_SYNC_BYTE) {
            parser->crc = CRC_INIT;
            parser->step = PARSE_TYPE;
        }
        return false;

    case PARSE_TYPE:
        parser->frame.type = byte;
        parser->crc = crc8_update(parser->crc, byte);
        parser->step = PARSE_SEQ;
        return false;

    case PARSE_SEQ:
        parser->frame.seq = byte;
        parser->crc = crc8_update(parser->crc, byte);
        parser->step = PARSE_LEN;
        return false;

    case PARSE_LEN:
        // invalid frame, skip (could be start of next frame)
        if (byte > PROTOCOL_MAX_PAYLOAD) {
            parser->step = PARSE_SYNC;
            return protocol_parse_byte(parser, byte, out);
        }
        parser->frame.payload_len = byte;
        parser->crc = crc8_update(parser->crc, byte);
        parser->index = 0;
        parser->step = (byte == 0) ? PARSE_CRC : PARSE_PAYLOAD;
        return false;

    case PARSE_PAYLOAD:
        parser->frame.payload[parser->index++] = byte;
        parser->crc = crc8_update(parser->crc, byte);
        if (parser->index == parser->frame.payload_len) {
            parser->step = PARSE_CRC;
        }
        return false;

    case PARSE_CRC:
        parser->step = PARSE_SYNC;
        if (parser->crc == byte) {
            *out = parser->frame;
            return true;
        }
        // invalid frame
        return protocol_parse_byte(parser, byte, out);
    }
    return false;
}

void state_pack(const state_msg_t* in, uint8_t* payload) {
    payload[0] = in->buttons;
    put_i16(in->tilt_x, &payload[1]);
    put_i16(in->tilt_y, &payload[3]);
}

void state_unpack(const uint8_t* payload, state_msg_t* out) {
    out->buttons = payload[0];
    out->tilt_x = get_i16(&payload[1]);
    out->tilt_y = get_i16(&payload[3]);
}