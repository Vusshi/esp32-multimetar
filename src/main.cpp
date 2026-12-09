// ESP32 IoT multimetar - Vukašin Todorović, 5/24
//
// Dva FreeRTOS zadatka:
//   loop()     - jezgro 1: mjerenje, LCD, diode, zujalica, tasteri, komande
//   MrezaTask  - jezgro 0: HTTP zahtjevi prema BIPApi-ju
// HTTP zahtjev zna čekati server i po nekoliko sekundi, pa je u svom zadatku
// da mjerenje i prikaz ne staju. Zadaci razmjenjuju podatke preko dva reda (queue).

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <LiquidCrystal_I2C.h>
#include "config.h"
#include "Multimetar.h"
#include "BipApi.h"
#include "Taster.h"

LiquidCrystal_I2C lcd(LCD_ADRESA, 16, 2);
Multimetar multimetar;   // koristi ga samo loop()
BipApi api;              // koristi ga samo MrezaTask
Taster tasterRezim(PIN_TASTER_REZIM);
Taster tasterPosalji(PIN_TASTER_POSALJI);

String porukaEkrana;
unsigned long porukaDo = 0;

const int KANAL_ZUJALICE = 0;
bool zvuk = false;

// loop() -> MrezaTask: mjerenje za slanje
struct ZahtjevSlanja {
    char primalac[20];
    char rezim[2];
    char vrijednost[16];
    char jedinica[4];
    bool alarm;
};

// MrezaTask -> loop(): tekst komande sa servera
struct KomandaSaServera {
    char tekst[32];
};

QueueHandle_t redSlanja;
QueueHandle_t redKomandi;
TaskHandle_t mrezaTaskHandle = NULL;

// -1 nema novog rezultata, 0 greška, 1 poslano (piše MrezaTask, čita loop)
volatile int rezultatSlanja = -1;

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
    static bool zadnjiAlarm = false;
    static Rezim zadnjiRezim = NAPON;
    // promjena alarma ili režima se prikazuje odmah, da se LCD slaže sa diodama
    bool promjena = multimetar.alarm() != zadnjiAlarm || multimetar.rezim() != zadnjiRezim;
    if (!promjena && millis() - zadnje < PERIOD_EKRANA) return;
    zadnje = millis();
    zadnjiAlarm = multimetar.alarm();
    zadnjiRezim = multimetar.rezim();

    char red1[17], red2[17];
    tekstZaEkran(red1, sizeof(red1));

    if (millis() < porukaDo) {
        snprintf(red2, sizeof(red2), "%s", porukaEkrana.c_str());
    } else {
        snprintf(red2, sizeof(red2), "%-8s%s", multimetar.alarm() ? "ALARM!" : "OK",
                 WiFi.status() == WL_CONNECTED ? "WiFi" : "offline");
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

    bool trebaZvuk = alarm && (millis() % 1000 < 200);
    if (trebaZvuk != zvuk) {
        zvuk = trebaZvuk;
        ledcWrite(KANAL_ZUJALICE, zvuk ? 128 : 0);   // 128 od 255 = 50 % = ton
    }
}

// Mjerenje ide u red, a šalje ga MrezaTask
void posaljiMjerenje(const char *primalac) {
    if (!multimetar.imaVrijednost()) return;
    ZahtjevSlanja z;
    const char *jedinica;
    strlcpy(z.primalac, primalac, sizeof(z.primalac));
    strlcpy(z.rezim, multimetar.oznaka(), sizeof(z.rezim));
    tekstZaPoruku(z.vrijednost, sizeof(z.vrijednost), &jedinica);
    strlcpy(z.jedinica, jedinica, sizeof(z.jedinica));
    z.alarm = multimetar.alarm();
    if (xQueueSend(redSlanja, &z, 0) != pdTRUE) {
        Serial.println("Red za slanje je pun, mjerenje preskoceno");
    }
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

    zadnje = millis();
    slanoIkad = true;
    prijavljen = true;
    posaljiMjerenje(PRIMALAC_ALARM);
}

// Komandni procesor: tabela {ime, funkcija}

void cmdMode(const String &args) {
    if      (args == "V") multimetar.postaviRezim(NAPON);
    else if (args == "I") multimetar.postaviRezim(STRUJA);
    else if (args == "R") multimetar.postaviRezim(OTPOR);
    else if (args == "C") multimetar.postaviRezim(KAPACITET);
    else { prikaziPoruku("Nepoznat rezim"); return; }
    prikaziPoruku(String("Kom: MODE ") + args);
}

// prag u istim jedinicama kao u porukama: V, mA, ohm, uF
void cmdThr(const String &args) {
    if (args.length() == 0) { prikaziPoruku("THR bez broja"); return; }
    float prag = args.toFloat();
    if (multimetar.rezim() == STRUJA)    prag /= 1000;
    if (multimetar.rezim() == KAPACITET) prag *= 1e-6;
    multimetar.postaviPrag(prag);
    prikaziPoruku(String("Kom: THR ") + args);
}

