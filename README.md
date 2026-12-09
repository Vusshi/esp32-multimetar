# ESP32 IoT multimetar

Vukašin Todorović, 5/24

Multimetar na ESP32 koji mjeri **napon, struju, otpor i kapacitet**, prikazuje
vrijednost na LCD-u, pali LED i zujalicu kad vrijednost pređe prag, šalje
mjerenja na BIPApi i prima komande sa servera. Projekat je nastavak mog
maturskog rada (multimetar na Arduinu Uno).

## Struktura

```
platformio.ini         podešavanja PlatformIO projekta i biblioteke
diagram.json           Wokwi šema (DOIT ESP32 DevKit V1, LCD, potenciometri, LED, zujalica, tasteri)
wokwi.toml             Wokwi pokreće firmver koji napravi PlatformIO
include/config.h       pinovi, vrijednosti otpornika, pragovi, periodi
include/secrets.example.h   primjer za WiFi i BIPApi ključ
src/main.cpp           FreeRTOS zadaci: loop() (ekran, alarm, tasteri, komande) i MrezaTask (HTTP)
src/Multimetar.*       mjerenje i formule, mašina stanja za kapacitet
src/ZScoreFilter.*     odbacivanje pogrešnih očitavanja
src/BipApi.*           WiFi, HTTPS POST/GET prema BIPApi-ju, vrijeme
src/Crc8.*             CRC8 kontrolni bajt
src/Taster.h           taster sa debounce-om
docs/sema.png          električna šema (pravi hardver); pravi je docs/sema.py
tools/poruke.py        čitanje mjerenja sa servera i slanje komandi
```

## Pokretanje

1. Otvori folder u VS Code-u sa PlatformIO i Wokwi ekstenzijom.
2. Kopiraj `include/secrets.example.h` u `include/secrets.h` i upiši BIPApi ključ.
   `secrets.h` je u `.gitignore` i ne ide na GitHub.
3. **PlatformIO: Build** (prvi put skida ESP32 platformu i biblioteke).
4. Otvori `diagram.json` i pokreni simulaciju (**Wokwi: Start Simulator**).
5. Prati Serial Monitor (115200).

## Pinovi

Ploča: **DOIT ESP32 DevKit V1** (30 pinova). Na ploči su pinovi označeni sa D (npr. D34),
a GPIO 16 i 17 kao RX2 i TX2.


| Dio | Pin | Napomena |
|---|---|---|
| Napon (izlaz djelitelja) | GPIO 34 ili ADS1115 A0 | ADC1 bez ADS1115 |
| Struja (napon na šantu) | GPIO 35 ili ADS1115 A1 | ADC1 bez ADS1115 |
| Otpor (napon na Rref) | GPIO 32 ili ADS1115 A2 | ADC1 bez ADS1115 |
| Kapacitet (napon na C) | GPIO 33 | ADC1 |
| Punjenje kondenzatora | GPIO 25 | samo na pravom hardveru |
| Pražnjenje kondenzatora | GPIO 26 | samo na pravom hardveru |
| Zelena LED / crvena LED | GPIO 16 (RX2) / 17 (TX2) | preko 220 Ω |
| Zujalica | GPIO 27 | |
| Taster REŽIM / POŠALJI | GPIO 18 / 19 | prema GND, INPUT_PULLUP |
| LCD 16x2 I2C (0x27) | SDA 21, SCL 22 | napajanje sa VIN (5 V) |
| ADS1115 I2C (0x48) | SDA 21, SCL 22 | napajanje 3,3 V, ADDR na GND |

Analogni ulazi su na ADC1, jer ADC2 ne radi dok je WiFi uključen.
GPIO 34 i 35 su samo ulazi, što ovdje i treba.

## Mjerna kola i formule

![Električna šema](docs/sema.png)


Napon na izlazu kola (Vout) daje:
- ESP32 ADC (12 bita): `Vout = adc · 3,3 / 4095`
- ADS1115 (16 bita): `Vout = sirovo · opseg / 32768`, opseg ±4,096 V (pojačanje 1) ili ±0,256 V za struju (pojačanje 16)

| Veličina | Kolo | Formula | Opseg |
|---|---|---|---|
| Napon | djelitelj R1 = 100 kΩ, R2 = 10 kΩ (faktor 11) | Vin = Vout · (R1 + R2) / R2 | 0–36 V |
| Struja | šant Rs prema GND: 1 Ω sa ADS1115, 36,67 Ω (3 × 110 Ω) bez njega | I = Vs / Rs | do 250 mA / do 90 mA |
| Otpor | Rx prema 3,3 V, Rref = 10 kΩ prema GND | Rx = Rref · (Vcc − Vout) / Vout | ~10 Ω – 1 MΩ |
| Kapacitet | punjenje kroz R = 10 kΩ | C = τ / R | 0,1–300 µF |

