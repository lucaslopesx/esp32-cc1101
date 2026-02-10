#ifndef CONFIG_H
#define CONFIG_H

// CC1101 SPI Pins
#ifndef CC1101_SPI_SCK
#define CC1101_SPI_SCK  17
#endif

#ifndef CC1101_SPI_MISO
#define CC1101_SPI_MISO 8
#endif

#ifndef CC1101_SPI_MOSI
#define CC1101_SPI_MOSI 18
#endif

#ifndef CC1101_SPI_CS
#define CC1101_SPI_CS   16
#endif

// CC1101 GDO Pins
#ifndef CC1101_GDO0
#define CC1101_GDO0     15  // TX data in direct mode
#endif

#ifndef CC1101_GDO2
#define CC1101_GDO2     5   // RX data in direct mode
#endif

// RF Configuration
#define RF_FREQUENCY    433.92  // MHz
#define RF_BANDWIDTH    135.0   // kHz
#define RF_POWER        10      // dBm

// Signal Capture Configuration
#define MAX_SIGNAL_TIMINGS  512
#define MIN_PULSE_US        50      // Ignore noise below 50us
#define MAX_PULSE_US        20000   // Max valid pulse 20ms
#define SIGNAL_TIMEOUT_US   50000   // 50ms = end of signal

// Signal Replay Configuration
#define REPLAY_REPETITIONS  3
#define REPLAY_GAP_MS       10

// WiFi Configuration
#define ENABLE_WIFI_API      0
#define WIFI_STA_SSID        "Lucas Lopes"
#define WIFI_STA_PASSWORD    "lucas091"
#define WIFI_CONNECT_TIMEOUT_MS 15000
#define WIFI_RECONNECT_INTERVAL_MS 30000
#define WIFI_AP_FALLBACK_ENABLED 0

#define WIFI_AP_SSID        "RF-Capture"
#define WIFI_AP_PASSWORD    "rfcapture123"
#define WIFI_HOSTNAME       "rf-capture"

// Web Server
#define WEB_SERVER_PORT     80

#endif // CONFIG_H
