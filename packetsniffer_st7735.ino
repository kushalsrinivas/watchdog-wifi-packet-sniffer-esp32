/* ESP32 WiFi Sniffer + ST7735 1.8" display (128x160)
   Optimized for smaller screen - Software SPI
   Wiring (software SPI):
     TFT VCC  -> 3.3V
     TFT GND  -> GND
     TFT SDA  -> GPIO 23   (MOSI for SW SPI)
     TFT SCK  -> GPIO 18   (SCLK for SW SPI)
     TFT CS   -> GPIO 5    (CS)
     TFT AO   -> GPIO 21   (DC / A0)
     TFT RST  -> GPIO 4    (RESET)
     TFT LED  -> 3.3V
*/

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

extern "C"
{
#include "esp_wifi.h"
#include "esp_system.h"
#include "esp_timer.h"
}

// ----- TFT pins (Software SPI) -----
#define TFT_CS 5
#define TFT_DC 21
#define TFT_RST 4
#define TFT_MOSI 23 // SDA on your display module
#define TFT_SCLK 18 // SCK on your display module

// Use software SPI constructor: (CS, DC, MOSI, SCLK, RST)
Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);

// ----- Data structures -----
struct SniffItem
{
    uint8_t type; // 0x80 beacon, 0x40 probe req
    int8_t rssi;
    uint8_t mac[6];
    uint8_t channel;
    uint32_t ts; // simple counter (ms)
};

static QueueHandle_t sniffQueue = NULL;

// LRU seen cache
#define CACHE_SIZE 64
struct Seen
{
    uint8_t mac[6];
    uint8_t type;
    uint32_t last_ts;
} seenCache[CACHE_SIZE];

// Rolling display buffer - reduced for smaller screen
#define LINES_ON_SCREEN 10 // fits better on 128 height
SniffItem displayBuffer[LINES_ON_SCREEN];

// Global channel tracking
volatile uint8_t currentChannel = 1;

// Safe small helper to compare MACs
static inline bool macEqual(const uint8_t *a, const uint8_t *b)
{
    for (int i = 0; i < 6; i++)
        if (a[i] != b[i])
            return false;
    return true;
}

bool seen_check_and_update(const uint8_t *mac, uint8_t type, uint32_t now_ms, uint32_t min_age_ms = 5000)
{
    for (int i = 0; i < CACHE_SIZE; i++)
    {
        if (macEqual(seenCache[i].mac, mac) && seenCache[i].type == type)
        {
            if (now_ms - seenCache[i].last_ts < min_age_ms)
                return false;
            seenCache[i].last_ts = now_ms;
            return true;
        }
    }
    for (int i = 0; i < CACHE_SIZE; i++)
    {
        bool empty = true;
        for (int j = 0; j < 6; j++)
            if (seenCache[i].mac[j] != 0)
            {
                empty = false;
                break;
            }
        if (empty)
        {
            memcpy(seenCache[i].mac, mac, 6);
            seenCache[i].type = type;
            seenCache[i].last_ts = now_ms;
            return true;
        }
    }
    int oldest = 0;
    uint32_t ot = seenCache[0].last_ts;
    for (int i = 1; i < CACHE_SIZE; i++)
        if (seenCache[i].last_ts < ot)
        {
            ot = seenCache[i].last_ts;
            oldest = i;
        }
    memcpy(seenCache[oldest].mac, mac, 6);
    seenCache[oldest].type = type;
    seenCache[oldest].last_ts = now_ms;
    return true;
}

// ----- Promiscuous callback -----
IRAM_ATTR void wifi_sniff_cb(void *buf, wifi_promiscuous_pkt_type_t type)
{
    if (type != WIFI_PKT_MGMT)
        return;
    wifi_promiscuous_pkt_t *p = (wifi_promiscuous_pkt_t *)buf;
    const uint8_t *payload = p->payload;
    if (!payload)
        return;

    uint8_t fc0 = payload[0];
    if (fc0 != 0x80 && fc0 != 0x40)
        return; // only beacon and probe req

    SniffItem item;
    item.type = fc0;
    item.rssi = p->rx_ctrl.rssi;
    item.channel = (uint8_t)currentChannel;
    // source MAC is payload + 10
    memcpy(item.mac, payload + 10, 6);
    item.ts = (uint32_t)(esp_timer_get_time() / 1000ULL); // ms since boot

    xQueueSendFromISR(sniffQueue, &item, NULL);
}

