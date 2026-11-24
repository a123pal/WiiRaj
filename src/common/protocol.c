#include "protocol.h"

#define CRC8_POLY 0x07
#define CRC_INIT  0x00

// crc-8 checksum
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

static uint32_t protocol_encode(const protocol_packet_t* packet, uint8_t out[PROTOCOL_MAX_PACKET]) {
    if (packet->payload_len > PROTOCOL_MAX_PAYLOAD)
        return 0;

    // encode data
    uint16_t packet_len = packet->payload_len + PROTOCOL_OVERHEAD;
    out[0] = PROTOCOL_SYNC_BYTE;
    out[1] = packet->type;
    out[2] = packet->seq;
    out[3] = packet->payload_len;
    for (uint8_t i = 0; i < packet->payload_len; i++) {
        out[i + 4] = packet->payload[i];
    }

    // compute crc-8 checksum
    uint8_t crc = CRC_INIT;
    for (uint16_t i = 1; i < (packet_len - 1); i++) {
        crc = crc8_update(crc, out[i]);
    }
    out[packet_len - 1] = crc;

    return packet_len;
}

static void state_msg_pack(const state_msg_t* in, uint8_t* payload) {
    payload[0] = in->buttons;
    put_i16(in->tilt_x, &payload[1]);
    put_i16(in->tilt_y, &payload[3]);
}

static void state_msg_unpack(const uint8_t* payload, state_msg_t* out) {
    out->buttons = payload[0];
    out->tilt_x = get_i16(&payload[1]);
    out->tilt_y = get_i16(&payload[3]);
}

uint32_t protocol_encode_state(uint8_t seq, const state_msg_t* msg,
                               uint8_t out[PROTOCOL_MAX_PACKET]) {
    protocol_packet_t packet = {
        .type = MSG_TYPE_STATE,
        .seq = seq,
        .payload_len = STATE_MSG_LEN,
    };
    state_msg_pack(msg, packet.payload);
    return protocol_encode(&packet, out);
}

uint32_t protocol_encode_init(uint8_t seq, uint8_t protocol_version,
                              uint8_t out[PROTOCOL_MAX_PACKET]) {
    protocol_packet_t packet = {
        .type = MSG_TYPE_INIT,
        .seq = seq,
        .payload_len = INIT_MSG_LEN,
        .payload = {protocol_version},
    };
    return protocol_encode(&packet, out);
}

uint32_t protocol_encode_sfx(uint8_t seq, uint8_t sound_id, uint8_t out[PROTOCOL_MAX_PACKET]) {
    protocol_packet_t packet = {
        .type = MSG_TYPE_SFX,
        .seq = seq,
        .payload_len = SFX_MSG_LEN,
        .payload = {sound_id},
    };
    return protocol_encode(&packet, out);
}

uint32_t protocol_encode_calibrate(uint8_t seq, uint8_t out[PROTOCOL_MAX_PACKET]) {
    protocol_packet_t packet = {
        .type = MSG_TYPE_CALIBRATE,
        .seq = seq,
        .payload_len = CALIBRATE_MSG_LEN,
    };
    return protocol_encode(&packet, out);
}

bool protocol_decode_state(const protocol_packet_t* packet, state_msg_t* out) {
    if (packet->type != MSG_TYPE_STATE || packet->payload_len != STATE_MSG_LEN)
        return false;
    state_msg_unpack(packet->payload, out);
    return true;
}

bool protocol_decode_init(const protocol_packet_t* packet, uint8_t* protocol_version) {
    if (packet->type != MSG_TYPE_INIT || packet->payload_len != INIT_MSG_LEN)
        return false;
    *protocol_version = packet->payload[0];
    return true;
}

bool protocol_decode_sfx(const protocol_packet_t* packet, uint8_t* sound_id) {
    if (packet->type != MSG_TYPE_SFX || packet->payload_len != SFX_MSG_LEN)
        return false;
    *sound_id = packet->payload[0];
    return true;
}

bool protocol_decode_calibrate(const protocol_packet_t* packet) {
    if (packet->type != MSG_TYPE_CALIBRATE || packet->payload_len != CALIBRATE_MSG_LEN)
        return false;
    return true;
}

void protocol_parser_init(protocol_parser_t* parser) {
    parser->step = PARSE_SYNC;
    parser->crc_errors = 0;
}

bool protocol_parse_byte(protocol_parser_t* parser, uint8_t byte, protocol_packet_t* out) {
    switch (parser->step) {
    case PARSE_SYNC:
        if (byte == PROTOCOL_SYNC_BYTE) {
            parser->crc = CRC_INIT;
            parser->step = PARSE_TYPE;
        }
        return false;

    case PARSE_TYPE:
        parser->packet.type = byte;
        parser->crc = crc8_update(parser->crc, byte);
        parser->step = PARSE_SEQ;
        return false;

    case PARSE_SEQ:
        parser->packet.seq = byte;
        parser->crc = crc8_update(parser->crc, byte);
        parser->step = PARSE_LEN;
        return false;

    case PARSE_LEN:
        // invalid packet, skip (could be start of next packet)
        if (byte > PROTOCOL_MAX_PAYLOAD) {
            parser->step = PARSE_SYNC;
            return protocol_parse_byte(parser, byte, out);
        }
        parser->packet.payload_len = byte;
        parser->crc = crc8_update(parser->crc, byte);
        parser->index = 0;
        parser->step = (byte == 0) ? PARSE_CRC : PARSE_PAYLOAD;
        return false;

    case PARSE_PAYLOAD:
        parser->packet.payload[parser->index++] = byte;
        parser->crc = crc8_update(parser->crc, byte);
        if (parser->index == parser->packet.payload_len) {
            parser->step = PARSE_CRC;
        }
        return false;

    case PARSE_CRC:
        parser->step = PARSE_SYNC;
        if (parser->crc == byte) {
            *out = parser->packet;
            return true;
        }
        // invalid packet
        parser->crc_errors++;
        return protocol_parse_byte(parser, byte, out);
    }
    return false;
}
