//turning this into an INO file later

/*
main.cpp

12/13/2026
Test program for initializing display and showing a string.

12/14/2026
Test program for connecting board to Wi-Fi and pulling weather data.
*/

#include <SPI.h> //bus
#include <TFT_eSPI.h> //drawing on display
#include <XPT2046_Touchscreen.h> //for touch chip
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "secrets.h"

void fetchWeather() {
    HTTPClient http;
    //plain HTTP, change to HTTPS later
    http.begin("http://api.open-meteo.com/v1/forecast?latitude=" LAT "&longitude=" LON "&current=temperature_2m,weather_code,wind_speed_10m" "&temperature_unit=fahrenheit&wind_speed_unit=mph&precipitation_unit=inch");
    int code = http.GET();
    if (code != 200) {
        Serial.printf("HTTP error %d\n", code);
        http.end();
        return;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getString());
    http.end();
    if (err) {
        Serial.println("JSON error");
        return;
    }

    Serial.printf("Temp: %.1f F\n", doc["current"]["temperature_2m"].as<float>());
    Serial.printf("Wind: %.1f mph\n", doc["current"]["wind_speed_10m"].as<float>());
    Serial.printf("Weather code: %d\n", doc["current"]["weather_code"].as<int>());
}

void setup() {
    Serial.begin(115200);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("WiFi connected");
}

void loop() {
    static unsigned long lastFetch = 0;
    if (lastFetch == 0 || millis() - lastFetch > 10UL * 60 * 1000) {
        fetchWeather();
        lastFetch = millis();
    }
}