**Kapacitet:** kondenzator se isprazni (GPIO 26 na LOW kroz 220 Ω), pa se puni
(GPIO 25 na HIGH kroz 10 kΩ). Mjeri se vrijeme dok napon ne dođe do 63,2 %
od 3,3 V, što je ADC vrijednost 2588. To vrijeme je vremenska konstanta τ = R·C,
pa je C = τ / R. Mjerenje je mašina stanja (PRAŽNJENJE → PUNJENJE), pa ne
blokira ostatak programa.

## ADS1115

ADC na ESP32 je nelinearan, posebno blizu 0 V i 3,3 V. Zato pravi hardver za
napon, struju i otpor koristi spoljašnji 16-bitni A/D konvertor **ADS1115**
(`KORISTI_ADS1115 1` u `config.h`, biblioteka Adafruit ADS1X15):

- 16 bita i linearan; sa pojačanjem 1 (±4,096 V) korak je 0,125 mV,
- ugrađeno pojačanje: za struju ±0,256 V (korak 7,8 µV), pa šant može biti
  samo 1 Ω i skoro ne utiče na struju u kolu (problem iz maturskog rada),
- na istoj I2C magistrali kao LCD (adresa 0x48), ne troši nove pinove.

Kapacitet se i dalje mjeri ugrađenim ADC-om na GPIO 33: ADS1115 radi najviše
860 očitavanja u sekundi, a za mjerenje vremena punjenja važnija je brzina od
preciznosti. Wokwi nema ADS1115, pa je u simulaciji `KORISTI_ADS1115 0`
(kombinacija `SIMULACIJA 1` i `KORISTI_ADS1115 1` javlja grešku pri buildu).

## Veza sa maturskim radom

Projekat je nastavak maturskog rada "Izgradnja multimetra pomoću platforme
Arduino" (2024). Mjerna kola su ista, a mijenja se mikrokontroler i dodaje IoT:

| | Maturski (Arduino Uno) | Ovaj projekat (ESP32) |
|---|---|---|
| ADC | 10 bita, 0–1023, 0–5 V | 12 bita (ESP32) ili 16 bita (ADS1115) |
| Najmanji korak napona | 5 V / 1023 ≈ 4,9 mV | 0,8 mV (ESP32), 0,125 mV (ADS1115) |
| Djelitelj napona | faktor 11 (u kodu `5.0 * 11 / 1023`) | isti, R1 = 100 kΩ, R2 = 10 kΩ |
| Šant | 36,67 Ω (3 × 110 Ω) i 220 Ω | 1 Ω sa ADS1115, 36,67 Ω bez njega |
| Rref za otpor | 1 kΩ, 10 kΩ, 1 MΩ | 10 kΩ |
| Kondenzator | R = 10 kΩ, 220 Ω, prag 648 od 1023 | isto, prag 2588 od 4095 |
| Prikaz | Serial Monitor na računaru | LCD 16x2 + BIPApi |
| Program | `while` petlje i `delay()` | `millis()` i mašina stanja |
| Pogrešna očitavanja | nema filtera | Z-score filter |
| Upozorenje | nema | LED, zujalica, poruka na `alarm` |
| Daljinsko upravljanje | nema | komande sa servera |

U maturskom je formula za kapacitet napisana kao C = R1 / τ, a tačno je
**C = τ / R1** (τ = R·C). Kod u maturskom je računao tačno (`proteklo / R1`).

Rezultati iz maturskog pokazuju i ograničenja koja važe i ovdje: šant od 220 Ω
previše smanjuje struju u kolu, pa je 36,67 Ω bio bolji izbor, a otpor se
najtačnije mjeri kad je Rref blizu mjerenog otpora.

## Simulacija u Wokwiju

Wokwi ne simulira djelitelj napona ni RC kolo, a nema ni kondenzator. Zato
(`SIMULACIJA 1` u `config.h`):

- četiri potenciometra daju izlazne napone mjernih kola (0–3,3 V na GPIO 34, 35, 32 i 33),
  a mjeri ih ugrađeni ADC, jer Wokwi nema ADS1115 (`KORISTI_ADS1115 0`),
- za kapacitet potenciometar bira "nepoznati" kondenzator od 100 nF do 100 µF (logaritamski), a
  napon na kondenzatoru računa se po zakonu punjenja `V(t) = Vcc · (1 − e^(−t/RC))`.
  Algoritam mjerenja (pražnjenje, punjenje, čekanje 63,2 %, C = τ/R) isti je kao
  na pravom hardveru,
