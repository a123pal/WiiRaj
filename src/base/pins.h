#ifndef PINS_H
#define PINS_H

#define LINK_TX_PIN 4
#define LINK_RX_PIN 5

// SD slot on the MSP2202 TFT, SPI1. needs an external 10k pull-up
#define SD_MISO_PIN 8
#define SD_CS_PIN   9
#define SD_SCK_PIN  10
#define SD_MOSI_PIN 11

// hstx dvi output is GP12-GP19, fixed by the rp2350
#define HSTX_FIRST_PIN 12
#define HSTX_LAST_PIN  19

#endif