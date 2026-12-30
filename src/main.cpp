//turning this into an INO file later

/*
main.cpp

12/13/2026
Test program for initializing display and showing a string.

12/14/2026
Test program for connecting board to Wi-Fi and pulling weather data.

Implementation of displaying weather data.

3-day forecast display implementation.

12/16/2026
Hourly forcast display. Nav bar at bottom for all pages. ZIP code page finds a
 US ZIP with zippopotam.us and keep it in flash.
*/

#include <SPI.h> //bus
#include <TFT_eSPI.h> //drawing on display
#include <XPT2046_Touchscreen.h> //for touch chip
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h> //NVS, keeps after reboot
#include "secrets.h"

TFT_eSPI tft;
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen ts(33, 36); //CS, IRQ
Preferences prefs;

//touch calibration
const int TS_MINX = 200, TS_MAXX = 3700;
const int TS_MINY = 240, TS_MAXY = 3800;

//COLORS rgb565
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
const uint16_t C_BG = rgb(12, 20, 36); //dark navy background
const uint16_t C_CARD = rgb(30, 44, 70); //cards, header, nav bar
const uint16_t C_LINE = rgb(60, 76, 104);
const uint16_t C_TEXT = TFT_WHITE;
const uint16_t C_MUTED = rgb(145, 160, 185);
const uint16_t C_ACCENT = rgb(56, 150, 255);
const uint16_t C_WARM = rgb(255, 180, 60); //high temperatures
const uint16_t C_COOL = rgb(120, 195, 255); //low temperatures
const uint16_t C_RAIN = rgb(80, 150, 255);
const uint16_t C_BAR = rgb(40, 80, 150); //rain bars
const uint16_t C_SUN = rgb(255, 200, 40);
const uint16_t C_CLOUD = rgb(215, 222, 232);
const uint16_t C_DCLOUD = rgb(115, 126, 145);
const uint16_t C_ERR = rgb(255, 95, 95);

//FONTS
#define F_SMALL &FreeSans9pt7b
#define F_SMALLB &FreeSansBold9pt7b
#define F_MED &FreeSans12pt7b
#define F_MEDB &FreeSansBold12pt7b
#define F_BIGB &FreeSansBold24pt7b
#define F_TINY nullptr //built-in font 2

//LAYOUT
const int NAV_Y = 204, NAV_H = 36, NAV_W = 320 / 3;
enum {
    P_NOW,
    P_DAILY,
    P_ZIP
};
const char* TAB_NAMES[3] = {"Now", "3-Day", "ZIP"};
int page = P_NOW;

//KEYPAD
const int KX0 = 134, KY0 = 32, KW = 58, KH = 38, KG = 4;
const char* KEY_LABELS[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "DEL", "0", "OK"};
const int K_DEL = 9, K_OK = 11;
const int DEF_X = 8, DEF_Y = 150, DEF_W = 118, DEF_H = 40; //"Use default" button

//LOCATION
String locName, locLat, locLon;
String zipEntry;
String zipStatus = "Enter a US ZIP";
uint16_t zipStatusColor = C_MUTED;

//WEATHER DATA
bool haveData = false;
String statusMsg; //error for footer, empty when OK
unsigned long lastFetch = 0;
float curTemp, curFeels, curWind;
int curHum, curCode;
bool curIsDay = true;
String updated;
const int HOURS = 12;
int hrHour[HOURS], hrPop[HOURS];
float hrTemp[HOURS];
String dayName[3], dayDate[3];
int dayCode[3], dayPop[3];
float dayMax[3], dayMin[3];

//WMO weather codes
const char* weatherCodes(int c) {
    if (c == 0) return "Clear";
    if (c <= 2) return "Partly Cloudy";
    if (c == 3) return "Overcast";
    if (c <= 48) return "Fog";
    if (c <= 57) return "Drizzle";
    if (c <= 67) return "Rain";
    if (c <= 77) return "Snow";
    if (c <= 82) return "Showers";
    if (c <= 86) return "Snow showers";
    return "Unknown";
}

int dayOfWeek(int y, int m, int d) {
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y--;
    return (y + y/4 - y/100 + y/400 + t[m-1] + d) % 7;
}

void showMessage(const char* msg) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(msg, 10, 10, 4);
}

