#include "BipApi.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h"
#include "Crc8.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "Nema include/secrets.h - koristim secrets.example.h (slanje nece raditi bez kljuca)"
#include "secrets.example.h"
#endif

void BipApi::poveziWiFi() {
    Serial.print("Povezivanje na WiFi");
    WiFi.begin(WIFI_SSID, WIFI_LOZINKA, 6);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
        delay(250);
        Serial.print(".");
    }
    if (povezan()) {
        Serial.print(" povezan, IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println(" nije uspjelo, radim bez mreze");
    }
}

bool BipApi::povezan() const {
    return WiFi.status() == WL_CONNECTED;
}

bool BipApi::procitajVrijeme() {
    if (!povezan()) return false;
    HTTPClient http;
    http.begin(String(BIPAPI_SERVER) + "Time?format=unix");
    http.setTimeout(HTTP_TIMEOUT_MS);
    int kod = http.GET();
    bool ok = false;
    if (kod == HTTP_CODE_OK) {
        String odgovor = http.getString();
        unsigned long broj = 0;
        bool cifre = false;
        for (unsigned int i = 0; i < odgovor.length(); i++) {
            char c = odgovor[i];
            if (isdigit(c)) { broj = broj * 10 + (c - '0'); cifre = true; }
            else if (cifre) break;
        }
        if (cifre) {
            vrijemeBaza = broj;
            millisBaza = millis();
            ok = true;
            Serial.printf("Vrijeme sa servera: %lu\r\n", broj);
        }
    } else {
        Serial.printf("Time GET greska: %d\r\n", kod);
    }
    http.end();
    return ok;
}

unsigned long BipApi::vrijeme() const {
    if (vrijemeBaza == 0) return 0;
    return vrijemeBaza + (millis() - millisBaza) / 1000;
}

bool BipApi::posaljiPoruku(const char *primalac, const String &tekst) {
    if (!povezan()) return false;

    JsonDocument doc;
    doc["sender"] = POSILJALAC;
    doc["recipient"] = primalac;
    doc["messageText"] = tekst;
    String tijelo;
    serializeJson(doc, tijelo);

    HTTPClient http;
    http.begin(String(BIPAPI_SERVER) + "Message");
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-functions-key", BIPAPI_KLJUC);
    int kod = http.POST(tijelo);
    Serial.printf("POST %s -> %d  %s\r\n", primalac, kod, tekst.c_str());
    http.end();
    return kod == HTTP_CODE_OK;
}

bool BipApi::posaljiMjerenje(const char *primalac, const char *rezim,
                             const char *vrijednost, const char *jedinica, bool alarm) {
    unsigned long t = vrijeme();

    // CRC8 nad tekstom "time;mode;value;alarm"
    char zaCrc[48];
    snprintf(zaCrc, sizeof(zaCrc), "%lu;%s;%s;%d", t, rezim, vrijednost, alarm ? 1 : 0);
    char crcTekst[3];
    snprintf(crcTekst, sizeof(crcTekst), "%02X", crc8(zaCrc));

    JsonDocument mjerenje;
    mjerenje["time"] = t;
    mjerenje["mode"] = rezim;
    if (strcmp(vrijednost, "OL") == 0) mjerenje["value"] = "OL";
    else mjerenje["value"] = serialized(vrijednost);
    mjerenje["unit"] = jedinica;
    mjerenje["alarm"] = alarm ? 1 : 0;
    mjerenje["crc"] = crcTekst;

    String tekst;
    serializeJson(mjerenje, tekst);
    if (tekst.length() > 100) {
        Serial.println("Poruka je duza od 100 znakova, ne saljem");
        return false;
    }
    return posaljiPoruku(primalac, tekst);
}

bool BipApi::procitajKomandu(String &komanda) {
    if (!povezan()) return false;
    HTTPClient http;
    http.begin(String(BIPAPI_SERVER) + "Message?recipient=" PRIMALAC_KOMANDE "&count=1");
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.addHeader("x-functions-key", BIPAPI_KLJUC);
    int kod = http.GET();
    if (kod != HTTP_CODE_OK) {
        // 404 = nema poruka, pa sljedeća koja stigne je nova komanda
        if (kod == 404) prvoCitanje = false;
        else Serial.printf("Komande GET greska: %d\r\n", kod);
        http.end();
        return false;
    }
    String odgovor = http.getString();
    http.end();

    if (odgovor == zadnjiOdgovor) return false;
    zadnjiOdgovor = odgovor;

    // komandu koja je čekala prije uključenja ne izvršavamo
    if (prvoCitanje) {
        prvoCitanje = false;
        return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, odgovor)) {
        Serial.println("Komanda: neispravan JSON");
        return false;
    }
    JsonObject poruka = doc.is<JsonArray>() ? doc[0].as<JsonObject>() : doc.as<JsonObject>();
    const char *tekst = poruka["messageText"] | "";
    komanda = tekst;
    komanda.trim();
    komanda.toUpperCase();
    return komanda.length() > 0;
}
