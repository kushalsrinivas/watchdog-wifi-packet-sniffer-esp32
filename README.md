# WiFi Packet Sniffer for ESP32 - "WATCHDOG"

A powerful WiFi packet sniffer that captures and displays WiFi management frames (beacons and probe requests) in real-time with a cyberpunk interface. Educational tool for learning about WiFi protocols and network analysis.

## 📋 Overview

This project turns your ESP32 into a WiFi packet sniffer that:
- Captures WiFi beacon frames (from Access Points)
- Captures probe request frames (from devices searching for networks)
- Displays MAC addresses, signal strength (RSSI), and channel information
- Automatically hops through WiFi channels (1-13)
- Features a Matrix-style "WATCHDOG V1" interface
- Provides real-time packet monitoring
- Deduplicates repeated frames for cleaner display

Perfect for:
- Learning WiFi protocols (802.11)
- Network monitoring and analysis
- Understanding wireless communication
- Educational security research
- WiFi site surveys
- Device presence detection

## ✨ Features

### Core Functionality
- **Promiscuous Mode**: Captures all WiFi frames in range
- **Management Frame Filtering**: Focuses on beacons and probe requests
- **Channel Hopping**: Automatically scans channels 1-13 (2.4GHz)
- **Frame Deduplication**: Smart caching prevents repeated frame display
- **Real-time Display**: Live packet stream on TFT display
- **Rolling Buffer**: Shows last 8-10 captured frames

### Visual Features
- **Matrix Rain Boot Animation**: Cyberpunk-style startup
- **"WATCHDOG V1" Logo**: Glitch effect branding
- **Color-Coded Display**: Green text on black background
- **Channel Indicator**: Shows current WiFi channel being scanned
- **Frame Type Labels**: 
  - "B" or "BEACON" for AP beacon frames
  - "P" or "PROBE" for device probe requests

### Technical Features
- **Software SPI**: Flexible GPIO pin configuration
- **Queue-Based**: ISR-safe packet handling
- **LRU Cache**: Efficient frame deduplication (64 entries)
- **Minimal Latency**: Fast packet processing
- **Two Display Options**: ILI9341 (320x240) or ST7735 (128x160)

## 🔧 Hardware Requirements

