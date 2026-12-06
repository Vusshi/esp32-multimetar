// ESP32 IoT multimetar - Vukašin Todorović, 5/24

#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "config.h"
#include "Multimetar.h"
#include "BipApi.h"
#include "Taster.h"

LiquidCrystal_I2C lcd(LCD_ADRESA, 16, 2);
Multimetar multimetar;
BipApi api;
Taster tasterRezim(PIN_TASTER_REZIM);
Taster tasterPosalji(PIN_TASTER_POSALJI);

String porukaEkrana;
unsigned long porukaDo = 0;

bool posaljiOdmah = false;

void prikaziPoruku(const String &tekst) {
    porukaEkrana = tekst;
    porukaDo = millis() + 2000;
}

// Poruke uvijek u istim jedinicama: V, mA, ohm, uF
void tekstZaPoruku(char *vrijednost, size_t n, const char **jedinica) {
    float v = multimetar.vrijednost();
    switch (multimetar.rezim()) {
        case NAPON:  *jedinica = "V";   snprintf(vrijednost, n, "%.3f", v); break;
        case STRUJA: *jedinica = "mA";  snprintf(vrijednost, n, "%.2f", v * 1000); break;
        case OTPOR:  *jedinica = "ohm"; snprintf(vrijednost, n, "%.1f", v); break;
        default:     *jedinica = "uF";  snprintf(vrijednost, n, "%.3f", v * 1e6); break;
    }
    if (multimetar.vanOpsega()) snprintf(vrijednost, n, "OL");
}

void tekstZaEkran(char *red, size_t n) {
    const char *imena[] = {"U", "I", "R", "C"};
    const char *ime = imena[multimetar.rezim()];
    float v = multimetar.vrijednost();

    if (!multimetar.imaVrijednost()) { snprintf(red, n, "%s = ...", ime); return; }
    if (multimetar.vanOpsega())      { snprintf(red, n, "%s = OL", ime); return; }

    switch (multimetar.rezim()) {
        case NAPON:
            snprintf(red, n, "U = %8.3f V", v);
            break;
        case STRUJA:
            if (v < 1.0) snprintf(red, n, "I = %7.1f mA", v * 1000);
            else         snprintf(red, n, "I = %8.3f A", v);
            break;
        case OTPOR:
            if (v < 1000)       snprintf(red, n, "R = %7.1f ohm", v);
            else if (v < 1e6)   snprintf(red, n, "R = %7.2f kohm", v / 1e3);
            else                snprintf(red, n, "R = %7.2f Mohm", v / 1e6);
            break;
        default:
            if (v < 1e-6) snprintf(red, n, "C = %7.1f nF", v * 1e9);
            else          snprintf(red, n, "C = %7.2f uF", v * 1e6);
            break;
    }
}

void osvjeziEkran() {
    static unsigned long zadnje = 0;
    if (millis() - zadnje < PERIOD_EKRANA) return;
    zadnje = millis();

    char red1[17], red2[17];
    tekstZaEkran(red1, sizeof(red1));

    if (millis() < porukaDo) {
        snprintf(red2, sizeof(red2), "%s", porukaEkrana.c_str());
    } else {
        snprintf(red2, sizeof(red2), "%-8s%s", multimetar.alarm() ? "ALARM!" : "OK",
                 api.povezan() ? "WiFi" : "offline");
    }

    // %-16s dopuni razmacima da obriše prošli tekst
    char linija[17];
    snprintf(linija, sizeof(linija), "%-16s", red1);
    lcd.setCursor(0, 0);
    lcd.print(linija);
    snprintf(linija, sizeof(linija), "%-16s", red2);
    lcd.setCursor(0, 1);
    lcd.print(linija);
}

void signalizirajAlarm() {
    bool alarm = multimetar.alarm();
    digitalWrite(PIN_LED_OK, alarm ? LOW : HIGH);
    digitalWrite(PIN_LED_ALARM, alarm ? HIGH : LOW);

    static bool zvuk = false;
    bool trebaZvuk = alarm && (millis() % 1000 < 200);
    if (trebaZvuk != zvuk) {
        zvuk = trebaZvuk;
        if (zvuk) tone(PIN_ZUJALICA, 2000);
        else      noTone(PIN_ZUJALICA);
    }
}

