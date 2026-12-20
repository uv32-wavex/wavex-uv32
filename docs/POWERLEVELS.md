# Transmit power levels

WaveX gives the UV-32 six transmit power levels: **0.1W, 0.5W, 1W, 2.5W, 5W and Max**.

- **Max is the radio's own factory High**, read from the factory calibration in its memory chip, the same value Stock WaveX 9.2 sends for High. Nothing goes above it.
- **0.1W to 5W** are values of the radio chip's power register (0x36) measured on **one UV-32** (BK4819 chip), then moved by each radio's own factory calibration (below). Your radio will be close to these numbers, not exactly on them.

**On this page:** [How the levels follow your radio](#how-the-levels-follow-your-radio) · [At a glance](#at-a-glance) · [What Max means](#what-max-means) · [How it was measured](#how-it-was-measured)

## How the levels follow your radio

Every UV-32 is calibrated at the factory: its memory chip holds a power table with a Low, Mid and High value for each band and frequency step. WaveX reads it each time it transmits:

- **Max** = the factory High at that frequency.
- **0.1W to 5W** = the bias measured on the test radio, moved up or down by how far your radio's factory Low is from the test radio's (`0x73`; `0x84` on 220 MHz). A radio that needs more bias for the same power was calibrated with a higher Low, so it gets more bias here too.
- **A level that would reach the factory High is Max.** On the test radio that is 2.5W and 5W on 220 MHz, where the factory High is about 2.2 W.
- **No readable table** (an empty or wiped memory chip): the measured values as they are, with High at the factory program's own default (`0xC8FF`).
- GMRS channels 1-7 and a nearly empty battery stay at 1W or below.

The name line on the home screen shows the level that really goes out at the frequency you are on, so on 220 MHz a 5W setting shows **Max**.

## At a glance

Measured on the test radio on 2026-12-20, one key-up per value: **New WaveX** (these six levels) and **Stock WaveX 9.2** (its Low, Mid and High, read from the factory table). Each line is one level, followed across the bands.

![New WaveX levels against Stock WaveX 9.2 Low, Mid and High, per band](img/power/stock-vs-wavex.png)

- **The new levels hold steady across the bands.** Stock WaveX 9.2 Low gave 1.19 W to 1.65 W, and its Mid gave 1.30 W to 3.63 W.
- **Max is Stock WaveX 9.2 High**: the same register value. The two readings are within 0.4 dB of each other, which is normal scatter between key-ups.
- **0.1W and 0.5W are new.** Stock WaveX 9.2 can't go below Low.
- **220 MHz:** this radio's factory High there is about 2.3 W, so 2.5W and 5W are sent as Max. There, Stock WaveX 9.2 Mid is a little below its Low.

| | 144 MHz | 151.82 MHz | 220 MHz | 433 MHz | 462 MHz |
|---|---:|---:|---:|---:|---:|
| **New WaveX 0.1W** | 97 mW | 99 mW | 99 mW | 91 mW | 97 mW |
| **New WaveX 0.5W** | 488 mW | 498 mW | 500 mW | 512 mW | 487 mW |
| **New WaveX 1W** | 973 mW | 994 mW | 997 mW | 911 mW | 972 mW |
| **New WaveX 2.5W** | 2.44 W | 2.23 W | 2.23 W (Max) | 2.29 W | 2.44 W |
| **New WaveX 5W** | 4.88 W | 4.44 W | 2.23 W (Max) | 4.56 W | 4.87 W |
| **New WaveX Max** | 4.88 W | 6.27 W | 2.23 W | 5.75 W | 6.13 W |
| Stock WaveX 9.2 Low | 1.62 W | 1.65 W | 1.46 W | 1.19 W | 1.60 W |
| Stock WaveX 9.2 Mid | 3.63 W | 3.28 W | 1.30 W | 2.37 W | 3.19 W |
| Stock WaveX 9.2 High | 4.57 W | 6.55 W | 2.31 W | 5.31 W | 6.36 W |

<details><summary><b>Register values sent</b> (register 0x36)</summary>

| | 144 MHz | 151.82 MHz | 220 MHz | 433 MHz | 462 MHz |
|---|---:|---:|---:|---:|---:|
| **New WaveX 0.1W** | `0x48D7` | `0x46D7` | `0x00C7` | `0x41D7` | `0x3FD7` |
| **New WaveX 0.5W** | `0x5BD7` | `0x58D7` | `0x5CC7` | `0x59D7` | `0x53D7` |
| **New WaveX 1W** | `0x67D7` | `0x65D7` | `0x73D7` | `0x69D7` | `0x63D7` |
| **New WaveX 2.5W** | `0x7FD7` | `0x80D7` | `0xA0FF` | `0x91D7` | `0x86D7` |
| **New WaveX 5W** | `0xA0D7` | `0xA0D7` | `0xA0FF` | `0xC4D7` | `0xB6D7` |
| **New WaveX Max** | `0xD7FF` | `0xDCFF` | `0xA0FF` | `0xDCFF` | `0xDCFF` |
| Stock WaveX 9.2 Low | `0x73D7` | `0x73D7` | `0x84D7` | `0x73D7` | `0x73D7` |
| Stock WaveX 9.2 Mid | `0x91FF` | `0x91FF` | `0x84FF` | `0x9AFF` | `0x9BFF` |
| Stock WaveX 9.2 High | `0xD7FF` | `0xDCFF` | `0xA0FF` | `0xDCFF` | `0xDCFF` |

Stock WaveX 9.2 values are what it read from this radio's factory table. "(Max)": the level would reach the factory High there, so Max is sent.

</details>

## What Max means

**Max is not 10 W.** It is what the factory calibrated as High. On the test radio that was 4.6 to 4.9 W at 144 MHz, 5.3 to 6.6 W at 151.82, 433 and 462 MHz, and 2.2 to 2.3 W at 220 MHz. At 144 MHz Max and 5W come out the same.

What moves it:

- **Frequency.** The factory table has its own value for each frequency step, and output also falls away from the frequencies the radio's filters are tuned for.
- **Battery charge.** At about 50 % charge, the top end was 0.9 to 1.3 dB lower than with a charged battery (measured). An old or worn battery sags more under load.
- **The antenna.** Power is quoted into a perfect 50 Ω load. A poorly matched antenna reflects part of it back.
- **Heat.** A long transmission warms the amplifier and output can drop (not measured here: each key-up was 1.5 s).
- **The radio itself.** Parts vary from one radio to the next.

## How it was measured

- **The lower levels** (0.1W to 5W) were picked on 2026-12-06 from register sweeps on the test radio: about 1,400 short key-ups at 144, 151.82, 220, 433 and 462 MHz, each register value read in watts. For each level and band, the value closest to the target was picked; all were within 0.5 dB of it. On 220 MHz the amplifier gives about 0.75 W even when nearly off, so 0.1W and 0.5W there also lower the two driver gain stages (the low byte of the register, `C7` instead of `D7`).
- **The meter:** tinySA Ultra (firmware v1.4-345, after LEVEL CAL), zero span, RBW 30 kHz, behind 30 dB + 40 dB attenuators whose loss was measured at each frequency (68.8 to 69.5 dB in total). Readings come in steps of about 0.5 dB.
- **The table above:** a 1.5 s carrier per value. New WaveX through this firmware, Stock WaveX 9.2 through the 9.2 release source with only test commands added to key the carrier and report the register sent. Everything was measured on the same radio (BK4819 chip) on the same day.
- **The battery** moves the top end: at about 50 % charge, the highest values gave 0.9 to 1.3 dB less. The low levels don't change.