### Components
- **ESP32 Development Board** (ESP32-WROOM-32 or similar with WiFi)
- **TFT Display** (choose one):
  - **ILI9341** (2.4", 320x240) - More detailed display
  - **ST7735** (1.8", 128x160) - Compact, portable
- **Jumper wires**
- **Breadboard** (optional)
- **USB cable** for power and programming

### Wiring Diagrams

#### For ILI9341 Display (Software SPI)
```
ILI9341 Display → ESP32
─────────────────────────
VCC    → 3.3V
GND    → GND
MOSI   → GPIO 23
SCK    → GPIO 18
CS     → GPIO 5
DC     → GPIO 21
RST    → GPIO 4
LED    → 3.3V (backlight)
```

#### For ST7735 Display (Software SPI)
```
ST7735 Display → ESP32
─────────────────────────
VCC    → 3.3V
GND    → GND
SDA    → GPIO 23  (MOSI)
SCK    → GPIO 18  (SCLK)
CS     → GPIO 5
AO/DC  → GPIO 21
RST    → GPIO 4
LED    → 3.3V (backlight)
```

**⚠️ Important**: Use 3.3V only! ESP32 is NOT 5V tolerant.

## 💻 Software Requirements

### Arduino IDE Setup

1. **Install ESP32 Board Support**
   - Open Arduino IDE → `File` → `Preferences`
   - Add to "Additional Board Manager URLs":
     ```
     https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
     ```
   - Go to `Tools` → `Board` → `Board Manager`
   - Search "ESP32" and install "esp32 by Espressif Systems"

2. **Install Required Libraries**
   
   Via `Sketch` → `Include Library` → `Manage Libraries`:
   - **Adafruit GFX Library** (by Adafruit)
   - **Adafruit ILI9341** (by Adafruit) - for ILI9341 display
   - **Adafruit ST7735 and ST7789 Library** (by Adafruit) - for ST7735 display

### Board Configuration
- **Board**: ESP32 Dev Module
- **Upload Speed**: 921600
- **Flash Frequency**: 80MHz
- **Flash Size**: 4MB
- **Partition Scheme**: Default
- **Port**: Select your ESP32 COM port

## 📦 Installation

### Choose Your Display Version

1. **For ILI9341 Display**: Open `packetsniffer.ino`
   - 320x240 resolution
   - 8 lines of packet display
   - Full MAC addresses shown
   - Detailed frame information

2. **For ST7735 Display**: Open `packetsniffer_st7735.ino`
   - 160x128 resolution (landscape)
   - 10 lines of packet display
   - Shortened MAC addresses (last 4 octets)
   - Compact frame format

### Steps

1. **Wire Your Display**: Follow wiring diagram for your display type
2. **Open Appropriate Sketch** in Arduino IDE
3. **Select Board and Port**
4. **Click Upload**
5. **Watch** WiFi packets stream in real-time!

## 🎮 Usage

### Starting the Sniffer

1. Power on the ESP32
2. Watch the Matrix rain boot animation
3. See the "WATCHDOG V1" logo
4. Automatic channel scanning begins immediately

### Understanding the Display

#### ILI9341 Version (320x240)
```
CH 6
──────────────────────────────────
BEACON aa:bb:cc:dd:ee:ff -45 dB CH6 T12345
PROBE  11:22:33:44:55:66 -67 dB CH6 T12456
BEACON ff:ee:dd:cc:bb:aa -52 dB CH6 T12567
```

#### ST7735 Version (128x160)
```
CH:6 | B=Beacon P=Probe
──────────────────────
B ..cc:dd:ee:ff -45dB C6
P ..44:55:66:77 -67dB C6
```

### Display Information

**Frame Type**:
- **BEACON** or **B**: Beacon frame from Access Point
- **PROBE** or **P**: Probe request from client device

**MAC Address**:
- **ILI9341**: Full MAC address (XX:XX:XX:XX:XX:XX)
- **ST7735**: Last 4 octets only (..XX:XX:XX:XX) to save space

**RSSI**: 
- Signal strength in dBm
- Typical range: -30 dBm (very strong) to -90 dBm (very weak)
- Closer to 0 = stronger signal

**Channel**: 
- WiFi channel (1-13 for 2.4GHz)
- Changes every 200ms as sniffer hops
- Displayed at top of screen

**Timestamp**: 
- Milliseconds since boot
- Shows when frame was captured

## 🔍 Understanding WiFi Frames

### Beacon Frames (0x80)
**Sent by**: Access Points (routers, hotspots)
**Purpose**: Announce network presence
**Contains**:
- SSID (network name) - not shown in this version
- Supported data rates
- Security capabilities
- Channel information

**Broadcast Rate**: Typically 10-100 times per second per AP

### Probe Request Frames (0x40)
**Sent by**: Client devices (phones, laptops, IoT devices)
**Purpose**: Search for known networks
**Contains**:
- SSIDs of networks device is looking for (sometimes)
- Supported capabilities
- Device capabilities

**When Sent**:
- When device wakes from sleep
- When searching for WiFi networks
- Periodically when not connected

## 🔬 Technical Details

### WiFi Promiscuous Mode

The ESP32's WiFi is set to **promiscuous mode**, which means:
- Receives ALL WiFi frames in range
- Not just frames addressed to ESP32
- No association with any AP required
- Captures raw 802.11 frames

### Channel Hopping

```cpp
const unsigned long HOP_MS = 200;  // Hop every 200ms
```

- Cycles through channels 1-13 continuously
- Spends 200ms per channel
- Complete cycle through all channels: ~2.6 seconds
- Adjustable for different scan patterns

### Frame Deduplication

```cpp
#define CACHE_SIZE 64
#define MIN_AGE_MS 5000  // 5 seconds
```

- Caches last 64 seen frames (MAC + type)
- Won't show same frame if seen within 5 seconds
- Keeps display from flooding with repeats
- LRU (Least Recently Used) eviction policy

### Queue-Based Processing

- WiFi callback runs in IRAM (ISR context)
- Frames queued for processing in main loop
- Thread-safe FreeRTOS queue
- Prevents callback blocking

## ⚙️ Configuration & Customization

### Adjustable Parameters

#### Channel Hopping Speed
```cpp
const unsigned long HOP_MS = 200;  // milliseconds per channel

// Faster scanning (less time per channel)
const unsigned long HOP_MS = 100;  // 100ms per channel

// Slower scanning (more time per channel)
const unsigned long HOP_MS = 500;  // 500ms per channel
```

#### Deduplication Window
```cpp
// In seen_check_and_update() function
if (!seen_check_and_update(it.mac, it.type, it.ts, 5000))  // 5 second window

// Shorter window (more duplicates shown)
if (!seen_check_and_update(it.mac, it.type, it.ts, 2000))  // 2 seconds

// Longer window (fewer duplicates)
if (!seen_check_and_update(it.mac, it.type, it.ts, 10000))  // 10 seconds
```

#### Display Lines
```cpp
// ILI9341 version
#define LINES_ON_SCREEN 8  // Change to 10, 12, etc.

// ST7735 version
#define LINES_ON_SCREEN 10  // Change to 8, 12, etc.
```

#### Cache Size
```cpp
#define CACHE_SIZE 64  // Increase for more deduplication memory
```

### Focus on Specific Channel

To stop channel hopping and focus on one channel:

```cpp
void loop() {
    // Comment out channel hopping code
    // if (now - lastHop >= HOP_MS) { ... }
    
    // Set to specific channel once
    setSnifferChannel(6);  // Monitor channel 6 only
    
    // ... rest of code ...
}
```

## 🛠️ Troubleshooting

### No Packets Appearing
**Solutions**:
1. Move to area with WiFi activity
2. Check that WiFi routers/devices are nearby
3. Verify ESP32 antenna is not damaged
4. Ensure promiscuous mode initialized correctly
5. Check Serial Monitor for error messages

### Display Issues
See display troubleshooting in BLE Scanner README

### Too Many/Few Packets
**Adjust deduplication**:
```cpp
// Show more packets
if (!seen_check_and_update(it.mac, it.type, it.ts, 1000))  // 1 second

// Show fewer packets
if (!seen_check_and_update(it.mac, it.type, it.ts, 15000))  // 15 seconds
```

### Packet Capture Misses Frames
- Normal behavior - can't capture all frames
- Some frames are very short-lived
- Channel hopping means not always on right channel
- Increase time per channel or focus on specific channel

### ESP32 Crashes/Reboots
**Possible causes**:
1. Queue overflow (too many packets)
2. Stack overflow in callback
3. Power supply issues

**Solutions**:
```cpp
// Increase queue size
sniffQueue = xQueueCreate(128, sizeof(SniffItem));  // From 64 to 128

// Filter more aggressively in callback
// Reduce processing in ISR context
```

## 📚 Understanding 802.11 Frames

### Frame Type Field
```
Frame Control (2 bytes)
├── Protocol Version (2 bits)
├── Type (2 bits)
│   ├── 00: Management
│   ├── 01: Control
│   ├── 10: Data
│   └── 11: Reserved
└── Subtype (4 bits)
    ├── 0x80: Beacon (Management, subtype 8)
    ├── 0x40: Probe Request (Management, subtype 4)
    └── ...
```

### MAC Address Fields
```
802.11 Frame Header
├── Address 1: Destination
├── Address 2: Source (transmitter)
├── Address 3: BSSID (AP address)
└── Address 4: (optional, for WDS)
```

This sniffer shows **Address 2** (source/transmitter).

## 🎯 Use Cases

### Network Analysis
- Identify all APs in area
- Measure signal strength (site survey)
- Detect rogue access points
- Monitor channel congestion
- Find hidden networks (via probe requests)

### Security Research (Authorized)
- Audit your own network
- Test WiFi security configurations
- Identify vulnerable protocols
- Monitor for suspicious activity

### Educational
- Learn 802.11 protocol
- Understand WiFi communication
- Study frame structures
- Analyze network behavior

### IoT Development
- Test WiFi device behavior
- Debug connectivity issues
- Monitor power-saving modes
- Analyze roaming behavior

## ⚠️ Legal and Ethical Use

### ✅ Appropriate Uses
- Monitoring your own networks
- Educational purposes with permission
- Authorized security testing
- Personal learning and experimentation

### ❌ Inappropriate Uses
- Monitoring private networks without authorization
- Collecting personal data from WiFi traffic
- Tracking individuals
- Intercepting communications
- Any use violating privacy laws

**Important**: This tool captures only management frames (beacons and probe requests), not actual data traffic. However, even passive monitoring may be restricted in some jurisdictions. Always follow local laws.

## 📊 Performance

### Specifications
- **Capture Rate**: Hundreds of frames per second (limited by display)
- **Channel Hop Rate**: 5 channels per second (200ms each)
- **Deduplication**: 64-frame LRU cache
- **Memory Usage**: ~10KB RAM
- **Queue Depth**: 64 packets

### Optimization
- Minimal processing in WiFi callback
- Queue-based architecture
- Efficient MAC comparison
- Partial screen updates only

## 🚀 Future Enhancements

Potential additions:
- [ ] SSID extraction and display
- [ ] Data frame capture (with encryption awareness)
- [ ] PCAP export for Wireshark
- [ ] SD card logging
- [ ] Channel usage statistics
- [ ] Manufacturer lookup (OUI database)
- [ ] Deauthentication frame detection
- [ ] Probe request SSID list
- [ ] Web interface for remote viewing
- [ ] GPS coordinates (wardriving)

## 📖 WiFi Protocol Resources

### Standards
- [IEEE 802.11 Standard](https://www.ieee802.org/11/)
- [WiFi Alliance](https://www.wi-fi.org/)

### Learning
- [Wireshark WiFi Analysis](https://wiki.wireshark.org/WiFi)
- [802.11 Frame Types](https://en.wikipedia.org/wiki/802.11_Frame_Types_and_Formats)
- [ESP32 WiFi Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/network/esp_wifi.html)

### Tools
- **Wireshark**: Professional packet analyzer
- **Aircrack-ng**: WiFi security auditing suite
- **Kismet**: Wireless network detector

## 📝 Version History

- **V1.0 "WATCHDOG"**: Initial packet sniffer implementation
  - Beacon and probe request capture
  - Channel hopping (1-13)
  - Frame deduplication
  - Dual display support (ILI9341 & ST7735)
  - Matrix boot animation

## 📄 License

This project is provided for educational purposes. Use responsibly and legally.

## 🙏 Credits

Built using:
- ESP32 Arduino Core by Espressif
- Adafruit GFX and display libraries
- Inspired by Wireshark, Kismet, and various WiFi tools

---

**Remember**: Use this tool ethically and legally. Passive monitoring may still be restricted in some areas. 🛡️📡

