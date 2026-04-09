# HomeKit Servo Button

An ESP32 project that creates a HomeKit switch to control a servo motor, allowing you to physically press buttons via Apple Home.

## Hardware Requirements

- ESP32 board
- SG90 or similar servo motor
- 5V power supply (servos can draw significant current)
- Physical button to press (the target)

## Wiring

| Servo Wire | Connection |
|------------|------------|
| Brown/Black (GND) | GND |
| Red (VCC) | 5V (external power recommended) |
| Orange/Yellow (Signal) | GPIO 13 (configurable) |

**Important:** Share GND between ESP32 and servo power supply!

## Configuration

Edit `main/app_main.c` to adjust:

```c
#define SERVO_GPIO          GPIO_NUM_13  // Change GPIO pin
#define SERVO_ANGLE_REST    0            // Rest angle (0-180°)
#define SERVO_ANGLE_PRESS   90           // Press angle (0-180°)
#define SERVO_PRESS_MS      300          // Press duration in ms
```

## Build & Flash

```bash
# Set up ESP-IDF environment
. $IDF_PATH/export.sh

# Build
idf.py build

# Flash (replace PORT with your serial port)
idf.py -p PORT flash monitor
```

## HomeKit Setup

1. Open the Home app on iOS
2. Tap + → Add Accessory
3. Select "More options..." 
4. Find "Servo Button"
5. Enter pairing code: `111-22-333`

## How It Works

When you toggle the switch ON in HomeKit:
1. Servo rotates from rest position to press position
2. Holds for the configured duration
3. Returns to rest position
4. Switch auto-resets to OFF (momentary behavior)

## Customizing for Your Button

1. Mount the servo so its horn can reach your target button
2. Adjust `SERVO_ANGLE_REST` for the position where it's not touching
3. Adjust `SERVO_ANGLE_PRESS` for the position that presses the button
4. Adjust `SERVO_PRESS_MS` if you need a longer/shorter press

