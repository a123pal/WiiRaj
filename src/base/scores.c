#include "scores.h"

#include <string.h>

#define FILE_TAG        "WRS1"
#define FILE_TAG_LENGTH 4
#define CRC_INDEX       (SCORE_FILE_LEN - 1)

// CRC-8, polynomial 0x07
static uint8_t crc8(const uint8_t* data, size_t length) {
    uint8_t crc = 0;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            bool top_bit_set = crc & 0x80;
            crc = (uint8_t)(crc << 1);
            if (top_bit_set) {
                crc ^= 0x07;
            }
        }
    }
    return crc;
}

static void write_uint32_le(uint8_t* out, uint32_t value) {
    for (int byte = 0; byte < 4; ++byte) {
        out[byte] = (uint8_t)(value >> (8 * byte));
    }
}

static uint32_t read_uint32_le(const uint8_t* in) {
    uint32_t value = 0;
    for (int byte = 0; byte < 4; ++byte) {
        value |= (uint32_t)in[byte] << (8 * byte);
    }
    return value;
}

// where a game's score sits in the file
static size_t score_offset(int game) {
    return FILE_TAG_LENGTH + 4 * (size_t)game;
}

void scores_pack(const uint32_t scores[SCORE_GAMES], uint8_t file[SCORE_FILE_LEN]) {
    memcpy(file, FILE_TAG, FILE_TAG_LENGTH);
    for (int game = 0; game < SCORE_GAMES; ++game) {
        write_uint32_le(&file[score_offset(game)], scores[game]);
    }
    file[CRC_INDEX] = crc8(file, CRC_INDEX);
}

bool scores_unpack(const uint8_t* file, size_t file_length, uint32_t scores[SCORE_GAMES]) {
    bool valid = file_length == SCORE_FILE_LEN && memcmp(file, FILE_TAG, FILE_TAG_LENGTH) == 0 &&
                 crc8(file, CRC_INDEX) == file[CRC_INDEX];
    if (!valid) {
        return false;
    }
    for (int game = 0; game < SCORE_GAMES; ++game) {
        scores[game] = read_uint32_le(&file[score_offset(game)]);
    }
    return true;
}
