//turning this into an INO file later

/*
main.cpp

12/13/2026
Test program for initializing display and showing a string.

12/14/2026
Test program for connecting board to Wi-Fi and pulling weather data.

Implementation of displaying weather data.

3-day forecast display implementation.
*/

#include <SPI.h> //bus
#include <TFT_eSPI.h> //drawing on display
#include <XPT2046_Touchscreen.h> //for touch chip
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "secrets.h"

TFT_eSPI tft;
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen ts(33, 36); //CS, IRQ

bool haveData = false;
float curTemp, curWind;
int curCode;
String updated;
String dayDate[3];
int dayCode[3];
float dayMax[3], dayMin[3];
int page = 0; //0 - now, 1 - forecast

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

void showMessage(const char* msg) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(msg, 10, 10, 4);
}

void drawFooter() {
    const int footerY = 210;
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setTextDatum(TL_DATUM);
    tft.drawString("Updated " + updated, 10, footerY, 2);
    tft.setTextDatum(TR_DATUM);
    tft.drawString(LOCATION_NAME, 310, footerY, 2);
    tft.setTextDatum(TL_DATUM);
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
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("3-day forecast", 10, 10, 4);
    for (int i = 0; i < 3; i++) {
        int x = 10 + i * 105;  //3 columns
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(dayDate[i], x, 60, 4);
        tft.drawString(weatherCodes(dayCode[i]), x, 100, 2);
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.drawString(String((int)round(dayMax[i])), x, 130, 4);
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.drawString(String((int)round(dayMin[i])), x, 160, 4);
    }
    drawFooter();
}

void drawPage() {
    if (!haveData) return;
    if (page == 0) drawNow();
    else drawForecast();
}

void fetchWeather() {
    //connect again if connection lost
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.reconnect();
        delay(5000);
        if (WiFi.status() != WL_CONNECTED) {
            showMessage("WiFi error");
            return;
        }
    }

    HTTPClient http;
    //plain HTTP, change to HTTPS later
    http.begin("http://api.open-meteo.com/v1/forecast?latitude=" LAT "&longitude=" LON
               "&current=temperature_2m,weather_code,wind_speed_10m"
               "&daily=weather_code,temperature_2m_max,temperature_2m_min&forecast_days=3"
               "&temperature_unit=fahrenheit&wind_speed_unit=mph&precipitation_unit=inch"
               "&timezone=auto");
    int code = http.GET();
    if (code != 200) {
        Serial.printf("HTTP error %d\n", code);
        http.end();
        showMessage("HTTP error");
        return;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getString());
    http.end();
    if (err) {
        showMessage("JSON error");
        return;
    }

    float temp = doc["current"]["temperature_2m"];
    float wind = doc["current"]["wind_speed_10m"];
    int wcode = doc["current"]["weather_code"];
    const char* t = doc["current"]["time"].as<const char*>() + 11; //"HH:MM"

    for (int i = 0; i < 3; i++) {
        dayDate[i] = doc["daily"]["time"][i].as<const char*>() + 5; //"MM-DD"
        dayCode[i] = doc["daily"]["weather_code"][i];
        dayMax[i] = doc["daily"]["temperature_2m_max"][i];
        dayMin[i] = doc["daily"]["temperature_2m_min"][i];
    }

    haveData = true;
    drawPage();
}

void setup() {
    Serial.begin(115200);
    tft.init();
    tft.setRotation(1);

    touchSPI.begin(25, 39, 32, 33); //SCLK, MISO, MOSI, CS
    ts.begin(touchSPI);
    ts.setRotation(1);

    showMessage("Connecting...");
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) delay(500);
}

void loop() {
    static unsigned long lastFetch = 0;
    if (lastFetch == 0 || millis() - lastFetch > 10UL * 60 * 1000) {
        fetchWeather();
        lastFetch = millis();
    }

    if (ts.touched()) {
        page = 1 - page; //change between 0 and 1
        drawPage();
        while (ts.touched()) delay(10); //wait until finger is removed
    }
}