bool posaljiMjerenje(const char *primalac) {
    if (!multimetar.imaVrijednost()) return false;
    char vrijednost[16];
    const char *jedinica;
    tekstZaPoruku(vrijednost, sizeof(vrijednost), &jedinica);
    bool ok = api.posaljiMjerenje(primalac, multimetar.oznaka(), vrijednost,
                                  jedinica, multimetar.alarm());
    prikaziPoruku(ok ? "Poslano" : "Greska slanja");
    return ok;
}

void telemetrija() {
    static unsigned long zadnje = 0;
    static bool prvo = true;
    unsigned long period = prvo ? PRVO_SLANJE : PERIOD_TELEMETRIJE;
    if (millis() - zadnje < period) return;
    if (!multimetar.imaVrijednost()) return;
    zadnje = millis();
    prvo = false;
    posaljiMjerenje(PRIMALAC_TELEMETRIJA);
}

// Alarm ide odmah, ali ne češće od RAZMAK_ALARMA
void posaljiAlarm() {
    static bool prijavljen = false;
    static bool slanoIkad = false;
    static unsigned long zadnje = 0;

    if (!multimetar.alarm()) {
        prijavljen = false;
        return;
    }
    if (prijavljen) return;
    if (slanoIkad && millis() - zadnje < RAZMAK_ALARMA) return;

    // i neuspjelo slanje čeka RAZMAK_ALARMA, da ne pokušava u svakom prolazu
    zadnje = millis();
    slanoIkad = true;
    prijavljen = posaljiMjerenje(PRIMALAC_ALARM);
}

// Komande: MODE V/I/R/C, THR <prag>, SEND
void izvrsiKomandu(const String &komanda) {
    Serial.printf("Komanda: %s\r\n", komanda.c_str());

    if (komanda.startsWith("MODE ")) {
        char r = komanda.charAt(5);
        if      (r == 'V') multimetar.postaviRezim(NAPON);
        else if (r == 'I') multimetar.postaviRezim(STRUJA);
        else if (r == 'R') multimetar.postaviRezim(OTPOR);
        else if (r == 'C') multimetar.postaviRezim(KAPACITET);
        else { prikaziPoruku("Nepoznat rezim"); return; }
    } else if (komanda.startsWith("THR ")) {
        float prag = komanda.substring(4).toFloat();
        if (multimetar.rezim() == STRUJA)    prag /= 1000;
        if (multimetar.rezim() == KAPACITET) prag *= 1e-6;
        multimetar.postaviPrag(prag);
    } else if (komanda == "SEND") {
        posaljiMjerenje(PRIMALAC_TELEMETRIJA);
        return;
    } else {
        prikaziPoruku("Nepoznata kom.");
        return;
    }
    prikaziPoruku(String("Kom: ") + komanda);
}

void provjeriKomande() {
    static unsigned long zadnje = 0;
    if (millis() - zadnje < PERIOD_KOMANDI) return;
    zadnje = millis();
    String komanda;
    if (api.procitajKomandu(komanda)) izvrsiKomandu(komanda);
}

void osvjeziVrijeme() {
    static unsigned long zadnje = 0;
    unsigned long period = api.vrijeme() == 0 ? 30000 : PERIOD_VREMENA;
    if (millis() - zadnje < period) return;
    zadnje = millis();
    api.procitajVrijeme();
}

void provjeriTastere() {
    if (tasterRezim.pritisnut()) {
        multimetar.sljedeciRezim();
        Serial.printf("Rezim: %s\r\n", multimetar.oznaka());
    }
    if (tasterPosalji.pritisnut()) {
        posaljiOdmah = true;
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_LED_OK, OUTPUT);
    pinMode(PIN_LED_ALARM, OUTPUT);
    pinMode(PIN_ZUJALICA, OUTPUT);
    tasterRezim.begin();
    tasterPosalji.begin();

    lcd.init();
    lcd.backlight();
    lcd.print("IoT multimetar");
    lcd.setCursor(0, 1);
    lcd.print("Povezivanje...");

    multimetar.begin();
    api.poveziWiFi();
    api.procitajVrijeme();
    lcd.clear();
}

void loop() {
    multimetar.azuriraj();
    provjeriTastere();
    signalizirajAlarm();
    osvjeziEkran();

    // HTTP zaustavi program na 1-2 s, a to bi pokvarilo mjerenje τ
    if (multimetar.puniKondenzator()) return;

    if (posaljiOdmah) {
        posaljiOdmah = false;
        posaljiMjerenje(PRIMALAC_TELEMETRIJA);
    }
    posaljiAlarm();
    telemetrija();
    provjeriKomande();
    osvjeziVrijeme();
}
