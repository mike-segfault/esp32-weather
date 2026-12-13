//turning this into an INO file later

/*
main.cpp

Test program for initializing display and showing a string.
*/

#include <SPI.h> //bus
#include <TFT_eSPI.h> //drawing on display
#include <XPT2046_Touchscreen.h> //for touch chip

TFT_eSPI tft;
SPIClass touchSPI(VSPI); //separate touch chip SPI bus
XPT2046_Touchscreen rs(33, 36); //CS, IRQ

void setup() {
    Serial.begin(115200);
    tft.init();
    tft.setRotation(1); //landscape
    tft.fillScreen(TFT_BLACK);
    tft.drawString("CYD booyah", 10, 10, 4); //txt string
    touchSPI.begin(25, 39, 32, 33); //SCK, MISO, MOSI, CS
    ts.begin(touchSPI);
    ts.setRotation(1);
}
void loop() {
    if (ts.touched()) {
        TS_Point p = ts.getPoint();
        int x = map(p.x, 200, 3700, 0, 320); //raw values of pixels
        int y = map(p.y, 240, 3800, 0, 240);
        Serial.printf("raw %d,%d -> %d,%d\n", p.x, p.y, x, y);
        tft.fillCircle(x, y, 3, TFT_YELLOW);
    }
}
