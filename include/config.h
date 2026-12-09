#pragma once

// 1 = Wokwi: potenciometri umjesto mjernih kola, kondenzator po modelu RC kola
// 0 = pravi hardver
#define SIMULACIJA 1

// lažni skokovi u simulaciji, da se vidi rad Z-score filtera
#define SIMULIRAJ_SMETNJE 1

// Napon, struja i otpor:
// 0 = ugrađeni ADC na ESP32 (12 bita, nelinearan na krajevima opsega)
// 1 = ADS1115 na I2C (16 bita, sa pojačanjem); za kapacitet uvijek ESP32
#define KORISTI_ADS1115 0

#if SIMULACIJA && KORISTI_ADS1115
#error "Wokwi nema ADS1115: u simulaciji mora biti KORISTI_ADS1115 0"
#endif

// Analogni ulazi su na ADC1 (GPIO 32-39), jer ADC2 ne radi dok je WiFi uključen.
const int PIN_NAPON     = 34;
const int PIN_STRUJA    = 35;
const int PIN_OTPOR     = 32;
const int PIN_KAPACITET = 33;

const int PIN_PUNJENJE   = 25;
const int PIN_PRAZNJENJE = 26;

const int PIN_LED_OK    = 16;
const int PIN_LED_ALARM = 17;
const int PIN_ZUJALICA  = 27;

const int PIN_TASTER_REZIM   = 18;
const int PIN_TASTER_POSALJI = 19;

const int LCD_ADRESA = 0x27;   // SDA = 21, SCL = 22

// ADS1115 je na istoj I2C magistrali kao LCD
const int ADS_ADRESA      = 0x48;
const int ADS_KANAL_NAPON  = 0;   // A0
const int ADS_KANAL_STRUJA = 1;   // A1
const int ADS_KANAL_OTPOR  = 2;   // A2

// Mjerna kola (iste vrijednosti kao u maturskom radu)
const float VCC        = 3.3;
const int   ADC_MAX    = 4095;      // 12-bitni ADC

const float R1         = 100000.0;  // djelitelj napona, faktor (R1 + R2) / R2 = 11
const float R2         = 10000.0;
#if KORISTI_ADS1115
const float RS         = 1.0;       // uz pojačanje 16 (±0,256 V) dovoljan je mali šant
#else
const float RS         = 36.67;     // šant iz maturskog: 3 x 110 oma paralelno
#endif
const float RREF       = 10000.0;
const float R_PUNJENJA = 10000.0;

// 63,2 % od 4095: tada je prošlo τ = R·C
const int   ADC_TAU    = 2588;

// Pragovi alarma, mijenjaju se komandom THR
const float PRAG_NAPON     = 12.0;      // V
const float PRAG_STRUJA    = 0.05;      // A
const float PRAG_OTPOR     = 100000.0;  // oma
const float PRAG_KAPACITET = 80e-6;     // F

// Periodi u ms
const unsigned long PERIOD_OCITAVANJA  = 50;
const unsigned long PERIOD_EKRANA      = 300;
const unsigned long PERIOD_TELEMETRIJE = 60000;
const unsigned long PRVO_SLANJE        = 15000;
const unsigned long PERIOD_KOMANDI     = 5000;
const unsigned long RAZMAK_ALARMA      = 60000;
const unsigned long PERIOD_VREMENA     = 3600000;

// Z-score filter
const int   PROZOR_FILTERA = 20;
const float Z_GRANICA      = 3.0;
const int   MAX_ODBACENIH  = 5;   // toliko odstupanja zaredom = signal se stvarno promijenio

// Server ponekad odgovara sporije od 5 s (koliko HTTPClient čeka po defaultu),
// pa bi čitanje prekinulo sa greškom -11 (read timeout).
const unsigned int HTTP_TIMEOUT_MS = 10000;

#define BIPAPI_SERVER        "https://bipfunctionns2024.azurewebsites.net/api/"
#define PRIMALAC_TELEMETRIJA "iot2025"
#define PRIMALAC_ALARM       "alarm"
#define PRIMALAC_KOMANDE     "multimetar-5-24"
