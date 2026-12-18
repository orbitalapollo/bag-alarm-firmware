# bag-alarm-firmware
Proof-of-concept firmware for an out-of-autoclave vacuum bag alarm. ESP32-POE-ISO reads a 4-20mA vacuum transducer via ADS1115, sounds a buzzer and switches a valve when a bag pop is detected.

## Bench test 01 (current firmware)

`src/main.cpp` is a bench test only. It does **not** run the alarm yet.

| What | Pin | What the firmware does |
|---|---|---|
| Buzzer | GPIO14 (UEXT pin 9) | Driven **LOW (off)** as the first thing at power-up. Sounds only while you hold BUT1. |
| Valve MOSFET (DFR0457) | GPIO4 (UEXT pin 3) | Held **LOW (off)** the whole time. Never switched on. |
| ADS1115 ADC | SDA GPIO13, SCL GPIO16, address 0x48 | Scans the I2C bus at start-up, then reads input A0 twice a second. |
| Pressure sensor | ADS1115 A0, across the 150 ohm resistor | Prints volts, loop mA and bar gauge. |
| BUT1 (arm button) | GPIO34 (input only) | Hold it to test the buzzer. |

```mermaid
flowchart LR
    A["Power up / RST1"] --> B["Buzzer OFF<br/>Valve OFF"]
    B --> C["I2C scan<br/>find ADS1115"]
    C --> D["Every 0.5 s:<br/>read A0, print V / mA / bar"]
    D --> D
    E["Hold BUT1"] -.-> F["Buzzer ON while held"]
```

## How to use it in VS Code

You only need to do step 0 once.

**0. Install PlatformIO.** In VS Code, open Extensions (the four-squares icon on the left), search **PlatformIO IDE**, click Install, then restart VS Code when it asks.

**1. Get the latest code.** Click the circular-arrows **Sync** button at the bottom-left, next to the branch name `main`. (Or: Source Control on the left, the `...` menu, **Pull**.)

**2. Build.** The first build downloads the ESP32 tools and takes several minutes. Later builds take seconds. Use the buttons on the blue bar at the bottom of VS Code:

```
 ┌──────────────────────────────────────────────────────────────┐
 │  main ⟳   ...   🏠   ✓    →    🗑    🧪    🔌    >_           │
 └──────────────────────────────────────────────────────────────┘
                  Home Build Upload Clean Test Monitor Terminal
```

Click **✓ (Build)**. The terminal ends with `[SUCCESS]`.

**3. Upload.** Plug the board into the laptop with the USB cable, then click **→ (Upload)**. It finds the board by itself. It ends with `[SUCCESS]` and the buzzer goes quiet.

**4. Watch the readings.** Click **🔌 (Serial Monitor)**. Press **RST1** on the board to see the start-up messages from the beginning. To stop the monitor, click in the terminal and press `Ctrl+C`. Close the monitor before you upload again.

The same four actions are also in the PlatformIO panel (the ant-head icon on the left) under **Project Tasks > bench > General**.

## What you should see

```
==============================================
 OoA bag alarm PoC - bench test 01
 Buzzer OFF (GPIO14 LOW)   Valve OFF (GPIO4 LOW)
 Hold BUT1 to test the buzzer. Press RST1 to restart.
==============================================
I2C scan (SDA GPIO13, SCL GPIO16):
  device at 0x48  <- ADS1115
ADS1115 OK at 0x48, gain 1 (+/-4.096 V)

   time | ADC        | A0 volts |  loop mA |  pressure    | BUT1     | status
   2.0s | OK (0x48)  |  1.800 V | 12.00 mA | +0.000 bar g | released | loop OK
   2.5s | OK (0x48)  |  1.801 V | 12.01 mA | +0.001 bar g | released | loop OK
```

Readings to expect (sensor is -1 to +1 bar g over 4 to 20 mA, into 150 ohm):

| Situation | A0 volts | Loop mA | Pressure | Status |
|---|---|---|---|---|
| 24 V off, or sensor unplugged | about 0 | about 0 | (ignore) | LOOP OPEN? |
| Sensor open to air | 1.80 | 12.0 | 0.00 bar g (±0.02) | loop OK |
| Typical bag vacuum | 0.75 | 4.8 | -0.90 bar g | loop OK |
| Full vacuum | 0.60 | 4.0 | -1.00 bar g | loop OK |

**Power order:** plug in USB first, then switch on 24 V. Switch 24 V off first, then unplug USB. This protects the ADC input until a series resistor is fitted at A0.

## If something is wrong

| What you see | Likely cause | What to do |
|---|---|---|
| Short chirp from the buzzer at power-up or reset | Normal. The ESP32 wiggles GPIO14 while it boots, before the firmware takes over. | Nothing for now. The final build will move the buzzer to a quieter pin. |
| Buzzer still sounds all the time after upload, and the monitor shows the banner | Buzzer + is not on GPIO14 | Check the buzzer + wire is on UEXT **pin 9**, not pin 1 (3V3). |
| Upload says the port is busy or access denied | The serial monitor (or Arduino IDE) has the port open | Close the monitor (`Ctrl+C` in its terminal) and any Arduino IDE window, then upload again. |
| Upload cannot find the board at all | USB-serial driver missing, or a charge-only USB cable | Install the CH340 driver (linked from the Olimex ESP32-POE-ISO page). Try another cable. |
| Upload says `Failed to connect to ESP32` | Upload too fast for the USB chip | Add the line `upload_speed = 115200` under `[env:bench]` in `platformio.ini` and try again. |
| `ADC NOT FOUND` | I2C wiring | Check SDA to GPIO13 (UEXT 6), SCL to GPIO16 (UEXT 5), 3V3 and GND at the ADC board, and the ADDR switch at 0x48. It retries by itself. |
| `LOOP OPEN?` with 24 V on | Loop wiring | Check 24 V+ to sensor pin 1, sensor pin 2 to A0 and the 150 ohm, 150 ohm to 0 V. |
| First build fails while downloading | Work network blocks PlatformIO's download site | Try on another network, or ask IT to allow `*.platformio.org`. |

## Project files

| File | What it is |
|---|---|
| `platformio.ini` | Board, libraries and serial speed. You should not need to change it. |
| `src/main.cpp` | The firmware. Pin numbers and sensor scaling are at the top. |
| `.vscode/extensions.json` | Makes VS Code offer to install PlatformIO. |
