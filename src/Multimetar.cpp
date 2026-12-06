#include "Multimetar.h"
#include <math.h>

static const unsigned long VRIJEME_PRAZNJENJA = 500;     // ms
static const unsigned long MAX_PUNJENJE_US    = 3000000; // us

void Multimetar::begin() {
    analogReadResolution(12);
    pinMode(PIN_PUNJENJE, OUTPUT);
    digitalWrite(PIN_PUNJENJE, LOW);
    pinMode(PIN_PRAZNJENJE, INPUT);
    postaviRezim(NAPON);
}

const char *Multimetar::oznaka() const {
    switch (trenutniRezim) {
        case NAPON:  return "V";
        case STRUJA: return "I";
        case OTPOR:  return "R";
        default:     return "C";
    }
}

void Multimetar::postaviRezim(Rezim r) {
    trenutniRezim = r;
    filter.reset();
    vrijednostSpremna = false;
    preko = false;
    stanjeC = PRAZNJENJE;
    pocetakStanja = millis();
    digitalWrite(PIN_PUNJENJE, LOW);
    pinMode(PIN_PRAZNJENJE, OUTPUT);
    digitalWrite(PIN_PRAZNJENJE, LOW);
}

void Multimetar::sljedeciRezim() {
    postaviRezim((Rezim)((trenutniRezim + 1) % BROJ_REZIMA));
}

int Multimetar::pinRezima() const {
    switch (trenutniRezim) {
        case NAPON:  return PIN_NAPON;
        case STRUJA: return PIN_STRUJA;
        case OTPOR:  return PIN_OTPOR;
        default:     return PIN_KAPACITET;
    }
}

int Multimetar::procitajAdc(int pin) {
    int adc = analogRead(pin);
#if SIMULACIJA && SIMULIRAJ_SMETNJE
    // 2 % očitavanja dobije lažan skok
    if (random(100) < 2) {
        adc += random(2) ? 900 : -900;
        adc = constrain(adc, 0, ADC_MAX);
    }
#endif
    return adc;
}

float Multimetar::izracunaj(float adc) const {
    float vout = adc * VCC / ADC_MAX;
    switch (trenutniRezim) {
        case NAPON:
            return vout * (R1 + R2) / R2;
        case STRUJA:
            return vout / RS;
        case OTPOR:
            if (vout < 0.01) return INFINITY;   // otvoreno kolo
            return RREF * (VCC - vout) / vout;
        default:
            return 0;
    }
}

void Multimetar::azuriraj() {
    if (trenutniRezim == KAPACITET) {
        azurirajKapacitet();
        return;
    }

    if (millis() - zadnjeOcitavanje < PERIOD_OCITAVANJA) return;
    zadnjeOcitavanje = millis();

    int adc = procitajAdc(pinRezima());
    if (!filter.dodaj(adc)) {
        Serial.printf("Z-score: odbaceno ocitavanje %d (srednja %.0f)\r\n", adc, filter.srednja());
        return;
    }

    float v = izracunaj(filter.srednja());
    preko = isinf(v);
    zadnjaVrijednost = preko ? 0 : v;
    vrijednostSpremna = true;
}

int Multimetar::naponKondenzatoraAdc() {
#if SIMULACIJA
    // Wokwi nema kondenzator: V(t) = Vcc · (1 − e^(−t / RC))
    float t = (micros() - pocetakPunjenja) / 1e6;
    float v = 1.0 - exp(-t / (R_PUNJENJA * simuliraniC));
    return (int)(v * ADC_MAX);
#else
    return analogRead(PIN_KAPACITET);
#endif
}

void Multimetar::azurirajKapacitet() {
    switch (stanjeC) {
        case PRAZNJENJE:
            if (millis() - pocetakStanja < VRIJEME_PRAZNJENJA) return;
#if SIMULACIJA
            // potenciometar bira C od 100 nF do 100 µF (logaritamski)
            simuliraniC = 100e-9 * pow(10, 3.0 * analogRead(PIN_KAPACITET) / ADC_MAX);
#endif
            pinMode(PIN_PRAZNJENJE, INPUT);
            digitalWrite(PIN_PUNJENJE, HIGH);
            pocetakPunjenja = micros();
            stanjeC = PUNJENJE;
            break;

        case PUNJENJE: {
            unsigned long proteklo = micros() - pocetakPunjenja;
            if (naponKondenzatoraAdc() >= ADC_TAU) {
                // proteklo = τ = R·C
                zadnjaVrijednost = (proteklo / 1e6) / R_PUNJENJA;
                preko = false;
                vrijednostSpremna = true;
            } else if (proteklo > MAX_PUNJENJE_US) {
                preko = true;
                vrijednostSpremna = true;
            } else {
                return;
            }
            digitalWrite(PIN_PUNJENJE, LOW);
            pinMode(PIN_PRAZNJENJE, OUTPUT);
            digitalWrite(PIN_PRAZNJENJE, LOW);
            pocetakStanja = millis();
            stanjeC = PRAZNJENJE;
            break;
        }
    }
}