// ----- utility: Shortened MAC to string (last 4 octets only for space) -----
void macToStrShort(const uint8_t *mac, char *out)
{
    // Show last 4 octets only to save space
    sprintf(out, "..%02X:%02X:%02X:%02X",
            mac[2], mac[3], mac[4], mac[5]);
}

// draw one line on the display (compact format for small screen)
void drawLine(uint8_t lineIdx, const SniffItem &it)
{
    const int y = 12 + lineIdx * 11; // smaller line height (11px instead of 20)
    tft.fillRect(0, y, tft.width(), 11, ST77XX_BLACK);
    char macs[14];
    macToStrShort(it.mac, macs);
    char buf[32];
    const char *typ = (it.type == 0x80) ? "B" : "P"; // shortened: B=beacon, P=probe
    // Compact format: Type MAC RSSI CH
    snprintf(buf, sizeof(buf), "%s %s %ddB C%u", typ, macs, it.rssi, it.channel);
    tft.setCursor(2, y + 2);
    tft.setTextSize(1);
    tft.setTextColor(ST77XX_GREEN);
    tft.print(buf);
}

// ----- Matrix-style boot animation (adapted for ST7735) -----
void matrixBootAnimation()
{
    const int screenW = tft.width();
    const int screenH = tft.height();
    const int numColumns = 20; // fewer columns for smaller screen
    int columnY[numColumns];
    int columnSpeed[numColumns];

    // Initialize columns
    for (int i = 0; i < numColumns; i++)
    {
        columnY[i] = random(-screenH, 0);
        columnSpeed[i] = random(3, 8);
    }

    tft.fillScreen(ST77XX_BLACK);
    tft.setTextSize(1);

    // Matrix rain effect - run for ~1.5 seconds (shorter for smaller screen)
    unsigned long startTime = millis();
    while (millis() - startTime < 1500)
    {
        // Draw falling characters
        for (int i = 0; i < numColumns; i++)
        {
            int x = (i * screenW) / numColumns;

            // Draw bright green char at head
            tft.setTextColor(ST77XX_WHITE);
            tft.setCursor(x, columnY[i]);
            tft.write(random(33, 126)); // random ASCII

            // Draw fading trail (shorter for small screen)
            for (int trail = 1; trail < 5; trail++)
            {
                int ty = columnY[i] - (trail * 8);
                if (ty >= 0 && ty < screenH)
                {
                    uint16_t fadeColor = tft.color565(0, 255 - (trail * 50), 0);
                    tft.setTextColor(fadeColor);
                    tft.setCursor(x, ty);
                    tft.write(random(33, 126));
                }
            }

            // Move column down
            columnY[i] += columnSpeed[i];
            if (columnY[i] > screenH)
            {
                columnY[i] = random(-50, 0);
                columnSpeed[i] = random(3, 8);
            }
        }
        delay(40);
    }

    // Fade to black
    for (int fade = 0; fade < 3; fade++)
    {
        tft.fillScreen(ST77XX_BLACK);
        delay(100);
    }

    // Display WATCHDOG V1 logo (adapted for smaller screen)
    tft.fillScreen(ST77XX_BLACK);

    // Title: WATCHDOG (smaller text)
    tft.setTextSize(2);
    tft.setTextColor(ST77XX_GREEN);

    // Glitch effect - flash a few times
    for (int i = 0; i < 3; i++)
    {
        tft.setCursor(20, screenH / 2 - 30);
        tft.print("WATCHDOG");
        delay(80);
        tft.fillRect(20, screenH / 2 - 30, 120, 16, ST77XX_BLACK);
        delay(40);
    }

    tft.setCursor(20, screenH / 2 - 30);
    tft.setTextColor(ST77XX_GREEN);
    tft.print("WATCHDOG");

    // Version with cyan accent
    tft.setTextSize(1);
    tft.setTextColor(ST77XX_CYAN);
    tft.setCursor(75, screenH / 2 - 10);
    tft.print("V1");

    // Subtitle
    tft.setTextSize(1);
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(25, screenH / 2 + 5);
    tft.print("WiFi Sniffer");

    // Boot sequence text (compact)
    delay(600);
    tft.setTextColor(ST77XX_GREEN);
    int bootY = screenH / 2 + 20;

    const char *bootMsgs[] = {
        "> Init ESP32...",
        "> WiFi ready...",
        "> Promisc mode...",
        "> Scanner up."};

    for (int i = 0; i < 4; i++)
    {
        tft.setCursor(5, bootY);
        tft.print(bootMsgs[i]);
        bootY += 10;
        delay(150);
    }

    delay(400);
    tft.fillScreen(ST77XX_BLACK);
}

