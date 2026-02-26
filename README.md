# Pico 2 W - Hästfordon Kontrollsystem

Detta system mäter hydrauliskt tryck och hastighet på en vagn samt styr en magnetventil via BLE (Bluetooth Low Energy) eller automatik.

## Hastighetsfiltrering (Gung-skydd)
Då hästar ofta rör sig fram och tillbaka ("gungar") kan en vanlig magnetsensor ge felaktiga utslag. Detta program använder **Acceleration-validering**:
* **Logik:** Om hastigheten hoppar för snabbt (t.ex. från 0 till 20 km/h på 0.2 sek) ignoreras värdet.
* **Resultat:** Systemet visar endast hastighet när hjulet faktiskt snurrar i en jämn riktning.

## Kalibrering
I koden finns variabler för att justera filtrets känslighet:
* `MAX_ACCELERATION`: Sänk detta värde (t.ex. till 5.0) om gung fortfarande ger utslag. Höj det (t.ex. till 12.0) om hästen är extremt explosiv i starten.
* `HJUL_OMKRETS`: Ställ in hjulets faktiska omkrets i meter.

## Kopplingsschema (Pins)
- **Pin 13:** Magnetsensor (Hastighet)
- **Pin 26:** Trycksensor (0-3.3V)
- **Pin 15:** Ventilutgång (Relä)
- **Pin 14:** Fotpedal (Nödstopp/Lås)
- **Pin 12:** Lägesväljare (Hög = BLE-styrning, Låg = Auto)
- **Pin 11:** Reset-knapp (Låser upp efter nödstopp)

## Installation
1. Installera **Arduino Mbed OS RP2040** kortstöd.
2. Installera biblioteket `BLE-Library`.
3. Ladda upp och övervaka via Serial Monitor (115200 baud).
