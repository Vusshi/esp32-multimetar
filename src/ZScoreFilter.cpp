#include "ZScoreFilter.h"
#include <math.h>

// Potenciometar nema šuma, pa bi σ bila 0 i svako pomjeranje bi bilo "greška".
static const float MIN_DEVIJACIJA = 8.0;

void ZScoreFilter::reset() {
    indeks = 0;
    broj = 0;
    odbacenihZaredom = 0;
}

void ZScoreFilter::upisi(int x) {
    prozor[indeks] = x;
    indeks = (indeks + 1) % PROZOR_FILTERA;
    if (broj < PROZOR_FILTERA) broj++;
}

float ZScoreFilter::srednja() const {
    if (broj == 0) return 0;
    long suma = 0;
    for (int i = 0; i < broj; i++) suma += prozor[i];
    return (float)suma / broj;
}

float ZScoreFilter::standardnaDevijacija() const {
    float s = srednja();
    float suma = 0;
    for (int i = 0; i < broj; i++) {
        float d = prozor[i] - s;
        suma += d * d;
    }
    return sqrt(suma / broj);
}

bool ZScoreFilter::dodaj(int x) {
    // premalo podataka za statistiku
    if (broj < PROZOR_FILTERA / 2) {
        upisi(x);
        return true;
    }

    float sd = standardnaDevijacija();
    if (sd < MIN_DEVIJACIJA) sd = MIN_DEVIJACIJA;
    float z = (x - srednja()) / sd;

    if (fabs(z) <= Z_GRANICA) {
        odbacenihZaredom = 0;
        upisi(x);
        return true;
    }

    odbacenihUkupno++;
    odbacenihZaredom++;
    if (odbacenihZaredom >= MAX_ODBACENIH) {
        reset();
        upisi(x);
        return true;
    }
    return false;
}
