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

// proton on-board buttons, debounced and active high. used to play without the handheld
#define BTN_UP_PIN   21
#define BTN_DOWN_PIN 26

// proton on-board leds, used as status lights
#define LED_SD_FAIL_PIN 22 // red: SD card did not mount
#define LED_PAD_PIN     23 // yellow: controller link is up
#define LED_ALIVE_PIN   24 // green: blinks while the game loop is running

#endif