#ifndef SCORES_H
#define SCORES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// high-score file: "WRS1", one little-endian uint32 per game, then a CRC-8 of everything before it.
// the CRC lets a half-written or corrupted file be detected and ignored
#define SCORE_GAMES    4
#define SCORE_FILE_LEN (4 + 4 * SCORE_GAMES + 1)

void scores_pack(const uint32_t scores[SCORE_GAMES], uint8_t file[SCORE_FILE_LEN]);
// false (scores untouched) if the file is the wrong size, type or fails its CRC
bool scores_unpack(const uint8_t* file, size_t file_length, uint32_t scores[SCORE_GAMES]);

#endif
