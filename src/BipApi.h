#pragma once

#include <Arduino.h>

class BipApi {
public:
    void poveziWiFi();
    bool povezan() const;

    bool procitajVrijeme();
    unsigned long vrijeme() const;   // unix vrijeme, 0 ako još nije pročitano

    bool posaljiMjerenje(const char *primalac, const char *rezim,
                         const char *vrijednost, const char *jedinica, bool alarm);

    // true samo za novu komandu
    bool procitajKomandu(String &komanda);

private:
    bool posaljiPoruku(const char *primalac, const String &tekst);

    unsigned long vrijemeBaza = 0;
    unsigned long millisBaza = 0;
    String zadnjiOdgovor;
    bool prvoCitanje = true;
};
