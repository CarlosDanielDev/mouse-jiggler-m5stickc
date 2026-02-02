# M5StickC Mouse Jiggler

A Bluetooth mouse jiggler application for the M5StickC that prevents your computer from going to sleep.

## Features

- **Configurable Interval**: Choose from preset intervals (5s, 10s, 30s, 1m, 2m, 5m)
- **Start/Stop Control**: Easy control with physical buttons
- **BLE HID**: Works as a Bluetooth mouse - no software installation needed on the host
- **Main Menu**: Simple navigation interface
- **Power Off**: Clean quit option

## Hardware Requirements

- M5StickC or M5StickC Plus
- USB-C cable for programming and power

## Controls

- **Button A** (front button): Select/Confirm
- **Button B** (side button): Navigate menu
- **Power Button** (hold): Hardware power off

## Menu Navigation

### Main Menu

1. **Set Interval**: Configure jiggle interval
2. **Start Jiggler**: Begin mouse movement
3. **Quit**: Power off the device

### Running Mode

- Shows current interval
- Countdown to next jiggle
- BLE connection status
- Press Button A to stop and return to main menu

## Building and Flashing

### Prerequisites

- [PlatformIO](https://platformio.org/) installed
- Or use PlatformIO extension in VS Code

### Build and Upload

```bash
# Build the project
pio run

# Upload to M5StickC
pio run --target upload

# Monitor serial output
pio run --target monitor
```

### Using VS Code

1. Open this folder in VS Code
2. Install PlatformIO extension
3. Click "Upload" in the PlatformIO toolbar
4. Click "Monitor" to view serial output

## Usage

1. **Power on** the M5StickC
2. Wait for BLE initialization
3. **Pair** the device with your computer (appears as "M5StickC Jiggler")
4. Use **Button B** to navigate the menu
5. Use **Button A** to select options
6. Set your desired interval
7. Start the jiggler
8. The device will move the mouse cursor slightly at the configured interval

## How It Works

The device uses BLE HID (Bluetooth Low Energy Human Interface Device) protocol to emulate a mouse. Every interval period, it sends a small movement command (1 pixel) and immediately returns to the original position. This is subtle enough to prevent sleep while not interfering with normal use.

## License

MIT License
