# Automated Wire Cutter (Bare-Metal Embedded) ✂️⚡

A complete, end-to-end mechatronics project featuring custom PCB design and bare-metal embedded firmware. This system automates the precise feeding and cutting of wire using a Texas Instruments TM4C123G microcontroller, stepper motors, and servo actuators.

## 🎥 Video Demonstration
You can watch a detailed video walkthrough explaining the component integration, system architecture, and bare-metal C logic here: 
[**Watch Hardware Architecture Breakdown (Google Drive)**](https://drive.google.com/file/d/1xkyqRFW-HgzZsN2BqzQKBQ1yYhKLCd6E/view?usp=drive_link)

## 🚀 Engineering Highlights

*   **Bare-Metal C Programming:** Firmware is written completely from scratch in Keil uVision without relying on high-level abstraction libraries (e.g., no TivaWare or Arduino IDE). Utilizes direct memory-mapped register manipulation for GPIO, Timers, and Interrupts.
*   **Custom PCB Design:** Engineered a custom breakout and control board using **KiCad**, optimizing routing for the microcontroller, motor drivers, and power distribution.
*   **Complex Peripheral Integration:** 
    *   **Stepper Motor Control:** Precise wire feeding using custom pulse-width generation.
    *   **Servo Actuation:** Controls the physical cutting mechanism.
    *   **Matrix Keypad & LCD UI:** Real-time user interface for inputting exact wire lengths and quantities.
*   **Safety Logic:** Implemented hardware/software Emergency Stop (E-Stop) interrupts and edge-case decimal logic handling.

## 🛠️ Technical Stack

*   **Microcontroller:** Texas Instruments Tiva C Series (TM4C123GH6PM) / ARM Cortex-M4F
*   **Firmware Environment:** Keil uVision 5, Bare-Metal C
*   **Hardware Design:** KiCad (Schematic Capture & PCB Layout)
*   **Actuators:** NEMA Stepper Motors, Servo Motors

## 📂 Repository Contents

*   `main.c`: The core bare-metal C firmware for the TM4C123G.
*   `WireCutter_PCB.kicad_pcb` / `.sch`: Custom hardware schematic and PCB layout files.
*   `Project_Report.pdf`: Comprehensive documentation on the system architecture and circuit design.

## Authors
- Muhammad Shahzaib Aarbi (2024-MC-15)
- Atiq-Ur-Rehman (2024-MC-05)
- Hasna Iftikhar (2024-MC-34)

---
*Project developed for Embedded Systems-I (MCT-236), UET Lahore.*
