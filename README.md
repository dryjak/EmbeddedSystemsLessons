# This is the repo for my very first ZEPHYR RTOS project

# RT Smart-Home Controller (Zephyr RTOS)

Real-time smart-home controller simulation built with **Zephyr RTOS** on **ESP32**. Integrates interrupt-driven inputs, ADC sensing, PWM actuation, and a multi-threaded finite state machine (`DISARMED`, `ARMED`, `ALARM`, `ACKNOWLEDGED`) with non-blocking UART telemetry.

## Overview

- **Arm / Disarm:** Left button toggles between `DISARMED` and `ARMED` (slow-blinking yellow LED); disarming opens the window and turns off the fan.
- **Motion Alarm:** PIR sensor triggers `ALARM` when armed, driving a 500 ms yellow LED and PWM buzzer pattern.
- **Rain & Window Control:** Potentiometer-simulated ADC rain sensor (sampled every 500 ms, threshold `500 mV`) automatically closes the PWM servo window on rain and reopens it once dry.
- **Gas & Ventilation:** Dedicated button simulates a gas sensor interrupt, immediately triggering `ALARM` and enabling the exhaust fan.
- **Acknowledge & Auto-Rearm:** Right button silences the buzzer, stops the fan, and enters `ACKNOWLEDGED` for 5 seconds (`k_timer`) before automatically returning to `ARMED`.
- **Diagnostics:** Periodic UART status report every 2 seconds (`State`, `Rain`, `Motion`, `Window`, `Fan`, `Uptime`).

<img width="4096" height="3072" alt="IMG_20261213_180052494" src="https://github.com/user-attachments/assets/7807ed13-0917-4084-8593-b479c6f3b530" />


## RTOS Synchronization

- **Message Queue (`app_msgq`):** 16-slot FIFO decoupling event producers (GPIO ISRs, `timeout_timer`, `SensorThread`) from `ControlThread`. Enables non-blocking event posting from interrupts (`K_NO_WAIT`) with timestamps for latency measurement.
- **Binary Semaphore (`alarm_sem`):** Keeps the high-priority `AlarmThread` (prio `3`) blocked with zero CPU usage outside `ALARM` (`K_FOREVER`) and provides an interruptible 500 ms period during alarms so `ACK` stops the buzzer immediately.
- **Mutex (`status_mutex`):** Protects the shared `SystemInfo` structure across threads. `LoggerThread` (prio `8`) locks the mutex only to copy fields into local variables and releases it before calling `printk`, ensuring slow UART output never blocks alarm handling.

## Tech Stack & Authors

- **Stack:** C, Zephyr RTOS, Devicetree (`.overlay`), GPIO interrupts, ADC, PWM, `k_timer`

 
