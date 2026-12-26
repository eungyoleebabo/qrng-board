---
title: "USB QRNG board"
github: ""
description: "An open-source USB QRNG board built around a Time-of-Flight (ToF) sensor.\nHardware QRNGs are usually either expensive B2B units or closed-source USB sticks that are hard to audit, and discrete avalanche-diode or PMT setups are difficult to source and bias. Many off-the-shelf dToF sensors actually contain Single-Photon Avalanche Diodes (SPADs). This board pairs a TMF8829 dToF sensor (with its VCSEL turned off) and a dimmed 940nm LED under an RF shield can to build an open-source, RP2354A-based optical QRNG."
created_at: "2026-12-25"
total_time: "15h 48m"
---

# December 25, 2026: Planning and Selecting Components

Background and Implementation Details
![](https://fabricate.hackclub-assets.com/57162ebbbbd0ff89a38916426abdfe7a454aef526580787c184c205d2b09aec1/image-png/image.png)

I have been interested in RNGs and cryptography for a while, which naturally led me to Quantum Random Number Generators (QRNGs). Most real QRNG hardware is aimed at B2B buyers. Anything affordable for individuals is either closed-source or comes from questionable vendors with unverifiable "quantum" claims.
While looking into practical ways to build one myself, I found a paper by Pouyan Keshavarzian et al. ("A 3.3 Gbps SPAD-Based Quantum Random Number Generator," arXiv:2209.04868, 2022) that illuminates SPAD cells with an LED on a custom 55nm chip. That got me thinking: SPADs are already everywhere inside LiDAR and direct Time-of-Flight (dToF) sensors, including cheap modules sold for Arduino kits. I wanted to see if a commercial dToF sensor could be repurposed into a slower but genuinely usable personal QRNG.
To work for a QRNG, a ToF sensor has to meet five requirements:
1. It must expose raw photon count data, not just calibrated distance outputs where the noise has already been filtered out.
2. It must be SPAD-based (Single-Photon Avalanche Diode).
3. Its internal laser must be switchable off so reflected laser light does not dominate the counts.
4. It should reach at least a few kbit/s so it is practical for personal use.
5. It needs to be easy to buy off the shelf.

The candidates that met requirements 2 and 5 were the TMF8806, VL53L1X, VL53L5CX, and TMF8829.
The VL53L1X could leak raw SPAD ambient values, but firmware limits pushed the realistic rate down to roughly 200 bit/s, which is too slow. The VL53L5CX did not give a reliable way to pull raw histograms. Between the TMF8806 and TMF8829, the TMF8806 is cheap and stocked on LCSC, but it has no firmware control over the laser and is slow. The TMF8829 (released in September 2025) costs more, but it checks all five boxes with manageable tradeoffs.
Optical QRNGs also need tight light shielding, which I will not rehash in full here. In short, I am using a 940nm LED as a dim, steady light source and soldering down a standard RF shield can on all four sides to block ambient light.
![TMF8829](https://fabricate.hackclub-assets.com/9da16cd33fc7e388f644720e4a683b4f1e2f68bf2ac4496aebeba3fb48162686/image-png/image.png)


Specific Component Selection
The TMF8829 is not stocked on LCSC, but DigiKey sells single units for about $12-$14, which is reasonable enough for a hobby build.
For the 940nm LED, I picked the Everlight IR19-21C/TR8. It needs to run very dim so the SPAD can count individual photons without saturating. Based on the datasheet, driving it at around 70 uA, 10 uA, or 1.1 uA looked right, so I included three selectable resistors: 22k, 220k, and 2.2M ohm. For the shield can, I went with the MYOUNG MY-PBZ-01 since it is easy to get on LCSC. I seem to keep picking LDOs over buck converters in my projects, haha. Here I chose the Diodes AP2112K-3.3TRG1 to keep the rail quiet for stable LED output. For the MCU, I chose the RP2350 family (specifically the RP2354A with internal flash), which has plenty of headroom and is much easier to work with than low-end STM32 parts.
For the rest of the board, I used the crystal and inductor recommended by Raspberry Pi for the RP2350, plus a USB-C receptacle and PTC fuse.

That wraps up part selection. Next up is the schematic, which I am already putting together.

**Total time spent: 5h**

# December 26, 2026: Circuit Diagram Design

Here is a quick walkthrough of the schematic.
Starting with power: USB 5V feeds the 3.3V LDO, with a small series resistor to damp inductance/inrush. The ToF sensor sits behind a TPS22917 load switch so the MCU can power-cycle it directly. Pretty simple block, not much else to say here :(
![](https://fabricate.hackclub-assets.com/503dd6bd0f60449423bfb4a85a46174905ecd61979e3cea0108eb0ef1bc940e5/image-png/image.png)

Next is the MCU and USB section.
Using the RP2354A removes the need for an external QSPI flash chip, and the internal regulator generates the 1.1V core rail. I added the usual decoupling/filtering, a 12MHz crystal, and an ESD protection array (USBLC6-2SC6) on the USB lines.
For the sensor and light source:
I wired the TMF8829 over SPI instead of I2C because I need the higher bandwidth to dump raw histograms quickly.
![](https://fabricate.hackclub-assets.com/86f53a28c77a5311c2a95b5043ec4894b9c3ce49019ffb6667c02ee427bf7c5f/image-png/image.png)

For the 940nm LED, PWM would flicker and ruin photon counting, and too much current would saturate the SPADs, so it is driven strictly in DC through the high-value resistor bank (22k, 220k, and 2.2M ohm).
![](https://fabricate.hackclub-assets.com/7357047e42bab3b6c9313356fc9eaf65f8eec5dd290b2b9197f0683b9a61ea96/image-png/image.png)
One annoying detail: the shield can has small open corners.
External 940nm light could leak through those gaps, so I will need to seal them (either via an assembly note at the fab or foil tape afterward).
![](https://fabricate.hackclub-assets.com/3041865ec7eb93543460ffbbce1f90f4da750e769f96c2ed5f53f92f5b0acb42/image-png/image.png)
![](https://fabricate.hackclub-assets.com/deb88c3d34d147b2d0c232022230d1c8a5050be2f0c55c38a10b128febe32e19/image-png/image.png)
![](https://fabricate.hackclub-assets.com/cc67186c53c17ac4bbb8e9f9c8663228f820a172a35474cf65976bbcdfaef79a/image-png/image.png)

**Total time spent: 4h**

# December 26, 2026: PCB Routing

Catching up on the layout log. I checked the power rail behavior in LTspice and jumped straight into PCB layout. It has been a while since I last used EasyEDA Pro (I have been using other tools for separate projects), so let me know if anything looks a bit rough!
This board was much simpler to route than my other project (a 1PPS analyzer). Aside from keeping the LED/sensor area shielded and the USB differential pair clean, there are not many finicky signals. Most of the layout effort went into the shield can footprint and stitching vias, while the RP2354A section closely follows the Raspberry Pi reference layout.
Here are a few screenshots from near the end of routing. I had to swap a couple of passives along the way, and I will revisit any real hardware issues once boards come back.
![](https://fabricate.hackclub-assets.com/4ef19bc3930d1293e26b7dd5283448c6260aa38c591252aa74700ceb5e7b8262/image-png/image.png)
![](https://fabricate.hackclub-assets.com/b3f1a32155cd11de7cecf4dd5894d3ead90112aea7610ef2a3797144e3463ff8/image-png/image.png)
![](https://fabricate.hackclub-assets.com/edcee15ffd66326d8f3e375c46b42861a9fe2cbc77c9d2195da66107abc35de8/image-png/image.png)
![](https://fabricate.hackclub-assets.com/5f67aecc7f95326b2dfb50ab2457ca1fc923770409b35ba38b7f9bdaeb9c3c53/image-png/image.png)
![](https://fabricate.hackclub-assets.com/f20be6ac12de644f8836bd799216cd16a29c5adad261aaf7533c4f27aa97eaa1/image-png/image.png)

**Total time spent: 4h 30m**

# December 26, 2026: Firmware Development

Next up was firmware. I aimed to follow NIST SP 800-90 for the DRBG and health tests. The pipeline is: set LED current -> enable sensor -> measure -> read histogram over SPI (DMA) -> take the low 8 bits -> select usable zones/bins -> run continuous health tests (RCT/APT) -> SHA-256 conditioning -> Hash_DRBG (seeded/reseeded with the RP2350 TRNG) -> stream over USB.
I reused some RP2350 boilerplate I already had, and used DMA for SPI reads plus Arm Cortex-M33 SIMD intrinsics for byte-level math. Getting the SIMD code running fast on a Pico 2 took some debugging; my initial throughput was terrible because I had not split the workloads properly between cores and interrupts kept stepping on the acquisition loop. Splitting the firmware solved it: Core 0 handles USB (data and console ports), the status LED, watchdog, and power/suspend state, while Core 1 is dedicated to IR LED control, TMF8829 sensor acquisition, SIMD zone/health processing, SHA-256 conditioning, and DRBG/RBG output. More testing and tuning to come once the real hardware arrives.
![](https://fabricate.hackclub-assets.com/cd4bca416525e261f7bd00863499fef99a9d1e78c6ef7e57b88bfc46d6b09098/image-png/image.png)

**Total time spent: 2h 18m**
