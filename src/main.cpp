//turning this into an INO file later

/*
main.cpp

12/13/2026
Test program for initializing display and showing a string.

12/14/2026
Test program for connecting board to Wi-Fi and pulling weather data.

Implementation of displaying weather data.
*/

#include <SPI.h> //bus
#include <TFT_eSPI.h> //drawing on display
#include <XPT2046_Touchscreen.h> //for touch chip
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "secrets.h"

TFT_eSPI tft;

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
    http.begin("http://api.open-meteo.com/v1/forecast?latitude=" LAT "&longitude=" LON "&current=temperature_2m,weather_code,wind_speed_10m" "&temperature_unit=fahrenheit&wind_speed_unit=mph&precipitation_unit=inch");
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
    const char* t = doc["current"]["time"];

    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    int w = tft.drawString(String(temp, 1), 10, 20, 7);
    tft.drawString("F", 10 + w + 5, 20, 4);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(weatherCodes(wcode), 10, 100, 4);
    tft.drawString("Wind " + String(wind, 1) + " mph", 10, 140, 4);
    //last updated time
    const int footerY = 210;
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setTextDatum(TL_DATUM);
    tft.drawString(String("Updated ") + (t + 11), 10, footerY, 2); //+11 skips date
    //location
    tft.setTextDatum(TR_DATUM); //top-right
    tft.drawString(LOCATION_NAME, 310, footerY, 2);
    tft.setTextDatum(TL_DATUM); //top-left
}

void setup() {
    Serial.begin(115200);
    tft.init();
    tft.setRotation(1);
    showMessage("Connecting...");
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }
    showMessage("Connected");
}

void loop() {
    static unsigned long lastFetch = 0;
    if (lastFetch == 0 || millis() - lastFetch > 10UL * 60 * 1000) {
        fetchWeather();
        lastFetch = millis();
    }
}
