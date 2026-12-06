# Examen Taller V — NUCLEO-F411RE

Firmware in C for the STM32F411RE. The `examen` application uses the TIM10
heartbeat and provides a UART command interface for MCO1, the DS1307 RTC,
two-channel ADC capture, RGB output, and the SH1106 OLED.

## Build

The project expects STM32CubeF4 1.28.0 under
`$HOME/STM32Cube/Repository/STM32Cube_FW_F4_V1.28.0`. Set `CUBE_F4_ROOT` in
CMake if the package lives elsewhere. From this directory:

```sh
cmake --preset Debug -DAPP=examen
cmake --build --preset Debug
```

The application selector is a CMake cache option. `APP=examen` is the default.
The other values keep the copied teaching stages available for reference.

## Pin map

| Function | STM32 pin | Peripheral |
| --- | --- | --- |
| USART2 TX/RX | PA2 / PA3 | UART to ST-LINK virtual COM port |
| MCO1 | PA8 | HSI, LSE, or PLL output |
| Joystick X/Y | PA4 / PA1 | ADC1 channels 4 / 1 |
| Joystick button | PA0 | EXTI0 input (pull-up, falling edge) |
| I2C SCL/SDA | PB8 / PB9 | I2C1, shared by RTC and OLED |
| RGB red/green/blue | PA6 / PA7 / PB0 | TIM3 channels 1 / 2 / 3 |
| Heartbeat LED | PH1 | TIM10, independent 250 ms toggle |

TIM2 TRGO triggers the ADC scan. DMA2 Stream 0 moves 1024 12-bit conversions
to RAM. The main loop separates the interleaved conversions into two
`uint16_t[512]` channel arrays. The default sample rate is 10 kHz; the command
range is 7–20 kHz. TIM10 runs the independent heartbeat. The RGB DMA pattern
uses TIM3 update requests and DMA1 Stream 2. MCO1 stays on PA8, so that pin is
not used by another peripheral.

## UART commands

Open the ST-LINK virtual COM port at **115200 baud, 8 data bits, no parity, 1
stop bit**. Commands end with Enter. The input and output paths use DMA.

| Command | Action |
| --- | --- |
| `help` | List commands |
| `info` | Show uptime and heartbeat period |
| `blink <ms>` | Set the TIM10 LED toggle interval (50–5000 ms) |
| `mco_source hsi\|lse\|pll` | Select MCO1 source |
| `mco_prescaler 1\|2\|3\|4\|5` | Select MCO1 divisor |
| `rtc_status` | Probe DS1307 and report oscillator state |
| `rtc_start` | Clear the DS1307 clock-halt bit |
| `rtc_set Y M D h m s` | Set date and 24-hour time (year 2000–2099) |
| `rtc_get` | Read and print date/time |
| `adc_rate <Hz>` | Set the timer-triggered ADC rate (7000–20000 Hz) |
| `adc_mode joystick` | Resume 100 Hz joystick sampling |
| `adc_capture` | Capture 512 samples from each joystick axis |
| `adc_dump` | Stream CSV rows `index,vrx,vry` over UART DMA |
| `rgb_set <R G B>` | Set common-cathode LED levels (each 0–100%) |
| `rgb_period <ms>` | Set breathing period (500–5000 ms) |
| `rgb_status` | Show RGB output, mode, levels, and breathing period |
| `rgb_mode <breath\|static>` | Select breathing or fixed brightness |
| `rgb_on` / `rgb_off` | Enable or disable output while retaining settings |
| `rgb_fade` | Alias for `rgb_mode breath` |

The joystick is sampled continuously at 100 Hz by default. For an external
capture, use `adc_rate 10000`, `adc_capture`, wait for completion, then
`adc_dump`. The dump can take several seconds at the configured UART baud rate;
joystick sampling resumes after the dump is queued for transmission.

On the joystick display, the pointer shows both axes while the short bars show
their distance from center. The RGB information page is read-only. A separate
COLOR WHEEL page uses joystick direction to select hue and distance from center
to control brightness. Returning the stick to center holds the last selected
color and intensity. The push button remains assigned to changing display
pages. `rgb_set` changes channel levels while preserving the current static or
breath mode.

## Electrical notes

- Power down before changing wiring. Use a common GND and neat, short leads;
  red is VCC, black is GND, and use distinct colors for signal lines.
- Each RGB LED color needs its own current-limiting resistor. The LED is
  common-cathode, so its common pin goes to GND. PWM polarity is active high.
- The DS1307 requires 4.5–5.5 V. Do **not** connect its I2C lines directly to
  the STM32 until the RTC module's pull-up voltage is verified. If they pull up
  to 5 V, use a bidirectional level shifter or a documented 3.3 V pull-up
  arrangement. The firmware cannot detect unsafe pull-up voltage.
- The SH1106 board is probed at I2C address 0x3C, then 0x3D. The DS1307 address
  is 0x68. Confirm the OLED pull-ups are safe for 3.3 V logic before wiring it.
- The firmware can be built in this environment; peripheral timing, DMA
  routing, I2C addresses, display rendering, and signal levels still need
  verification on the actual board and modules.
