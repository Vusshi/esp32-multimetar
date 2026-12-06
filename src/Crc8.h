#pragma once
#include <stdint.h>
#include <stddef.h>

uint8_t crc8(const uint8_t *podaci, size_t duzina);
uint8_t crc8(const char *tekst);
