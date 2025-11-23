/* ESP32 WiFi Sniffer + Adafruit ILI9341 display
   Pins (per your layout):
   MOSI -> 23
   SCLK -> 18
   CS   -> 5
   DC   -> 21
   RST  -> 4
   VCC  -> 3.3V
   GND  -> GND
*/

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

extern "C"
{
#include "esp_wifi.h"
#include "esp_system.h"
#include "esp_timer.h"
}

// ----- TFT pins -----
#define TFT_CS 5
#define TFT_DC 21
#define TFT_RST 4
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);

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

// LRU seen cache (same as before)
#define CACHE_SIZE 64
struct Seen
{
    uint8_t mac[6];
    uint8_t type;
    uint32_t last_ts;
} seenCache[CACHE_SIZE];

// Rolling display buffer
#define LINES_ON_SCREEN 8
SniffItem displayBuffer[LINES_ON_SCREEN];

// Global channel tracking (used because rx_ctrl may not provide channel)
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
// Keep this tiny: copy minimal fields, push to queue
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
    // Use global currentChannel because rx_ctrl may not have channel/antenna field in this SDK
    item.channel = (uint8_t)currentChannel;
    // source MAC is payload + 10
    memcpy(item.mac, payload + 10, 6);
    item.ts = (uint32_t)(esp_timer_get_time() / 1000ULL); // ms since boot

    xQueueSendFromISR(sniffQueue, &item, NULL);
}

// ----- utility: MAC to string -----
void macToStr(const uint8_t *mac, char *out)
{
    sprintf(out, "%02X:%02X:%02X:%02X:%02X:%02X",
            mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

// draw one line on the display
void drawLine(uint8_t lineIdx, const SniffItem &it)
{
    const int y = 20 + lineIdx * 20;
    tft.fillRect(0, y, tft.width(), 20, ILI9341_BLACK);
    char macs[18];
    macToStr(it.mac, macs);
    char buf[64];
    const char *typ = (it.type == 0x80) ? "BEACON" : "PROBE ";
    snprintf(buf, sizeof(buf), "%s %s %d dB CH%u T%lu", typ, macs, it.rssi, it.channel, (unsigned long)(it.ts % 100000));
    tft.setCursor(2, y);
    tft.print(buf);
}

// ----- Matrix-style boot animation -----
void matrixBootAnimation()
{
    const int screenW = tft.width();
    const int screenH = tft.height();
    const int numColumns = 40; // number of falling streams
    int columnY[numColumns];
    int columnSpeed[numColumns];

    // Initialize columns
    for (int i = 0; i < numColumns; i++)
    {
        columnY[i] = random(-screenH, 0);
        columnSpeed[i] = random(3, 8);
    }

    tft.fillScreen(ILI9341_BLACK);
    tft.setTextSize(1);

    // Matrix rain effect - run for ~2 seconds
    unsigned long startTime = millis();
    while (millis() - startTime < 2000)
    {
        // Draw falling characters
        for (int i = 0; i < numColumns; i++)
        {
            int x = (i * screenW) / numColumns;

            // Draw bright green char at head
            tft.setTextColor(ILI9341_WHITE);
            tft.setCursor(x, columnY[i]);
            tft.write(random(33, 126)); // random ASCII

            // Draw fading trail
            for (int trail = 1; trail < 8; trail++)
            {
                int ty = columnY[i] - (trail * 8);
                if (ty >= 0 && ty < screenH)
                {
                    uint16_t fadeColor = tft.color565(0, 255 - (trail * 30), 0);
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
        delay(30);
    }

    // Fade to black
    for (int fade = 0; fade < 3; fade++)
    {
        tft.fillScreen(ILI9341_BLACK);
        delay(100);
    }

    // Display WATCHDOG V1 logo with glitch effect
    tft.fillScreen(ILI9341_BLACK);

    // Title: WATCHDOG V1
    tft.setTextSize(3);
    tft.setTextColor(ILI9341_GREEN);

    // Glitch effect - flash a few times
    for (int i = 0; i < 3; i++)
    {
        tft.setCursor(40, screenH / 2 - 40);
        tft.print("WATCHDOG");
        delay(80);
        tft.fillRect(40, screenH / 2 - 40, 180, 24, ILI9341_BLACK);
        delay(40);
    }

    tft.setCursor(40, screenH / 2 - 40);
    tft.setTextColor(ILI9341_GREEN);
    tft.print("WATCHDOG");

    // Version with cyan accent
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_CYAN);
    tft.setCursor(120, screenH / 2 - 10);
    tft.print("V1");

    // Subtitle
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(60, screenH / 2 + 15);
    tft.print("WiFi Packet Sniffer");

    // Boot sequence text
    delay(800);
    tft.setTextColor(ILI9341_GREEN);
    int bootY = screenH / 2 + 40;

    const char *bootMsgs[] = {
        "> Initializing ESP32...",
        "> Loading WiFi drivers...",
        "> Enabling promiscuous mode...",
        "> Starting channel scanner...",
        "> System ready."};

    for (int i = 0; i < 5; i++)
    {
        tft.setCursor(10, bootY);
        tft.print(bootMsgs[i]);
        bootY += 12;
        delay(150);
    }

    delay(500);
    tft.fillScreen(ILI9341_BLACK);
}

// ----- set channel helper -----
void setSnifferChannel(uint8_t ch)
{
    if (ch < 1)
        ch = 1;
    if (ch > 13)
        ch = 13;
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    currentChannel = ch; // update global tracker
}

// ----- Setup and main loop -----
void setup()
{
    Serial.begin(115200);
    delay(100);

    memset(seenCache, 0, sizeof(seenCache));
    memset(displayBuffer, 0, sizeof(displayBuffer));

    // TFT init
    tft.begin();
    tft.setRotation(3);
    tft.setTextWrap(false);

    // Show Matrix boot animation
    matrixBootAnimation();

    sniffQueue = xQueueCreate(64, sizeof(SniffItem));
    if (!sniffQueue)
    {
        Serial.println("Queue fail");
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
        // show channel in header
        tft.fillRect(0, 0, tft.width(), 16, ILI9341_BLACK);
        tft.setCursor(2, 0);
        tft.setTextSize(1);
        tft.setTextColor(ILI9341_YELLOW);
        tft.print("CH ");
        tft.print(hopChannel);
        tft.print("  ");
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
