#ifndef SD_H
#define SD_H

#include "hardware/spi.h"
#include "fatfs/ff.h"

void sd_init(spi_inst_t* spi, uint cs_pin, uint mosi_pin);

FRESULT sd_mount();

#endif
