// Formule:
//   napon:     Vin = Vout · (R1 + R2) / R2
//   struja:    I   = Vs / Rs
//   otpor:     Rx  = Rref · (Vcc − Vout) / Vout
//   kapacitet: C   = τ / R
#pragma once

#include <Arduino.h>
#include "config.h"
#include "ZScoreFilter.h"

enum Rezim { NAPON, STRUJA, OTPOR, KAPACITET };
const int BROJ_REZIMA = 4;

class Multimetar {
public:
    void begin();
    void azuriraj();

    void postaviRezim(Rezim r);
    void sljedeciRezim();
    Rezim rezim() const { return trenutniRezim; }
    const char *oznaka() const;

    bool imaVrijednost() const { return vrijednostSpremna; }
    float vrijednost() const { return zadnjaVrijednost; }  // V, A, omi ili faradi
    bool vanOpsega() const { return preko; }

    float prag() const { return pragovi[trenutniRezim]; }
    void postaviPrag(float p) { pragovi[trenutniRezim] = p; }
    bool alarm() const { return vrijednostSpremna && (preko || zadnjaVrijednost > prag()); }

    unsigned long odbacenih() const { return filter.ukupnoOdbacenih(); }

    // Dok se kondenzator puni, mjeri se vrijeme, pa HTTP zahtjev ne smije
    // zaustaviti program (izmjereno vrijeme bi bilo predugo).
    bool puniKondenzator() const { return trenutniRezim == KAPACITET && stanjeC == PUNJENJE; }

private:
    int procitajSirovo();
    int pinRezima() const;
    float uVolte(float sirovo) const;
    float izracunaj(float sirovo) const;
    void azurirajKapacitet();
    int naponKondenzatoraAdc();

    Rezim trenutniRezim = NAPON;
    ZScoreFilter filter;
    float pragovi[BROJ_REZIMA] = {PRAG_NAPON, PRAG_STRUJA, PRAG_OTPOR, PRAG_KAPACITET};

    float zadnjaVrijednost = 0;
    bool vrijednostSpremna = false;
    bool preko = false;
    unsigned long zadnjeOcitavanje = 0;

    enum StanjeKondenzatora { PRAZNJENJE, PUNJENJE };
    StanjeKondenzatora stanjeC = PRAZNJENJE;
    unsigned long pocetakStanja = 0;    // millis()
    unsigned long pocetakPunjenja = 0;  // micros()
    float simuliraniC = 0;
};
