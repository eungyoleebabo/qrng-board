# USB QRNG board
QRNG generation board using a ToF sensor.

Hardware QRNGs are usually either expensive B2B units or closed-source USB sticks that are hard to audit, and discrete avalanche-diode or PMT setups are difficult to source and bias. Many off-the-shelf dToF sensors actually contain Single-Photon Avalanche Diodes (SPADs). This board pairs a TMF8829 dToF sensor (with its VCSEL turned off) and a dimmed 940nm LED under an RF shield can to build an open-source, RP2354A-based optical QRNG.

# Board
[![Render](assets/render2.png)](assets/render2.png)
[![Render2](assets/render.png)](assets/render.png)
[![Board](assets/board.png)](assets/board.png)

# BOM
| Part | Quantity |
| --- | --- |
| USB ESD protection USBLC6-2SC6 | 2 |
| Infrared LED 940nm 0603 IR19-21C/TR8 | 2 |
| White LED 0603 KT-0603W | 2 |
| USB-C connector TYPE-C-31-M-12 | 2 |
| Inductor 3.3uH AOTA-B201610S3R3-101-T | 2 |
| Shield can MY-PBZ-01-R | 2 |
| ToF sensor TMF8829-1A | 2 |
| Microcontroller RP2354A | 2 |
| 3.3V LDO regulator AP2112K-3.3TRG1 | 2 |
| Load switch TPS22917DBVR | 2 |
| Crystal 12MHz ABM8-272-T3 | 2 |
| Capacitor 4.7uF 0402 CL05A475MP5NRNC | 14 |
| Capacitor 15pF C0G 0402 0402CG150J500NT | 4 |
| Capacitor 1uF 0402 CL05A105KA5NQNC | 10 |
| Capacitor 100nF 0402 CL05B104KO5NNNC | 20 |
| Capacitor 100nF 50V 0402 CL05B104KB54PNC | 2 |
| Resettable fuse 0805 BSMD0805-035-6V | 2 |
| Resistor 5.1k ohm 0402 1% 0402WGF5101TCE | 4 |
| Resistor 27 ohm 0402 1% 0402WGF270JTCE | 4 |
| Resistor 33 ohm 0402 1% 0402WGF330JTCE | 10 |
| Resistor 1k ohm 0402 1% 0402WGF1001TCE | 6 |
| Resistor 10k ohm 0402 1% 0402WGF1002TCE | 6 |
| Resistor 22k ohm 0402 1% 0402WGF2202TCE | 2 |
| Resistor 220k ohm 0402 1% 0402WGF2203TCE | 2 |
| Resistor 2.2M ohm 0402 1% 0402WGF2204TCE | 2 |
| Resistor 2.2 ohm 0603 5% ESR03EZPJ2R2 | 2 |
| Resistor 100 ohm 0402 1% 0402WGF1000TCE | 2 |