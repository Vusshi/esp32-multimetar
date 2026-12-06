#pragma once
#include <Arduino.h>

class Taster {
public:
    explicit Taster(int pin) : pin(pin) {}

    void begin() { pinMode(pin, INPUT_PULLUP); }

    // true samo u trenutku pritiska
    bool pritisnut() {
        bool stanje = digitalRead(pin);
        if (stanje != zadnjeOcitano) {
            zadnjeOcitano = stanje;
            vrijemePromjene = millis();
        }
        // debounce: stanje mora biti mirno 30 ms
        if (millis() - vrijemePromjene > 30 && stanje != stabilno) {
            stabilno = stanje;
            return stabilno == LOW;
        }
        return false;
    }

private:
    int pin;
    bool zadnjeOcitano = HIGH;
    bool stabilno = HIGH;
    unsigned long vrijemePromjene = 0;
};
