#ifndef SCORES_H
#define SCORES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// high-score file format: "WRS1", four little-endian uint32 scores, one CRC-8 byte
// the CRC lets a half-written or corrupted file be detected and ignored
#define SCORE_GAMES    4
#define SCORE_FILE_LEN (4 + 4 * SCORE_GAMES + 1)

void scores_pack(const uint32_t scores[SCORE_GAMES], uint8_t out[SCORE_FILE_LEN]);
bool scores_unpack(const uint8_t* data, size_t len, uint32_t scores[SCORE_GAMES]);

#endif
