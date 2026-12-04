# WiiRaj

### ECE 362 -- Team 04

WiiRaj is a motion controlled gaming system built using two RP2350 Proton microcontroller boards. The system uses an ADXL345 accelerometer to translate controller movement into game inputs, allowing players to interact with games such as Pong, Breakout, Tilt Racing, and Air Hockey.

The repository contains the source code for the handheld controller, base station, and shared communication protocol. `src/controller/` contains the handheld controller code that reads accelerometer data and button inputs before transmitting them to the base station over UART. `src/base/` contains the base station code including the game logic, controller input handling, video generation, and SD card storage. `src/common/` contains the shared rules for communication and the implementation, such as how the information is organized and encoded into packets, which message types can be exchanged, and the controller state.

An SD card is used to load game data and save high scores across gaming sessions.
