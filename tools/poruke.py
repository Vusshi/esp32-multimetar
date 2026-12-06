"""Alat za BIPApi poruke multimetra.

Upotreba:
    python poruke.py citaj [broj]        - zadnjih N mjerenja + provjera CRC8
    python poruke.py komanda "MODE R"    - pošalji komandu multimetru

Ključ se čita iz promjenljive okruženja BIPAPI_KLJUC (nikad ga ne upisuj u kod):
    Windows:  set BIPAPI_KLJUC=...
    Linux/Mac: export BIPAPI_KLJUC=...
"""
import json
import os
import sys
import urllib.parse
import urllib.request

SERVER = "https://bipfunctionns2024.azurewebsites.net/api/"
POSILJALAC = "VukasinTodorovic"
PRIMALAC_TELEMETRIJA = "iot2025"
PRIMALAC_KOMANDE = "multimetar-5-24"


def crc8(podaci: bytes) -> int:
    """Isti CRC8 (polinom 0x07) kao u firmveru."""
    crc = 0
    for b in podaci:
        crc ^= b
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def provjeri_crc(m: dict) -> bool:
    vrijednost = m["value"]
    if not isinstance(vrijednost, str):
        # broj se formatira isto kao na ESP32 (V: 3 decimale; mA: 2; ohm: 1; uF: 3)
        decimala = {"V": 3, "mA": 2, "ohm": 1, "uF": 3}[m["unit"]]
        vrijednost = f"{vrijednost:.{decimala}f}"
    tekst = f"{m['time']};{m['mode']};{vrijednost};{m['alarm']}"
    return f"{crc8(tekst.encode()):02X}" == m["crc"]


def zahtjev(url, podaci=None):
    kljuc = os.environ.get("BIPAPI_KLJUC")
    if not kljuc:
        sys.exit("Postavi BIPAPI_KLJUC (vidi uputstvo na vrhu fajla)")
    zaglavlja = {"x-functions-key": kljuc, "Content-Type": "application/json"}
    tijelo = json.dumps(podaci).encode() if podaci else None
    req = urllib.request.Request(url, data=tijelo, headers=zaglavlja)
    with urllib.request.urlopen(req) as odgovor:
        return odgovor.read().decode()


def citaj(broj: int):
    upit = urllib.parse.urlencode({
        "recipient": PRIMALAC_TELEMETRIJA, "sender": POSILJALAC,
        "count": broj,
    })
    odgovor = json.loads(zahtjev(SERVER + "Message?" + upit))
    poruke = odgovor if isinstance(odgovor, list) else [odgovor]

    print(f"{'vrijeme':>12} {'rezim':>5} {'vrijednost':>12} {'alarm':>5}  CRC")
    for p in poruke:
        try:
            m = json.loads(p["messageText"])
        except (KeyError, ValueError):
            continue  # nije poruka multimetra
        status = "OK" if provjeri_crc(m) else "GRESKA"
        print(f"{m['time']:>12} {m['mode']:>5} {str(m['value']):>8} {m['unit']:<3} "
              f"{m['alarm']:>5}  {status}")


def komanda(tekst: str):
    zahtjev(SERVER + "Message", {
        "sender": POSILJALAC, "recipient": PRIMALAC_KOMANDE, "messageText": tekst,
    })
    print(f"Poslana komanda: {tekst}")


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "citaj":
        citaj(int(sys.argv[2]) if len(sys.argv) > 2 else 10)
    elif len(sys.argv) == 3 and sys.argv[1] == "komanda":
        komanda(sys.argv[2])
    else:
        print(__doc__)
