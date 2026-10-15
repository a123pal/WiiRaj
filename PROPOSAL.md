# Project Proposal
 
**Status:** Approved
**Staff comments:** Approved as team 4. You wrote your objectives doubled up, so I fixed it.
 
## Team Name
 
WiiRaj
 
## Project Objectives
 
1. An ability to use **I2C** to read tri axis acceleration data from an ADXL345 accelerometer, filter sensor noise, and translate tilt measurements into game controller inputs.
2. An ability to use **UART** to transmit motion data and button states from the handheld RP2350 Proton to a second RP2350 Proton acting as the base station, allowing real time control of gameplay.
3. An ability to use **HSTX** to generate DVI video output from the base station RP2350 and render game graphics on a monitor.
4. An ability to use **SPI** to communicate with an SD card reader to load game levels and configuration data and save high scores across gaming sessions.
## Project Description
 
Our project will be a functional Wii like game system built using two RP2350 Proton boards. The handheld controller will contain an ADXL345 accelerometer, physical buttons, and a speaker for in-game sound effects and music. Players will be able to control games such as Pong or tilt racing by tilting or moving the controller and pressing buttons.
 
The handheld Proton will communicate with a second Proton acting as a base station through UART. The base station will process controller inputs, run the games, and display graphics on an external monitor using HSTX for DVI output. The system will also use an SD card reader to load game data and save high scores, allowing players to switch between multiple games.
 
## Parts List
 
| Quantity | Part Name | Purchase URL |
|---|---|---|
| 1 | ADXL345 | [Amazon](https://www.amazon.com/dp/B09S633YTW) |
 
## Related Works
 
### 1. Pocket Gamer
 
<https://github.com/GrgoMariani/Raspberry-Pico-Pocket-Gamer>
 
This is a portable gaming console with a TFT display, physical buttons, and games including Pong, Breakout, and Snake. Our project will instead focus on motion controlled games using an ADXL345 rather than relying primarily on buttons. We also plan to connect to a monitor.
 
### 2. Raspberry Pi Pico Based Table Tennis Game on VGA Display
 
<https://ece4760.github.io/Projects/Spring2025/hp475_zf248_asm367/index.html>
 
This is a two-player Pong game using a Raspberry Pi Pico, glove-mounted MPU6050 motion sensors, VGA graphics, and sound feedback. Our difference is that we are using HSTX graphics instead of PIO, no glove, a UART status display, and potentiometer controlled volume.
 
## Spark Challenge Interest
 
- [x] We are interested in presenting our project at the Spark Challenge.
