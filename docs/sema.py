"""Električna šema ESP32 IoT multimetra (pravi hardver).

Pokretanje:  python docs/sema.py   (treba: pip install schemdraw)
Pravi sema.png, sema.svg i sema.pdf u folderu docs.
Veze između blokova su označene imenima mreža (npr. GPIO34):
svi priključci sa istim imenom su spojeni.
"""
import os
import schemdraw
import schemdraw.elements as elm

FOLDER = os.path.dirname(os.path.abspath(__file__))


def mreza(d, ime, strana="right"):
    """Mala oznaka mreže na kraju žice (kružić + ime)."""
    d.add(elm.Dot(open=True).label(ime, loc=strana, fontsize=10, color="#1f3864"))


def naslov_bloka(d, xy, tekst):
    d.add(elm.Label().at(xy).label(tekst, fontsize=12, halign="left"))


with schemdraw.Drawing(show=False) as d:
    d.config(fontsize=11, unit=2.2, font="DejaVu Sans")

    # ---------------------------------------------------------------
    # ESP32 DOIT DevKit V1
    # ---------------------------------------------------------------
    esp = elm.Ic(
        pins=[
            elm.IcPin(name="GPIO26", side="left", anchorname="P26"),
            elm.IcPin(name="GPIO25", side="left", anchorname="P25"),
            elm.IcPin(name="GPIO33", side="left", anchorname="P33"),
            elm.IcPin(name="GPIO22 (SCL)", side="right", anchorname="P22"),
            elm.IcPin(name="GPIO21 (SDA)", side="right", anchorname="P21"),
            elm.IcPin(name="GPIO19", side="right", anchorname="P19"),
            elm.IcPin(name="GPIO18", side="right", anchorname="P18"),
            elm.IcPin(name="GPIO27", side="right", anchorname="P27"),
            elm.IcPin(name="GPIO17 (TX2)", side="right", anchorname="P17"),
            elm.IcPin(name="GPIO16 (RX2)", side="right", anchorname="P16"),
            elm.IcPin(name="3V3", side="top", anchorname="P3V3"),
            elm.IcPin(name="VIN", side="top", anchorname="PVIN"),
            elm.IcPin(name="GND", side="bottom", anchorname="PGND"),
        ],
        edgepadW=4.5, edgepadH=1.2, pinspacing=1.0, leadlen=1.0,
        label="ESP32\nDOIT DevKit V1", lsize=14,
    ).at((0, 0))
    d.add(esp)

    for a, ime in [("P33", "GPIO33"), ("P25", "GPIO25"), ("P26", "GPIO26")]:
        d.here = getattr(esp, a)
        mreza(d, ime, "left")
    for a, ime in [("P16", "GPIO16"), ("P17", "GPIO17"), ("P27", "GPIO27"),
                   ("P18", "GPIO18"), ("P19", "GPIO19"), ("P21", "SDA"), ("P22", "SCL")]:
        d.here = getattr(esp, a)
        mreza(d, ime, "right")
    d.here = esp.P3V3
    mreza(d, "3V3", "top")
    d.here = esp.PVIN
    mreza(d, "5V", "top")
    d.here = esp.PGND
    d.add(elm.Ground())

    # ---------------------------------------------------------------
    # Lijevo: mjerna kola
    # ---------------------------------------------------------------
    X0 = -17   # lijeva kolona
    X1 = -10   # desna kolona mjernih kola

    # Napon: djelitelj R1/R2
    naslov_bloka(d, (X0 - 1, 9.5), "Napon (0–36 V)")
    d.add(elm.Dot(open=True).at((X0, 8)).label("U+", loc="left"))
    d.add(elm.Resistor().down().label("R1\n100 kΩ", loc="bottom"))
    n = d.add(elm.Dot())
    d.add(elm.Resistor().down().label("R2\n10 kΩ", loc="bottom"))
    d.add(elm.Ground())
    d.add(elm.Line().at(n.center).right().length(2))
    mreza(d, "A0")

    # Struja: šant Rs prema GND
    naslov_bloka(d, (X1 - 1, 9.5), "Struja (do 250 mA)")
    d.add(elm.Dot(open=True).at((X1, 8)).label("I ulaz", loc="left"))
    d.add(elm.Line().down().length(1.2))
    n = d.add(elm.Dot())
    d.add(elm.Resistor().down().label("Rs\n1 Ω", loc="bottom"))
    d.add(elm.Ground())
    d.add(elm.Line().at(n.center).right().length(2))
    mreza(d, "A1")

    # Otpor: Rx prema 3,3 V, Rref prema GND
    naslov_bloka(d, (X0 - 1, -1.5), "Otpor")
    d.add(elm.Vdd().at((X0, -2.5)).label("3,3 V"))
    d.add(elm.Line().at((X0, -2.5)).down().length(0.6))
    d.add(elm.Dot(open=True))
    d.add(elm.Resistor().down().label("Rx\n(mjereni)", loc="bottom"))
    d.add(elm.Dot(open=True))
    d.add(elm.Line().down().length(0.6))
    n = d.add(elm.Dot())
    d.add(elm.Resistor().down().label("Rref\n10 kΩ", loc="bottom"))
    d.add(elm.Ground())
    d.add(elm.Line().at(n.center).right().length(2))
    mreza(d, "A2")

    # Kapacitet: punjenje kroz 10 kΩ, pražnjenje kroz 220 Ω
    naslov_bloka(d, (X1 - 1, -1.5), "Kapacitet")
    d.here = (X1 - 2.2, -3.2)
    mreza(d, "GPIO25", "left")
    d.add(elm.Resistor().right().label("R 10 kΩ\n(punjenje)", loc="top"))
    n = d.add(elm.Dot())
    d.add(elm.Line().right().length(2.8))
    j = d.add(elm.Dot())
    d.add(elm.Line().right().length(1.2))
    mreza(d, "GPIO33")
    d.add(elm.Resistor().at(j.center).down().label("220 Ω\n(pražnjenje)", loc="bottom"))
    mreza(d, "GPIO26")
    d.add(elm.Line().at(n.center).down().length(0.6))
    d.add(elm.Dot(open=True))
    d.add(elm.Capacitor(polar=True).down().label("Cx\n(mjereni)", loc="bottom"))
    d.add(elm.Dot(open=True))
    d.add(elm.Line().down().length(0.6))
    d.add(elm.Ground())

    # ---------------------------------------------------------------
    # Desno: izlazi, tasteri, LCD
    # ---------------------------------------------------------------
    X2 = 12
    X3 = 17

    naslov_bloka(d, (X2 - 1, 9.5), "Signalizacija")
    for i, (gpio, boja, ime) in enumerate([("GPIO16", "zelena", "LED OK"),
                                           ("GPIO17", "crvena", "LED ALARM")]):
        x = X2 + i * 3
        d.here = (x, 8)
        mreza(d, gpio, "top")
        d.add(elm.LED().down().label(f"{ime}\n({boja})", loc="bottom"))
        d.add(elm.Resistor().down().label("220 Ω", loc="bottom"))
        d.add(elm.Ground())

    d.here = (X2 + 7.5, 8)
    mreza(d, "GPIO27", "top")
    d.add(elm.Line().down().length(0.8))
    d.add(elm.Speaker().down().label("Zujalica", loc="bottom"))
    d.add(elm.Ground())

    naslov_bloka(d, (X2 - 1, -1.5), "Tasteri (INPUT_PULLUP)")
    for i, (gpio, ime) in enumerate([("GPIO18", "REŽIM"), ("GPIO19", "POŠALJI")]):
        x = X2 + i * 3
        d.here = (x, -2.5)
        mreza(d, gpio, "top")
        d.add(elm.Button().down().label(ime, loc="bottom"))
        d.add(elm.Ground())

    naslov_bloka(d, (X3 + 1, -1.5), "LCD 16x2 (I2C, 0x27)")
    for i, (pin, mr) in enumerate([("VCC", "5V"), ("SDA", "SDA"), ("SCL", "SCL"), ("GND", None)]):
        y = -3 - i * 1.0
        d.here = (X3 + 1.5, y)
        if mr:
            mreza(d, mr, "left")
        d.add(elm.Line().right().length(1.5).label(pin, loc="top", fontsize=9))
        if mr is None:
            d.add(elm.Line().at((X3 + 1.5, y)).down().length(0.5))
            d.add(elm.Ground())
    tacke = [(X3 + 3, -2.4), (X3 + 7, -2.4), (X3 + 7, -6.6), (X3 + 3, -6.6), (X3 + 3, -2.4)]
    for p1, p2 in zip(tacke, tacke[1:]):
        d.add(elm.Line().at(p1).to(p2))
    d.add(elm.Label().at((X3 + 5, -4.5)).label("LCD 16x2\nPCF8574"))

    # ADS1115: napon, struja i otpor
    naslov_bloka(d, (X2 - 1, -8.6), "ADS1115 (16 bita, I2C 0x48)")
    ads = elm.Ic(
        pins=[elm.IcPin(name="A3", side="left", anchorname="A3"),
              elm.IcPin(name="A2", side="left", anchorname="A2"),
              elm.IcPin(name="A1", side="left", anchorname="A1"),
              elm.IcPin(name="A0", side="left", anchorname="A0"),
              elm.IcPin(name="ADDR", side="right", anchorname="ADDR"),
              elm.IcPin(name="SCL", side="right", anchorname="SCL"),
              elm.IcPin(name="SDA", side="right", anchorname="SDA"),
              elm.IcPin(name="VDD", side="top", anchorname="VDD"),
              elm.IcPin(name="GND", side="bottom", anchorname="GND")],
        edgepadW=2.0, edgepadH=0.6, pinspacing=1.0, leadlen=1.0, label="ADS1115",
    ).theta(0).at((X2 + 2, -15))
    d.add(ads)
    for a in ["A0", "A1", "A2"]:
        d.here = getattr(ads, a)
        mreza(d, a, "left")
    for a in ["SDA", "SCL"]:
        d.here = getattr(ads, a)
        mreza(d, a, "right")
    d.here = ads.VDD
    mreza(d, "3V3", "top")
    d.here = ads.GND
    d.add(elm.Ground())
    d.add(elm.Line().at(ads.ADDR).right().length(0.6))
    d.add(elm.Ground())

    # Naslov
    d.add(elm.Label().at((-18, 12)).label(
        "ESP32 IoT multimetar – električna šema    Vukašin Todorović, 5/24",
        fontsize=14, halign="left"))

    d.add(elm.Label().at((-18, -13)).label(
        "Priključci sa istim imenom (npr. A0, SDA, 5V) su spojeni.\n"
        "ADS1115 mjeri napon, struju i otpor (KORISTI_ADS1115 1), a kapacitet mjeri ESP32 na GPIO 33.\n"
        "U Wokwi simulaciji (bez ADS1115) potenciometri daju ove napone na GPIO 34, 35, 32 i 33.",
        fontsize=10, halign="left"))

    d.save(os.path.join(FOLDER, "sema.svg"))
    d.save(os.path.join(FOLDER, "sema.pdf"))
    d.save(os.path.join(FOLDER, "sema.png"), dpi=150)
    print("Sačuvano: docs/sema.png, sema.svg i sema.pdf")
