# Train_generator

An Arduino Uno based pulse train generator for experiments. The code needs the
[DFRobot LCD keypad shield](https://wiki.dfrobot.com/LCD_KeyPad_Shield_For_Arduino_SKU__DFR0009).

A *pulse* is a single output pulse. A *train* is a burst of pulses. A run is a delay,
followed by a number of trains.

Run (a train starts every train cycle):

```
|-- delay --|- train 1 -|------ wait ------|- train 2 -|------ wait ------| ...
            |<--------- train cycle ------>|
```

Train (N pulses, one every pulse cycle):

```
   ___       ___       ___
__|   |_____|   |_____|   |__
  |<->|
  width
  |<-cycle->|
```

There are two versions. Open the folder in the Arduino IDE and upload the `.ino` (board: Arduino Uno). Below are the default values and the allowed range, which users can change via the key pad.

| Setting | `Trainbox_fullcontrol` default | min | max | `Trainbox_fullcontrol_opto_RNG` default | min | max |
|---|---|---|---|---|---|---|
| Pulse width | 150 ms | 50 ms | 65,535 ms | 10 ms | 10 ms | 65,535 ms |
| Pulse cycle | 300 ms | 50 ms | 65,535 ms | 50 ms (20 Hz) | 10 ms | 65,535 ms |
| Pulses per train | 5 | 1 | 255 | 40 (2 s) | 1 | 255 |
| Train cycle | 60 s | 1 s | ~49 days | 120 s + random 0 to 10 s | 1 s | ~49 days |
| Number of trains | 15 | 1 | 255 | 15 | 1 | 65,535 |
| Train delay | 120 s | 0 s | ~49 days | 120 s + random 0 to 10 s | 0 s | ~49 days |
| RNG window | no RNG | | | 10 s | 0 s | ~49 days |

Step sizes: pulse width and pulse cycle change by 50 ms (`Trainbox_fullcontrol`) or 10 ms
(`Trainbox_fullcontrol_opto_RNG`). Pulses per train and number of trains change by 1. Train cycle and
train delay change by 1 s below 10 s and by 10 s above that. The RNG window changes by 1 s.

| | `Trainbox_fullcontrol` | `Trainbox_fullcontrol_opto_RNG` |
|---|---|---|
| Pulse output | **D2** | **A5** |
| Train-start sync (5 ms pulse) | A5 | A4 |
| Train-long signal (high for the whole train) | A4 | not available |
| Random jitter | no | yes, window is set in the menu |
| Abort a run with select | only after "Train DONE" | any time |

The on-board LED (D13) follows the pulses in both versions.

## Keypad

| Button | Action |
|---|---|
| Up / Down | Previous / next menu page |
| Right / Left | Increase / decrease the value on the page |
| Hold Select 2 s | Start a run (from any page) |

Menu pages: pulse width, pulse cycle, pulses per train, train cycle, number of trains,
train delay, (RNG window, RNG version only), and a summary page.

Summary page (RNG version):

```
P40x10/50 +10      P<pulses>x<width>/<cycle> +<RNG window, s>
T15x120 D120       T<trains>x<train cycle, s> D<delay, s>
```

While running, the top row shows the remaining pulses and trains and the elapsed/total time
(`R12/127`, or `D5/127` during the delay). An `H` in the bottom-right corner means the
select hold is registering.

## Trainbox_fullcontrol

The original full-control version. The delay is exact and the trains are strictly periodic.
After "Train DONE", hold Select 2 s to reset to the menu. The pulse timing uses `millis()`
in the main loop, so the LCD refresh can delay a pulse edge by about 2 ms.
The compiled `.hex` files (with and without bootloader) are included.

## Trainbox_fullcontrol_opto_RNG

For experiments that need unpredictable timing.

- **RNG:** a random time, uniform from 0 to the *RNG window* (default 10 s, adjustable in
  1 s steps, 0 turns it off), is added to the train delay once per run and to the train
  cycle before every train. The menu edits the base values, so a 120 s delay actually runs
  120 to 130 s. The screen shows the total.
- **Seeding:** the generator is seeded at the start of every run from noise on floating
  pin **A3**, so keep A3 unconnected. Every run has a different schedule.
- **Timing:** pulse times use `micros()` on a fixed schedule, so the pulses do not drift. The
  LCD is only refreshed when no pulse edge or train start is within 5 ms.
- **Abort:** hold Select 2 s during a delay or train to stop it and return to the menu. Each
  hold does one action, so release Select before starting again.
- **Locked while running:** settings can only be edited while idle.
- **Limits:** pulses per train max 255. Keep the pulse width below the pulse cycle.

## Pins

| Pin | `Trainbox_fullcontrol` | `Trainbox_fullcontrol_opto_RNG` |
|---|---|---|
| D2 | pulse output | unused |
| A5 | train-start sync | pulse output |
| A4 | train-long | train-start sync |
| A3 | unused | RNG seed (leave floating) |
| A0 | keypad | keypad |
| D4 to D9 | LCD | LCD |
| D13 | LED | LED |