void cmdSend(const String &) {
    posaljiMjerenje(PRIMALAC_TELEMETRIJA);
    prikaziPoruku("Kom: SEND");
}

struct Komanda {
    const char *ime;
    void (*obrada)(const String &args);
};

const Komanda komande[] = {
    {"MODE", cmdMode},
    {"THR",  cmdThr},
    {"SEND", cmdSend},
};

void obradiKomandu(String linija) {
    linija.trim();
    Serial.printf("Komanda: %s\r\n", linija.c_str());

    int pos = linija.indexOf(' ');
    String ime  = (pos < 0) ? linija : linija.substring(0, pos);
    String args = (pos < 0) ? ""     : linija.substring(pos + 1);
    args.trim();

    for (const auto &k : komande) {
        if (ime.equalsIgnoreCase(k.ime)) {
            k.obrada(args);
            return;
        }
    }
    prikaziPoruku("Nepoznata kom.");
}

void provjeriKomande() {
    KomandaSaServera k;
    if (xQueueReceive(redKomandi, &k, 0) == pdTRUE) {
        obradiKomandu(k.tekst);
    }
}

void provjeriTastere() {
    if (tasterRezim.pritisnut()) {
        multimetar.sljedeciRezim();
        Serial.printf("Rezim: %s\r\n", multimetar.oznaka());
    }
    if (tasterPosalji.pritisnut()) {
        posaljiMjerenje(PRIMALAC_TELEMETRIJA);
    }
}

void prikaziRezultatSlanja() {
    if (rezultatSlanja < 0) return;
    prikaziPoruku(rezultatSlanja == 1 ? "Poslano" : "Greska slanja");
    rezultatSlanja = -1;
}

void MrezaTask(void *parameter) {
    api.procitajVrijeme();
    // prvo čitanje komandi: zapamti komandu koja je već bila na serveru,
    // pa se izvršava samo ono što stigne poslije uključenja
    String staraKomanda;
    api.procitajKomandu(staraKomanda);
    Serial.println("Spreman za komande");

    unsigned long zadnjaProvjera = millis();
    unsigned long zadnjeVrijeme = millis();

    for (;;) {
        ZahtjevSlanja z;
        if (xQueueReceive(redSlanja, &z, 0) == pdTRUE) {
            bool ok = api.posaljiMjerenje(z.primalac, z.rezim, z.vrijednost, z.jedinica, z.alarm);
            rezultatSlanja = ok ? 1 : 0;
        }

        if (millis() - zadnjaProvjera >= PERIOD_KOMANDI) {
            zadnjaProvjera = millis();
            String tekst;
            if (api.procitajKomandu(tekst)) {
                KomandaSaServera k;
                strlcpy(k.tekst, tekst.c_str(), sizeof(k.tekst));
                xQueueSend(redKomandi, &k, 0);
            }
        }

        // dok vrijeme nije poznato pokušava svakih 30 s, zatim jednom na sat
        unsigned long periodVremena = api.vrijeme() == 0 ? 30000 : PERIOD_VREMENA;
        if (millis() - zadnjeVrijeme >= periodVremena) {
            zadnjeVrijeme = millis();
            api.procitajVrijeme();
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }


}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_LED_OK, OUTPUT);
    pinMode(PIN_LED_ALARM, OUTPUT);
    // zujalica: PWM 2000 Hz preko LEDC kanala (tone() u ovoj verziji biblioteke javlja grešku)
    ledcSetup(KANAL_ZUJALICE, 2000, 8);
    ledcAttachPin(PIN_ZUJALICA, KANAL_ZUJALICE);
    tasterRezim.begin();
    tasterPosalji.begin();

    lcd.init();
    lcd.backlight();
    lcd.print("IoT multimetar");
    lcd.setCursor(0, 1);
    lcd.print("Povezivanje...");

    multimetar.begin();
    api.poveziWiFi();
    lcd.clear();

    redSlanja  = xQueueCreate(5, sizeof(ZahtjevSlanja));
    redKomandi = xQueueCreate(5, sizeof(KomandaSaServera));

    // TLS rukovanje kod HTTPS-a u Wokwiju traje duže od 5 s, pa bi watchdog
    // za IDLE zadatak na jezgru 0 resetovao ESP32 dok MrezaTask računa
    disableCore0WDT();

    // stek 16 KB jer HTTPS traži više memorije; jezgro 0, a loop() je na jezgru 1
    xTaskCreatePinnedToCore(MrezaTask, "MrezaTask", 16384, NULL, 1, &mrezaTaskHandle, 0);
}

void loop() {
    multimetar.azuriraj();
    provjeriTastere();
    provjeriKomande();
    signalizirajAlarm();
    prikaziRezultatSlanja();
    osvjeziEkran();
    posaljiAlarm();
    telemetrija();
}
