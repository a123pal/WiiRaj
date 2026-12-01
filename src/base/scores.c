#include "scores.h"

#include <string.h>

static uint8_t crc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

void scores_pack(const uint32_t scores[SCORE_GAMES], uint8_t out[SCORE_FILE_LEN]) {
    memcpy(out, "WRS1", 4);
    for (int i = 0; i < SCORE_GAMES; ++i) {
        for (int b = 0; b < 4; ++b) {
            out[4 + 4 * i + b] = (uint8_t)(scores[i] >> (8 * b));
        }
    }
    out[SCORE_FILE_LEN - 1] = crc8(out, SCORE_FILE_LEN - 1);
}

bool scores_unpack(const uint8_t* data, size_t len, uint32_t scores[SCORE_GAMES]) {
    if (len != SCORE_FILE_LEN || memcmp(data, "WRS1", 4) != 0 ||
        crc8(data, SCORE_FILE_LEN - 1) != data[SCORE_FILE_LEN - 1]) {
        return false;
    }
    for (int i = 0; i < SCORE_GAMES; ++i) {
        scores[i] = 0;
        for (int b = 0; b < 4; ++b) {
            scores[i] |= (uint32_t)data[4 + 4 * i + b] << (8 * b);
        }
    }
    return true;
}
