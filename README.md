# StopMyBru

StopMyBru is an ESP32-based relay module that integrates with WeighMyBru to automatically cut the brew pump when your target weight is reached during espresso brewing.

## Features

- **ESP-NOW Communication**: Wireless communication with WeighMyBru for real-time weight monitoring
- **Automatic Pump Control**: Relay-based pump cutoff when target weight is achieved  
- **Web Interface**: Configuration and status monitoring via built-in web server
- **Pairing System**: Simple pairing process with WeighMyBru devices
- **Configurable Setpoints**: Adjustable target weights for different brew recipes

## Hardware Requirements

- ESP32 development board
- Relay module (compatible with ESP32 GPIO)
- Power supply
- Optional: Enclosure hardware

## Communication Protocol

StopMyBru uses a custom ESP-NOW protocol to communicate with WeighMyBru:

- **Pairing**: Discovery and secure pairing between devices
- **Weight Updates**: Real-time weight streaming at 50ms intervals  
- **Relay Control**: Timer start/stop commands from WeighMyBru
- **Configuration**: Setpoint and operational parameter updates
- **Status Monitoring**: Heartbeat and status reporting

## Getting Started

1. Flash the firmware to your ESP32
2. Configure WiFi settings via the web interface
3. Pair with your WeighMyBru device
4. Set your desired target weight
5. Start brewing - the relay will automatically cut the pump at target weight

## Project Structure

```
├── src/
│   └── SmbComms.cpp          # ESP-NOW communication implementation
├── include/
│   ├── SmbComms.h            # Communication class headers  
│   └── espnow_protocol.h     # ESP-NOW protocol definitions
├── data/
│   └── smb.html              # Web interface for configuration
└── platformio.ini            # PlatformIO configuration
```

## Integration

This project is designed to work with [WeighMyBru²](https://github.com/031devstudios/weighmybru2) - a smart scale for espresso brewing that provides real-time weight measurements during extraction.

## License

[Add your license here]