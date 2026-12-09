#include "Multimetar.h"
#include <math.h>

#if KORISTI_ADS1115
#include <Adafruit_ADS1X15.h>
static Adafruit_ADS1115 ads;
#endif

static const unsigned long VRIJEME_PRAZNJENJA = 500;     // ms
static const unsigned long MAX_PUNJENJE_US    = 3000000; // us

void Multimetar::begin() {
    analogReadResolution(12);
    pinMode(PIN_PUNJENJE, OUTPUT);
    digitalWrite(PIN_PUNJENJE, LOW);
    pinMode(PIN_PRAZNJENJE, INPUT);
#if KORISTI_ADS1115
    if (!ads.begin(ADS_ADRESA)) Serial.println("ADS1115 nije pronadjen na I2C");
#endif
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
#if KORISTI_ADS1115
    // struja: napon na šantu od 1 oma je mali, pa ga ADS pojačava 16 puta
    ads.setGain(r == STRUJA ? GAIN_SIXTEEN : GAIN_ONE);
#endif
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

// Sirova vrijednost: 0..4095 sa ESP32 ili -32768..32767 sa ADS1115
int Multimetar::procitajSirovo() {
#if KORISTI_ADS1115
    int kanal = trenutniRezim == NAPON  ? ADS_KANAL_NAPON
              : trenutniRezim == STRUJA ? ADS_KANAL_STRUJA
              :                           ADS_KANAL_OTPOR;
    return ads.readADC_SingleEnded(kanal);
#else
    int adc = analogRead(pinRezima());
#if SIMULACIJA && SIMULIRAJ_SMETNJE
    // 2 % očitavanja dobije lažan skok
    if (random(100) < 2) {
        adc += random(2) ? 900 : -900;
        adc = constrain(adc, 0, ADC_MAX);
    }
#endif
    return adc;
#endif
}

float Multimetar::uVolte(float sirovo) const {
#if KORISTI_ADS1115
    // ADS1115: 32768 koraka na opseg ±4,096 V (pojačanje 1) ili ±0,256 V (pojačanje 16)
    float opseg = trenutniRezim == STRUJA ? 0.256 : 4.096;
    return sirovo * opseg / 32768;
#else
    return sirovo * VCC / ADC_MAX;
#endif
}

float Multimetar::izracunaj(float sirovo) const {
    float vout = uVolte(sirovo);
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

    int adc = procitajSirovo();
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
