# Transmit power levels

WaveX gives the UV-32 six transmit power levels: **0.1W, 0.5W, 1W, 2.5W, 5W and 10W**. Each is a value of the radio chip's power register (0x36), chosen from measurements on **one UV-32** (BK4819 chip). Your radio will be close to these numbers, not exactly on them.

**On this page:** [What 10W means](#what-10w-really-means) · [At a glance](#at-a-glance) · [Stock vs WaveX](#stock-vs-wavex) · [How accurate are they?](#how-accurate-are-they) · [How the power register works](#how-the-power-register-works) · [How it was measured](#how-it-was-measured) · [All the data](#all-the-data)

## What "10W" really means

**10W is the radio's rating, not a promise.** The 10W level asks the radio for everything it has. How much comes out depends on the conditions. On the test radio no band reached 10 W: the most was 5.24 W at 144 MHz and 8.54 W at 433 MHz.

What moves it:

- **Frequency.** The same setting gave 5.24 W to 8.54 W depending on the band (measured).
- **Battery charge.** At about 50 % charge, the top end was 0.9 to 1.3 dB lower than with a charged battery (measured). An old or worn battery sags more under load.
- **Filtering and matching inside the radio.** After the power amplifier, the signal goes through matching networks and a low-pass filter that removes harmonics. These are designed for the 2 m and 70 cm bands, so output falls away from the frequencies they are tuned for (general radio design, not measured on its own here).
- **The antenna.** Power is quoted into a perfect 50 Ω load. A poorly matched antenna reflects part of it back.
- **Heat.** A long transmission warms the amplifier and output can drop (not measured here: each key-up was 1.5 s).
- **The radio itself.** Parts vary from one radio to the next; these numbers come from one UV-32.

## At a glance

What each level measured on the test radio. WaveX uses the column for the range you transmit in.

| Level | 136–148 MHz<br><sub>measured at 144</sub> | 148–197 MHz<br><sub>measured at 151.82</sub> | 197–330 MHz<br><sub>measured at 220</sub> | 330–450 MHz<br><sub>measured at 433</sub> | 450–520 MHz<br><sub>measured at 462</sub> |
|---|---:|---:|---:|---:|---:|
| **0.1W** | 110 mW | 102 mW | 103 mW | 104 mW | 98 mW |
| **0.5W** | 502 mW | 532 mW | 503 mW | 520 mW | 490 mW |
| **1W** | 1.00 W | 1.02 W | 1.01 W | 1.04 W | 979 mW |
| **2.5W** | 2.52 W | 2.51 W | 2.54 W | 2.59 W | 2.46 W |
| **5W** | 5.20 W | 5.32 W | 5.07 W | 5.16 W | 4.90 W |
| **10W** | 5.24 W | 7.51 W | 6.34 W | 8.54 W | 8.06 W |

<details><summary><b>Register values</b> (register 0x36, per level and band)</summary>

| Level | 144 MHz | 151.82 MHz | 220 MHz | 433 MHz | 462 MHz |
|---|---:|---:|---:|---:|---:|
| **0.1W** | `0x48D7` | `0x46D7` | `0x00C7` | `0x41D7` | `0x3FD7` |
| **0.5W** | `0x5BD7` | `0x58D7` | `0x5CC7` | `0x59D7` | `0x53D7` |
| **1W** | `0x67D7` | `0x65D7` | `0x73D7` | `0x69D7` | `0x63D7` |
| **2.5W** | `0x7FD7` | `0x80D7` | `0xA3D7` | `0x91D7` | `0x86D7` |
| **5W** | `0xA0D7` | `0xA0D7` | `0xE1D7` | `0xC4D7` | `0xB6D7` |
| **10W** | `0xC0D7` | `0xFFD7` | `0xFFC7` | `0xFFD7` | `0xF8FF` |

</details>

## Stock vs WaveX

The stock firmware had three levels, with one register value each on every band. Each line below is one level, followed across the bands: the WaveX levels stay level, the stock ones wander.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="img/power/stock-vs-wavex-dark.svg">
  <img alt="Stock Low, Mid and High against the six WaveX levels, per band" src="img/power/stock-vs-wavex-light.svg">
</picture>

- **Stock Low** gave 577 mW to 919 mW depending on the band. WaveX **1W** is within 0.5 dB of 1 W on every band.
- **Stock Mid** gave anything from 1.82 W to 4.03 W. WaveX **2.5W** and **5W** split that range into two steps that land in the same place on every band.
- **Stock High** left power unused on 220 MHz (+2.0 dB with WaveX 10W), 433 MHz (+1.5 dB with WaveX 10W), 462 MHz (+1.0 dB with WaveX 10W). On 144 MHz and 151.82 MHz both reach the band's maximum.
- **0.1W and 0.5W are new.** The stock firmware could not go below Low.

<details><summary><b>The numbers behind the chart</b></summary>

Keyed through the finished firmware on one day and battery; each value is the median of 1 to 5 key-ups. The top end is a little lower than in [At a glance](#at-a-glance) because the battery was weaker that day.

| | 144 MHz | 151.82 MHz | 220 MHz | 433 MHz | 462 MHz |
|---|---:|---:|---:|---:|---:|
| Stock Low `0x64D7` | 807 mW | 919 mW | 577 mW | 744 mW | 891 mW |
| Stock Mid `0x96FF` | 4.03 W | 3.66 W | 1.82 W | 2.35 W | 2.82 W |
| Stock High `0xC8FF` | 4.52 W | 5.80 W | 3.64 W | 4.70 W | 5.01 W |
| **WaveX 0.1W** | 90 mW | 91 mW | 97 mW | 94 mW | 89 mW |
| **WaveX 0.5W** | 509 mW | 460 mW | 488 mW | 472 mW | 447 mW |
| **WaveX 1W** | 1.02 W | 932 mW | 973 mW | 941 mW | 891 mW |
| **WaveX 2.5W** | 2.27 W | 2.31 W | 2.31 W | 2.36 W | 2.24 W |
| **WaveX 5W** | 4.54 W | 4.60 W | 4.60 W | 4.71 W | 4.47 W |
| **WaveX 10W** | 4.54 W | 6.50 W | 5.77 W | 6.64 W | 6.31 W |

</details>

## How accurate are they?

- **On target:** 0.1W to 5W are within 0.5 dB of their target on every band (1 dB is about 25 % in watts).
- **They repeat:** every chosen value was keyed again at the end; 0.1W to 2.5W came back within 0.5 dB.
- **The battery moves the top end:** at about 50 % charge, 10W was 0.9 to 1.3 dB lower. The low levels do not change.
- **One radio:** another UV-32 will be close, not exact.

<details><summary><b>Chart: each level against its target</b></summary>

0 dB = exactly on target.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="img/power/levels-error-dark.svg">
  <img alt="Measured output minus target in dB for each level and band" src="img/power/levels-error-light.svg">
</picture>

</details>

<details><summary><b>Table: first reading → repeat</b></summary>

| Band | 0.1W | 0.5W | 1W | 2.5W |
|---|---:|---:|---:|---:|
| 144 MHz | 110 mW → 99 mW | 502 mW → 559 mW | 1.00 W → 994 mW | 2.52 W → 2.50 W |
| 151.82 MHz | 102 mW → 101 mW | 532 mW → 505 mW | 1.02 W → 1.01 W | 2.51 W → 2.53 W |
| 220 MHz | 103 mW → 113 mW | 503 mW → 503 mW | 1.01 W → 1.00 W | 2.54 W → 2.52 W |
| 433 MHz | 104 mW → 103 mW | 520 mW → 516 mW | 1.04 W → 1.03 W | 2.59 W → 2.59 W |
| 462 MHz | 98 mW → 97 mW | 490 mW → 487 mW | 979 mW → 972 mW | 2.46 W → 2.44 W |

</details>

<details><summary><b>Table: 10W at different battery charge</b></summary>

The first sweep started with a full battery and was at 72 % or more for every chosen value.

| Band | 10W register | First sweep | Battery 72 % | Battery about 50 % |
|---|---|---:|---:|---:|
| 144 MHz | `0xC0D7` | 5.24 W | – | 4.25 W |
| 151.82 MHz | `0xFFD7` | 7.51 W | – | 6.14 W |
| 220 MHz | `0xFFC7` | 6.34 W | – | – |
| 433 MHz | `0xFFD7` | 8.54 W | – | 6.26 W |
| 462 MHz | `0xF8FF` | 8.06 W | 6.88 W | 5.96 W |

</details>

## How the power register works

```
 bit  15 ............ 8 | 7 | 6 | 5  4  3 | 2  1  0
      PA bias (0-255)    | PA| ? | gain 1  | gain 2
                         | on|   | (0-7)   | (0-7)
```

- **Bias** (high byte) sets how hard the power amplifier is turned on. It is the main power control.
- **Bit 7** switches the amplifier output on. **Bit 6** is set in every stock value; its job is not known.
- **Gain 1 and gain 2** set two driver stages that feed the amplifier. `D7` = gain 1 at 2, gain 2 at 7 (as stock Low); `FF` = both at 7.

Output against bias, gain byte `D7`:

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="img/power/bias-d7-dark.svg">
  <img alt="Output in watts against the bias byte for five frequencies" src="img/power/bias-d7-light.svg">
</picture>

- **144 and 151.82 MHz:** nothing below bias `0x40`, then a steady rise up to the band's maximum.
- **433 and 462 MHz:** a floor of 60-80 mW at low bias, then a steady rise.
- **220 MHz:** about 0.75 W comes out even at bias `0x00`, so its 0.1W and 0.5W use lower gain bits instead.
- **The top:** 144 MHz 5.24 W, 151.82 MHz 7.51 W, 220 MHz 6.34 W, 433 MHz 8.54 W, 462 MHz 8.06 W. Past that, more bias or gain changes nothing: the amplifier is at its limit.

Gain `D7` (solid) against `FF` (dashed):

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="img/power/bias-d7-ff-dark.svg">
  <img alt="D7 against FF for each frequency" src="img/power/bias-d7-ff-light.svg">
</picture>

More drive (`FF`) only raises the floor at low bias. In the middle the two are within about 1 dB, and they reach the same maximum.

The gain map: all 64 gain combinations at bias `0x00` (amplifier nearly off) and `0x80` (half on). The gain bits are what make the lowest levels possible on 220, 433 and 462 MHz.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="img/power/gain-map-dark.svg">
  <img alt="Output for every gain 1 and gain 2 combination at bias 0x00 and 0x80" src="img/power/gain-map-light.svg">
</picture>

<details><summary><b>Bit 6</b> (clear against set, at 433 MHz)</summary>

Bit 6 clear at 433 MHz, against the same value with bit 6 set:

| Register | Output | With bit 6 set |
|---|---:|---:|
| `0x8097` | 1.64 W | 1.68 W (`0x80D7`) |
| `0x80BF` | 1.46 W | 1.50 W (`0x80FF`) |
| `0x0097` | 65 mW | 72 mW (`0x00D7`) |
| `0x00BF` | 184 mW | 200 mW (`0x00FF`) |

</details>

## How it was measured

- **Radio:** one UV-32 (BK4819). Test firmware set register 0x36 directly and keyed a plain carrier for 1.5 s per value. The battery was charged before the run and fell to about 50 % by the end (the battery % of every key-up is in the data).
- **Meter:** tinySA Ultra, firmware v1.4-345 after its LEVEL CAL, zero span, RBW 30 kHz, internal attenuator 0 dB. Readings come in steps of about 0.5 dB. A repeat with its 10 dB attenuator gave the same reading at the 144 MHz maximum, so it was not overloaded.
- **Attenuators:** 30 dB + 40 dB in series. Their loss was measured at each frequency with a steady HackRF carrier (straight into the tinySA, then through each attenuator); output = tinySA reading + loss.

| Frequency | 30 dB attenuator | 40 dB attenuator | Both in series (used) |
|---|---:|---:|---:|
| 144 MHz | 29.0 dB | 39.0 dB | 69.1 dB |
| 220 MHz | 29.8 dB | 39.8 dB | 68.8 dB |
| 433 MHz | 30.1 dB | 40.0 dB | 69.0 dB |
| 462 MHz | 30.0 dB | 40.0 dB | 69.5 dB |

151.82 MHz uses the 144 MHz loss. One 433 MHz reference read 6 dB high and was repeated; the repeat is used.

- **Frequencies:** 144, 151.82 (MURS channel 1), 220, 433 and 462 MHz.
- **Repeats:** a register measured more than once is averaged in dB.
- **Shots:** 1397 key-ups for the register sweeps, plus the checks through the finished firmware.

## All the data

Every reading is in [`data/power_levels.csv`](data/power_levels.csv) (one row per key-up: frequency, register, bias, gain byte, raw tinySA dBm, attenuator loss, output dBm and W, kind of shot, battery %). The tables below are the same data, laid out. The key-ups through the finished firmware (six levels and the stock values) are in [`data/firmware_check.csv`](data/firmware_check.csv).

<details><summary><b>Bias sweep, every value</b> (output in watts)</summary>

| Bias | 144 D7 | 144 FF | 151.82 D7 | 151.82 FF | 220 D7 | 220 FF | 433 D7 | 433 FF | 462 D7 | 462 FF |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `0x00` | <1 mW | <1 mW | <1 mW | <1 mW | 748 mW | 839 mW | 77 mW | 213 mW | 57 mW | 286 mW |
| `0x08` | 1 mW | <1 mW | <1 mW | <1 mW | 748 mW | 839 mW | 77 mW | 213 mW | 57 mW | 286 mW |
| `0x10` | 1 mW | <1 mW | <1 mW | <1 mW | 748 mW | 839 mW | 76 mW | 213 mW | 57 mW | 286 mW |
| `0x18` | <1 mW | <1 mW | <1 mW | <1 mW | 748 mW | 839 mW | 76 mW | 213 mW | 57 mW | 286 mW |
| `0x20` | <1 mW | <1 mW | <1 mW | <1 mW | 748 mW | 839 mW | 76 mW | 213 mW | 57 mW | 286 mW |
| `0x28` | 1 mW | <1 mW | <1 mW | <1 mW | 748 mW | 839 mW | 76 mW | 213 mW | 57 mW | 286 mW |
| `0x30` | <1 mW | <1 mW | <1 mW | <1 mW | 748 mW | 839 mW | 76 mW | 213 mW | 57 mW | 286 mW |
| `0x38` | <1 mW | 3 mW | 3 mW | 2 mW | 748 mW | 839 mW | 76 mW | 213 mW | 57 mW | 286 mW |
| `0x40` | 29 mW | 33 mW | 42 mW | 42 mW | 748 mW | 839 mW | 96 mW | 213 mW | 129 mW | 286 mW |
| `0x48` | 116 mW | 117 mW | 150 mW | 150 mW | 748 mW | 839 mW | 270 mW | 213 mW | 257 mW | 286 mW |
| `0x50` | 261 mW | 263 mW | 335 mW | 299 mW | 748 mW | 839 mW | 340 mW | 239 mW | 456 mW | 286 mW |
| `0x58` | 464 mW | 524 mW | 532 mW | 532 mW | 748 mW | 839 mW | 480 mW | 425 mW | 911 mW | 453 mW |
| `0x60` | 825 mW | 831 mW | 843 mW | 843 mW | 748 mW | 839 mW | 678 mW | 600 mW | 812 mW | 640 mW |
| `0x68` | 1.16 W | 1.17 W | 1.19 W | 1.19 W | 748 mW | 839 mW | 958 mW | 847 mW | 1.15 W | 904 mW |
| `0x70` | 1.65 W | 1.66 W | 1.68 W | 1.50 W | 839 mW | 839 mW | 1.21 W | 1.07 W | 1.44 W | 1.28 W |
| `0x78` | 2.07 W | 2.34 W | 2.12 W | 2.12 W | 1.06 W | 1.06 W | 1.52 W | 1.34 W | 1.82 W | 1.61 W |
| `0x80` | 2.93 W | 2.95 W | 2.66 W | 2.66 W | 1.33 W | 1.33 W | 1.70 W | 1.51 W | 2.02 W | 1.80 W |
| `0x88` | 3.28 W | 3.31 W | 2.99 W | 2.99 W | 1.67 W | 1.49 W | 2.14 W | 1.90 W | 2.55 W | 2.27 W |
| `0x90` | 4.13 W | 4.16 W | 3.76 W | 3.35 W | 1.88 W | 1.67 W | 2.41 W | 2.13 W | 2.86 W | 2.55 W |
| `0x98` | 4.64 W | 4.67 W | 4.22 W | 4.22 W | 2.11 W | 1.88 W | 2.70 W | 2.68 W | 3.63 W | 3.21 W |
| `0xA0` | 5.20 W | 5.24 W | 5.32 W | 4.74 W | 2.36 W | 2.36 W | 3.03 W | 3.01 W | 3.63 W | 3.60 W |
| `0xA8` | 5.20 W | 5.24 W | 5.32 W | 5.32 W | 2.65 W | 2.65 W | 3.40 W | 3.37 W | 4.07 W | 3.60 W |
| `0xB0` | 5.20 W | 5.24 W | 6.69 W | 6.69 W | 2.98 W | 2.65 W | 3.81 W | 3.79 W | 4.56 W | 4.04 W |
| `0xB8` | 5.24 W | 5.24 W | 6.69 W | 6.69 W | 3.34 W | 2.98 W | 4.28 W | 3.79 W | 5.12 W | 4.53 W |
| `0xC0` | 5.24 W | 5.24 W | 6.69 W | 6.69 W | 3.34 W | 3.34 W | 4.80 W | 4.25 W | 5.75 W | 5.08 W |
| `0xC8` | 5.24 W | 5.24 W | 6.69 W | 6.69 W | 3.75 W | 3.75 W | 5.39 W | 4.77 W | 5.70 W | 5.70 W |
| `0xD0` | 5.24 W | 5.24 W | 6.69 W | 6.69 W | 4.20 W | 3.75 W | 5.39 W | 5.35 W | 6.40 W | 6.40 W |
| `0xD8` | 5.24 W | 5.24 W | 6.69 W | 6.69 W | 4.20 W | 4.20 W | 6.04 W | 6.00 W | 6.40 W | 6.40 W |
| `0xE0` | 5.24 W | 5.24 W | 7.51 W | 7.51 W | 4.72 W | 4.72 W | 6.04 W | 6.00 W | 7.18 W | 7.18 W |
| `0xE8` | 5.20 W | 5.24 W | 7.51 W | 7.51 W | 5.29 W | 5.29 W | 6.78 W | 6.73 W | 7.18 W | 7.18 W |
| `0xF0` | 5.20 W | 5.24 W | 7.51 W | 7.51 W | 5.94 W | 5.29 W | 6.78 W | 6.73 W | 7.18 W | 7.18 W |
| `0xF8` | 5.20 W | 5.24 W | 7.51 W | 7.51 W | 5.94 W | 5.94 W | 8.54 W | 8.47 W | 7.18 W | 8.06 W |
| `0xFF` | 5.20 W | 5.24 W | 7.51 W | 7.51 W | 5.94 W | 5.94 W | 8.54 W | 8.47 W | 7.18 W | 7.18 W |

</details>

<details><summary><b>Gain map, 144 MHz, bias 0x00</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | – | – | – | – | – | – | – | – |
| **1** | – | – | – | – | – | – | <1 mW | <1 mW |
| **2** | – | – | – | – | <1 mW | <1 mW | <1 mW | <1 mW |
| **3** | – | – | – | <1 mW | <1 mW | <1 mW | <1 mW | 1 mW |
| **4** | – | – | <1 mW | <1 mW | <1 mW | <1 mW | 2 mW | 1 mW |
| **5** | – | <1 mW | <1 mW | <1 mW | 1 mW | <1 mW | 1 mW | <1 mW |
| **6** | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW |
| **7** | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW |

</details>

<details><summary><b>Gain map, 151.82 MHz, bias 0x00</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | – | – | – | – | – | – | – | – |
| **1** | – | – | – | – | – | – | <1 mW | <1 mW |
| **2** | – | – | – | – | <1 mW | <1 mW | <1 mW | <1 mW |
| **3** | – | – | – | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW |
| **4** | – | – | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | 2 mW |
| **5** | – | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | 1 mW |
| **6** | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW |
| **7** | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW | <1 mW |

</details>

<details><summary><b>Gain map, 220 MHz, bias 0x00</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | – | – | – | – | – | – | <1 mW | 93 mW |
| **1** | – | 30 mW | – | – | 53 mW | 296 mW | 468 mW | 590 mW |
| **2** | – | – | <1 mW | 332 mW | 526 mW | 590 mW | 662 mW | 662 mW |
| **3** | <1 mW | 26 mW | 372 mW | 590 mW | 662 mW | 662 mW | 662 mW | 742 mW |
| **4** | 105 mW | 372 mW | 526 mW | 662 mW | 662 mW | 662 mW | 742 mW | 742 mW |
| **5** | 372 mW | 526 mW | 590 mW | 662 mW | 742 mW | 742 mW | 742 mW | 742 mW |
| **6** | 526 mW | 590 mW | 662 mW | 662 mW | 742 mW | 742 mW | 742 mW | 742 mW |
| **7** | 590 mW | 662 mW | 662 mW | 742 mW | 742 mW | 742 mW | 742 mW | 742 mW |

</details>

<details><summary><b>Gain map, 433 MHz, bias 0x00</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | – | – | – | – | – | – | – | – |
| **1** | – | – | – | – | – | – | <1 mW | 1 mW |
| **2** | – | – | – | – | <1 mW | 2 mW | 38 mW | 67 mW |
| **3** | – | – | – | <1 mW | 33 mW | 59 mW | 94 mW | 132 mW |
| **4** | – | – | <1 mW | 26 mW | 66 mW | 105 mW | 149 mW | 167 mW |
| **5** | – | <1 mW | 1 mW | 59 mW | 105 mW | 149 mW | 167 mW | 187 mW |
| **6** | <1 mW | <1 mW | 33 mW | 84 mW | 132 mW | 167 mW | 187 mW | 187 mW |
| **7** | <1 mW | 4 mW | 53 mW | 105 mW | 149 mW | 167 mW | 187 mW | 187 mW |

</details>

<details><summary><b>Gain map, 462 MHz, bias 0x00</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | – | – | – | – | – | – | – | – |
| **1** | – | – | – | – | – | – | <1 mW | <1 mW |
| **2** | – | – | – | – | <1 mW | <1 mW | 14 mW | 70 mW |
| **3** | – | – | – | <1 mW | 63 mW | 56 mW | 125 mW | 177 mW |
| **4** | – | – | <1 mW | 2 mW | 88 mW | 140 mW | 198 mW | 222 mW |
| **5** | – | <1 mW | <1 mW | 63 mW | 157 mW | 198 mW | 249 mW | 249 mW |
| **6** | – | <1 mW | 8 mW | 125 mW | 198 mW | 249 mW | 249 mW | 280 mW |
| **7** | <1 mW | <1 mW | 50 mW | 177 mW | 249 mW | 249 mW | 280 mW | 280 mW |

</details>

<details><summary><b>Gain map, 144 MHz, bias 0x80</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | <1 mW | 1 mW | 8 mW | 116 mW | 584 mW | 1.16 W | 1.85 W | 2.61 W |
| **1** | 165 mW | 328 mW | 825 mW | 1.65 W | 2.32 W | 2.32 W | 2.61 W | 2.93 W |
| **2** | 925 mW | 1.47 W | 2.07 W | 2.32 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W |
| **3** | 1.65 W | 2.32 W | 2.32 W | 2.93 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W |
| **4** | 2.32 W | 2.32 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W |
| **5** | 2.32 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W |
| **6** | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W |
| **7** | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W | 2.61 W |

</details>

<details><summary><b>Gain map, 151.82 MHz, bias 0x80</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | <1 mW | 1 mW | 9 mW | 133 mW | 592 mW | 1.33 W | 1.87 W | 2.10 W |
| **1** | 210 mW | 374 mW | 939 mW | 1.67 W | 2.10 W | 2.10 W | 2.36 W | 2.36 W |
| **2** | 1.18 W | 1.68 W | 1.87 W | 2.10 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W |
| **3** | 1.87 W | 2.10 W | 2.10 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W |
| **4** | 2.10 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W |
| **5** | 2.65 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W |
| **6** | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.65 W | 2.36 W | 2.36 W |
| **7** | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W | 2.36 W |

</details>

<details><summary><b>Gain map, 220 MHz, bias 0x80</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | 7 mW | 9 mW | 1.31 W | 585 mW | 928 mW | 1.04 W | 1.32 W | 1.32 W |
| **1** | 742 mW | 928 mW | 1.04 W | 1.17 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W |
| **2** | 1.04 W | 1.17 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W |
| **3** | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W |
| **4** | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W |
| **5** | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W |
| **6** | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W | 1.31 W |
| **7** | 1.31 W | 1.30 W | 1.30 W | 1.30 W | 1.30 W | 1.30 W | 1.30 W | 1.30 W |

</details>

<details><summary><b>Gain map, 433 MHz, bias 0x80</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | 17 mW | 15 mW | 33 mW | 187 mW | 745 mW | 1.18 W | 1.49 W | 1.49 W |
| **1** | 419 mW | 664 mW | 1.18 W | 1.49 W | 1.67 W | 1.87 W | 1.67 W | 1.87 W |
| **2** | 1.18 W | 1.32 W | 1.49 W | 1.67 W | 1.67 W | 1.87 W | 1.87 W | 1.67 W |
| **3** | 1.49 W | 1.87 W | 1.67 W | 1.67 W | 1.87 W | 1.67 W | 1.67 W | 1.67 W |
| **4** | 1.67 W | 1.67 W | 1.67 W | 1.87 W | 1.67 W | 1.67 W | 1.67 W | 1.67 W |
| **5** | 1.67 W | 1.67 W | 1.87 W | 1.87 W | 1.67 W | 1.67 W | 1.67 W | 1.49 W |
| **6** | 1.67 W | 1.87 W | 1.87 W | 1.67 W | 1.67 W | 1.67 W | 1.67 W | 1.49 W |
| **7** | 1.67 W | 1.87 W | 1.87 W | 1.67 W | 1.67 W | 1.67 W | 1.49 W | 1.49 W |

</details>

<details><summary><b>Gain map, 462 MHz, bias 0x80</b></summary>

| gain 1 \ gain 2 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **0** | 1 mW | 2 mW | 3 mW | 16 mW | 125 mW | 280 mW | 885 mW | 1.57 W |
| **1** | 35 mW | 88 mW | 222 mW | 789 mW | 1.57 W | 1.77 W | 1.98 W | 1.98 W |
| **2** | 249 mW | 626 mW | 1.25 W | 1.77 W | 1.98 W | 1.98 W | 1.98 W | 1.98 W |
| **3** | 885 mW | 1.40 W | 1.77 W | 1.98 W | 1.98 W | 1.98 W | 1.98 W | 1.98 W |
| **4** | 1.40 W | 1.77 W | 1.97 W | 1.97 W | 1.97 W | 1.97 W | 1.97 W | 1.97 W |
| **5** | 1.75 W | 1.97 W | 2.21 W | 1.97 W | 1.97 W | 1.97 W | 1.97 W | 1.97 W |
| **6** | 1.97 W | 1.97 W | 1.97 W | 1.97 W | 1.97 W | 1.97 W | 1.75 W | 1.75 W |
| **7** | 1.97 W | 1.97 W | 1.97 W | 1.97 W | 1.97 W | 1.75 W | 1.75 W | 1.75 W |

</details>
