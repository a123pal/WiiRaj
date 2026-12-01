#ifndef SD_H
#define SD_H

#include "hardware/spi.h"
#include "fatfs/ff.h"

void sd_init(spi_inst_t* spi, uint cs_pin, uint mosi_pin);

FRESULT sd_mount();

// whole-file helpers; use 8.3 names, e.g. "SCORES.BIN"
// reads up to max_len bytes; returns bytes read, or -1 on error
int sd_read_file(const char* path, void* buf, size_t max_len);
// creates or overwrites the file; returns true if all bytes were written
bool sd_write_file(const char* path, const void* buf, size_t len);

#endif
