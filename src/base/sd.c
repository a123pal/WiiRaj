#include "pico/stdlib.h"

#include "sd.h"

// cards must start at 100-400 kHz, 12 MHz is the suggested run speed
#define SD_INIT_BAUD (400 * 1000)
#define SD_FAST_BAUD (12 * 1000 * 1000)

// spi instance diskio.c talks to
extern spi_inst_t* sd;

static uint sd_cs_pin;
static uint sd_mosi_pin;
static FATFS fs;

void sd_init(spi_inst_t* spi, uint cs_pin, uint mosi_pin) {
    sd = spi;
    sd_cs_pin = cs_pin;
    sd_mosi_pin = mosi_pin;
}

FRESULT sd_mount() {
    return f_mount(&fs, "", 1);
}

int sd_read_file(const char* path, void* buf, size_t max_len) {
    FIL file;
    if (f_open(&file, path, FA_READ) != FR_OK) {
        return -1;
    }
    UINT read = 0;
    FRESULT res = f_read(&file, buf, max_len, &read);
    f_close(&file);
    return res == FR_OK ? (int)read : -1;
}

bool sd_write_file(const char* path, const void* buf, size_t len) {
    FIL file;
    if (f_open(&file, path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
        return false;
    }
    UINT written = 0;
    FRESULT res = f_write(&file, buf, len, &written);
    FRESULT close_res = f_close(&file); // flushes to the card
    return res == FR_OK && close_res == FR_OK && written == len;
}

// called by diskio.c:

void disable_sdcard() {
    gpio_put(sd_cs_pin, 1);
    uint8_t ff = 0xFF;
    spi_write_blocking(sd, &ff, 1);

    // hold mosi high while deselected
    gpio_put(sd_mosi_pin, 1);
    gpio_set_dir(sd_mosi_pin, GPIO_OUT);
    gpio_set_function(sd_mosi_pin, GPIO_FUNC_SIO);
}

void enable_sdcard() {
    gpio_set_function(sd_mosi_pin, GPIO_FUNC_SPI);
    gpio_put(sd_cs_pin, 0);
}

void init_sdcard_io() {
    spi_init(sd, SD_INIT_BAUD);
    spi_set_format(sd, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    disable_sdcard();
}

void sdcard_io_high_speed() {
    spi_set_baudrate(sd, SD_FAST_BAUD);
}
