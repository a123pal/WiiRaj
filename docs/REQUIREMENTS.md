# ECE 362 Course Project Requirements

## Core Requirements

- The RP2350 is the only computer in the project. No Arduino, Raspberry Pi, MicroPython, or parts with their own microcontrollers.
  - Multiple RP2350A/B chips or Proton boards in one project are allowed.
  - RP2350A or RP2350B may be used if making a PCB.
- **Four unique RP2350 peripherals** (e.g. ADC, PWM, SPI, PIO, I2C, HSTX, USB).
  - Timers, interrupts, and DMA don't count as objectives.
  - GPIO only counts if implementing a custom protocol (e.g. HUB75).
- At least one device not already used in a lab (e.g. TFT LCD, SD card reader, EEPROM).

## Grading
 
| Item | Weight | Rubric |
|---|---|---|
| Team Formation | 1% | Team of 4 formed by Oct 2 |
| Project Proposal | 1% | Submitted by Oct 16, 8 PM and approved |
| Peer Review | 2% x 2 = 4% | Weeks 11 (Nov 2-6) and 13 (Nov 9-13) |
| Objective Checkoffs | 2% x 4 = 8% | Each objective demonstrated within the project |
| Final Submission | 2% | Poster explaining the project plus demo of all 4 objectives |
| Total | 16% | Course grade |