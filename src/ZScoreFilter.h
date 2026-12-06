// z = (x - srednja) / σ. Očitavanje sa |z| > Z_GRANICA se odbacuje.
// Ako MAX_ODBACENIH očitavanja zaredom odstupa, signal se stvarno promijenio
// i prozor kreće ispočetka.
#pragma once

#include "config.h"

class ZScoreFilter {
public:
    void reset();
    bool dodaj(int x);   // false = odbačeno
    float srednja() const;
    bool imaPodataka() const { return broj > 0; }
    unsigned long ukupnoOdbacenih() const { return odbacenihUkupno; }

private:
    float standardnaDevijacija() const;
    void upisi(int x);

    int prozor[PROZOR_FILTERA];
    int indeks = 0;
    int broj = 0;
    int odbacenihZaredom = 0;
    unsigned long odbacenihUkupno = 0;
};
