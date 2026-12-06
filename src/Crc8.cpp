#include "Crc8.h"
#include <string.h>

// CRC8, polinom 0x07 (kao u materijalima sa predavanja)
uint8_t crc8(const uint8_t *podaci, size_t duzina) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < duzina; i++) {
        crc ^= podaci[i];
        for (int b = 0; b < 8; b++) {
            if (crc & 0x80) crc = (crc << 1) ^ 0x07;
            else            crc <<= 1;
        }
    }
    return crc;
}

uint8_t crc8(const char *tekst) {
    return crc8((const uint8_t *)tekst, strlen(tekst));
}