// ----- set channel helper -----
void setSnifferChannel(uint8_t ch)
{
    if (ch < 1)
        ch = 1;
    if (ch > 13)
        ch = 13;
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    currentChannel = ch;
}

// ----- Setup and main loop -----
void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("WiFi Sniffer (ST7735, 128x160) starting");

    memset(seenCache, 0, sizeof(seenCache));
    memset(displayBuffer, 0, sizeof(displayBuffer));

    // TFT init for ST7735
    tft.initR(INITR_BLACKTAB); // Use INITR_BLACKTAB, INITR_REDTAB, or INITR_GREENTAB based on your display
    tft.setRotation(1);         // Landscape mode (160x128 after rotation)
    tft.setTextWrap(false);

    Serial.print("Screen dimensions: ");
    Serial.print(tft.width());
    Serial.print(" x ");
    Serial.println(tft.height());

    // Show Matrix boot animation
    matrixBootAnimation();

    sniffQueue = xQueueCreate(64, sizeof(SniffItem));
    if (!sniffQueue)
    {
        Serial.println("Queue fail");
        tft.fillScreen(ST77XX_BLACK);
        tft.setCursor(10, 50);
        tft.setTextColor(ST77XX_RED);
        tft.print("ERROR: Queue fail");
        while (1)
            delay(1000);
    }

    // WiFi init (null mode)
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_wifi_set_mode(WIFI_MODE_NULL);
    esp_wifi_start();

    // Promiscuous filter: management frames only
    wifi_promiscuous_filter_t filt;
    filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
    esp_wifi_set_promiscuous_filter(&filt);

    // callback & enable
    esp_wifi_set_promiscuous_rx_cb(&wifi_sniff_cb);
    esp_wifi_set_promiscuous(true);

    // start on channel 1
    setSnifferChannel(1);

    Serial.println("Sniffer started");
}

// channel hopping state
uint8_t hopChannel = 1;
unsigned long lastHop = 0;
const unsigned long HOP_MS = 200; // tune 100-500

void loop()
{
    // channel hop
    unsigned long now = millis();
    if (now - lastHop >= HOP_MS)
    {
        hopChannel++;
        if (hopChannel > 13)
            hopChannel = 1;
        setSnifferChannel(hopChannel);
        lastHop = now;
        // show channel in header (compact format)
        tft.fillRect(0, 0, tft.width(), 10, ST77XX_BLACK);
        tft.setCursor(2, 2);
        tft.setTextSize(1);
        tft.setTextColor(ST77XX_YELLOW);
        tft.print("CH:");
        tft.print(hopChannel);
        tft.print(" | B=Beacon P=Probe");
    }

    // process queued sniff items
    SniffItem it;
    while (xQueueReceive(sniffQueue, &it, 0) == pdTRUE)
    {
        // dedupe short term
        if (!seen_check_and_update(it.mac, it.type, it.ts, 5000))
        {
            continue;
        }
        // push into rolling buffer (most recent top)
        for (int i = LINES_ON_SCREEN - 1; i > 0; --i)
            displayBuffer[i] = displayBuffer[i - 1];
        displayBuffer[0] = it;

        // redraw lines
        for (uint8_t i = 0; i < LINES_ON_SCREEN; i++)
        {
            drawLine(i, displayBuffer[i]);
        }
    }

    delay(10);
}