void drawFooter() {
    const int footerY = 178;
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setTextDatum(TL_DATUM);
    tft.drawString(statusMsg.length() ? statusMsg : "Updated " + updated, 10, footerY, 2);
    tft.setTextDatum(TR_DATUM);
    tft.drawString(locName, 310, footerY, 2);
    tft.setTextDatum(TL_DATUM);
}

void drawButton(int x, int y, int w, int h, const char* label, uint16_t bg, int font) {
    tft.fillRoundRect(x, y, w, h, 6, bg);
    tft.drawRoundRect(x, y, w, h, 6, TFT_WHITE);
    tft.setTextColor(TFT_WHITE, bg);
    tft.setTextDatum(MC_DATUM); //middle-center
    tft.drawString(label, x + w / 2, y + h / 2, font);
    tft.setTextDatum(TL_DATUM);
}

void drawNav() {
    for (int i = 0; i < 3; i++)
        drawButton(i * NAV_W + 2, NAV_Y, NAV_W - 4, NAV_H, TAB_NAMES[i], page == i ? TFT_BLUE : TFT_BLACK, 4);
}

void drawNow() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    int w = tft.drawString(String(curTemp, 1), 10, 20, 7);
    tft.drawString("F", 10 + w + 5, 20, 4);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(weatherCodes(curCode), 10, 100, 4);
    tft.drawString("Wind " + String(curWind, 1) + " mph", 10, 140, 4);
    drawFooter();
}

void drawForecast() {
    tft.fillScreen(TFT_BLACK);
    for (int i = 0; i < 3; i++) {
        int x = 10 + i * 105; //3 columns
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(dayName[i], x, 5, 4);
        tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
        tft.drawString(dayDate[i], x, 35, 2);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(weatherCodes(dayCode[i]), x, 60, 2);
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.drawString(String((int)round(dayMax[i])), x, 85, 4);
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.drawString(String((int)round(dayMin[i])), x, 120, 4);
    }
    drawFooter();
}

//left side of ZIP page, redrawn on every key
void drawZipEntry() {
    tft.fillRect(DEF_X, KY0, DEF_W, DEF_Y - KY0 - KG, TFT_BLACK);
    tft.drawRect(DEF_X, KY0, DEF_W, KH, TFT_WHITE);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(zipEntry, DEF_X + 10, KY0 + 8, 4);
    tft.setTextColor(zipStatusColor, TFT_BLACK);
    tft.drawString(zipStatus, DEF_X, KY0 + KH + 10, 2);
}

void drawZip() {
    tft.fillScreen(TFT_BLACK);
    for (int i = 0; i < 12; i++)
        drawButton(KX0 + i % 3 * (KW + KG), KY0 + i / 3 * (KH + KG), KW, KH, KEY_LABELS[i], TFT_BLACK, 4);
    drawButton(DEF_X, DEF_Y, DEF_W, DEF_H, "Use default", TFT_BLACK, 2);
    drawZipEntry();
}

void drawPage() {
    if (page == P_ZIP) drawZip();
    else if (!haveData) showMessage(statusMsg.c_str());
    else if (page == P_NOW) drawNow();
    else drawForecast();
    drawNav();
}

//returns error message, empty when OK
String getJson(const String& url, JsonDocument& doc) {
    //connect again if connection lost
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.reconnect();
        delay(5000);
        if (WiFi.status() != WL_CONNECTED) return "WiFi error";
    }

    HTTPClient http;
    //plain HTTP, change to HTTPS later
    http.begin(url);
    int code = http.GET();
    if (code != 200) {
        Serial.printf("HTTP error %d\n", code);
        http.end();
        return "HTTP error " + String(code);
    }
    DeserializationError err = deserializeJson(doc, http.getString());
    http.end();
    return err ? "JSON error" : "";
}