- `SIMULIRAJ_SMETNJE 1` ubacuje lažne skokove u oko 2 % očitavanja, da se vidi
  rad Z-score filtera (u Serial Monitoru: `Z-score: odbaceno ocitavanje`).

Prava mjerna kola su na električnoj šemi. Za pravi hardver: `SIMULACIJA 0` i `KORISTI_ADS1115 1`.

## Z-score filter

Za napon, struju i otpor čuva se zadnjih 20 očitavanja. Novo očitavanje x se
odbacuje ako je `|z| = |x − srednja| / σ > 3`. Ako 5 očitavanja zaredom odstupa,
signal se stvarno promijenio (npr. okrenut potenciometar), pa se prozor puni
ispočetka. Na ekranu je srednja vrijednost prozora.

## FreeRTOS zadaci

HTTP zahtjev čeka odgovor servera, ponekad i nekoliko sekundi. Da za to vrijeme
ne stanu ekran, tasteri i mjerenje, program je podijeljen na dva zadatka
(isti obrazac kao primjer "Car blinker simulation with Tasks" sa predavanja):

| Zadatak | Jezgro | Šta radi |
|---|---|---|
| `loop()` (Arduino loopTask) | 1 | mjerenje, LCD, LED, zujalica, tasteri, izvršavanje komandi |
| `MrezaTask` | 0 | slanje mjerenja, čitanje komandi i vremena sa servera |

Zadaci ne dijele objekte, nego razmjenjuju podatke preko dva reda (`QueueHandle_t`):

- `redSlanja`: `loop()` stavi mjerenje (`xQueueSend`), `MrezaTask` ga uzme i pošalje,
- `redKomandi`: `MrezaTask` stavi komandu sa servera, `loop()` je izvrši.

`MrezaTask` se pravi u `setup()` sa `xTaskCreatePinnedToCore` i u svakom krugu
radi `vTaskDelay(pdMS_TO_TICKS(10))`, pa ostaje vremena i WiFi steku na jezgru 0.
Mjerenje kapaciteta na jezgru 1 više ne zavisi od mreže.

## Komunikacija (BIPApi)

| Šta | Zahtjev | Primalac |
|---|---|---|
| Mjerenje, svakih 60 s i na taster POŠALJI | POST `Message` | `iot2025` |
| Alarm, odmah kad vrijednost pređe prag (najviše jednom u minuti) | POST `Message` | `alarm` |
| Komande, provjera svakih 5 s i odmah pri pokretanju | GET `Message?recipient=multimetar-5-24&count=1` (vraća najnoviju poruku) | — |
| Vrijeme, na startu i svaki sat | GET `Time?format=unix` | — |

POST i GET za `Message` šalju ključ u zaglavlju `x-functions-key`.

**Poruka mjerenja** (`messageText`, najviše 100 znakova):

```json
{"time":1764946800,"mode":"V","value":12.345,"unit":"V","alarm":1,"crc":"AD"}
```

- `mode`: V, I, R ili C; `unit`: V, mA, ohm ili uF
- `value`: `"OL"` kad je otpor ili kapacitet van opsega
- `crc`: CRC8 (polinom 0x07) nad tekstom `time;mode;value;alarm`,
  npr. `1764946800;V;12.345;1`. Primalac sastavi isti tekst iz polja i uporedi CRC.
  Ako se nešto promijenilo usput, CRC se ne slaže.

**Komande** (poruka za primaoca `multimetar-5-24`):

| Komanda | Šta radi |
|---|---|
| `MODE V`, `MODE I`, `MODE R`, `MODE C` | mijenja režim |
| `THR 5.5` | prag za trenutni režim (u V, mA, ohm ili uF) |
| `SEND` | odmah šalje mjerenje |

ESP32 izvršava samo nove komande: pamti zadnji odgovor servera, a komandu koja
je čekala prije uključenja preskače. Komande se obrađuju kao u primjeru
"Komandni procesor za Serial": tabela sa imenom komande i funkcijom koja je izvršava.

## Alat `tools/poruke.py`

```
set BIPAPI_KLJUC=...                 (Linux/Mac: export BIPAPI_KLJUC=...)
python tools/poruke.py citaj 10      zadnjih 10 mjerenja i provjera CRC-a
python tools/poruke.py komanda "MODE R"
```

## Tasteri, LED i zujalica

- **REŽIM** prebacuje V → I → R → C → V
- **POŠALJI** odmah šalje mjerenje na `iot2025`
- zelena LED svijetli kad je sve u redu, crvena kad je alarm; zujalica tada
  pišti 200 ms svake sekunde