void fetchWeather() {
    JsonDocument doc;
    statusMsg = getJson("http://api.open-meteo.com/v1/forecast?latitude=" + locLat + "&longitude=" + locLon +
               "&current=temperature_2m,weather_code,wind_speed_10m"
               "&daily=weather_code,temperature_2m_max,temperature_2m_min&forecast_days=3"
               "&temperature_unit=fahrenheit&wind_speed_unit=mph&precipitation_unit=inch"
               "&timezone=auto", doc);
    if (statusMsg.length()) {
        drawPage();
        return;
    }

    curTemp = doc["current"]["temperature_2m"];
    curWind = doc["current"]["wind_speed_10m"];
    curCode = doc["current"]["weather_code"];
    updated = doc["current"]["time"].as<const char*>() + 11; //"HH:MM"

    static const char* names[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    for (int i = 0; i < 3; i++) {
        const char* s = doc["daily"]["time"][i]; //"YYYY-MM-DD"
        dayDate[i] = s + 5; //"MM-DD"
        dayName[i] = names[dayOfWeek(atoi(s), atoi(s + 5), atoi(s + 8))];
        dayCode[i] = doc["daily"]["weather_code"][i];
        dayMax[i] = doc["daily"]["temperature_2m_max"][i];
        dayMin[i] = doc["daily"]["temperature_2m_min"][i];
    }

    haveData = true;
    drawPage();
}

//saved ZIP location, or the one in secrets.h
void loadLocation() {
    locName = prefs.getString("name", LOCATION_NAME);
    locLat = prefs.getString("lat", String(LATITUDE, 4));
    locLon = prefs.getString("lon", String(LONGITUDE, 4));
}

void showNewLocation() {
    zipEntry = "";
    zipStatus = "Enter a US ZIP";
    zipStatusColor = C_MUTED;
    haveData = false; //old data is for the old location
    page = P_NOW;
    showMessage("Loading...");
    fetchWeather();
    lastFetch = millis();
}

void setZipStatus(const String& msg, uint16_t color) {
    zipStatus = msg;
    zipStatusColor = color;
    drawZipEntry();
}

void submitZip() {
    if (zipEntry.length() != 5) {
        setZipStatus("Need 5 digits", C_ERR);
        return;
    }
    setZipStatus("Looking up...", C_MUTED);

    JsonDocument doc;
    String err = getJson("http://api.zippopotam.us/us/" + zipEntry, doc);
    JsonVariant place = doc["places"][0];
    String lat = place["latitude"] | "", lon = place["longitude"] | "";
    if (err == "HTTP error 404" || (err.isEmpty() && (lat.isEmpty() || lon.isEmpty()))) err = "ZIP not found";
    if (err.length()) {
        setZipStatus(err, C_ERR);
        return;
    }

    prefs.putString("name", String(place["place name"] | "") + ", " + (place["state abbreviation"] | ""));
    prefs.putString("lat", lat);
    prefs.putString("lon", lon);
    loadLocation();
    showNewLocation();
}

void touchZip(int x, int y) {
    if (x >= DEF_X && x < DEF_X + DEF_W && y >= DEF_Y && y < DEF_Y + DEF_H) {
        prefs.clear();
        loadLocation();
        showNewLocation();
        return;
    }
    if (x < KX0 || y < KY0) return;
    int col = (x - KX0) / (KW + KG), row = (y - KY0) / (KH + KG);
    if (col > 2 || row > 3) return;

    int key = row * 3 + col;
    if (key == K_OK) {
        submitZip();
        return;
    }
    if (key == K_DEL) zipEntry.remove(zipEntry.length() - 1);
    else if (zipEntry.length() < 5) zipEntry += KEY_LABELS[key];
    setZipStatus("Enter a US ZIP", C_MUTED);
}

void setup() {
    Serial.begin(115200);
    tft.init();
    tft.setRotation(1);

    touchSPI.begin(25, 39, 32, 33); //SCLK, MISO, MOSI, CS
    ts.begin(touchSPI);
    ts.setRotation(1);

    prefs.begin("weather");
    loadLocation();

    showMessage("Connecting...");
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) delay(500);
}

void loop() {
    if (lastFetch == 0 || millis() - lastFetch > 10UL * 60 * 1000) {
        fetchWeather();
        lastFetch = millis();
    }

    if (ts.touched()) {
        TS_Point p = ts.getPoint();
        int x = map(p.x, TS_MINX, TS_MAXX, 0, 320);
        int y = map(p.y, TS_MINY, TS_MAXY, 0, 240);
        Serial.printf("raw %d,%d -> screen %d,%d\n", p.x, p.y, x, y);

        if (y >= NAV_Y) {
            int newPage = constrain(x / NAV_W, 0, 2);
            if (newPage != page) {
                page = newPage;
                drawPage();
            }
        } else if (page == P_ZIP) {
            touchZip(x, y);
        }
        while (ts.touched()) delay(10); //wait until finger is removed
        delay(50); //release bounce would type a digit twice
    }
}
