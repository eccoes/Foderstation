# Automatisk foderautomat – kopplingsschema och pinout (ESPHome)

Dokumentation för elskåp, kraftmatning, nödstopp, ställdon, sensorer och GPIO för en foderautomat med två luckor. Styrkortet är ett **Waveshare ESP32-S3-POE-ETH-8DI-8RO-C**.

> [!WARNING]
> **Nödstoppet bryter reläspolarna, inte själva motorströmmen.** Om en reläkontakt i en motormodul bränner fast kan ställdonet fortsätta gå trots intryckt nödstopp. Ställdonen trycker med upp till 3000 N. Kan luckan klämma en människa eller ett djur bör nödstoppet även bryta matningen till `F1` och `F2`, till exempel med ett säkerhetsrelä och kontaktorer.

> [!CAUTION]
> 230 V-delen ska kopplas spänningslös. Fast anslutning till elnätet ska göras av ett registrerat elinstallationsföretag.

> [!NOTE]
> **Klämlisten stoppar luckan via ESPHome.** Hänger sig styrkortet under stängning stoppar den inte luckan.

## Innehåll

1. [Kopplingsschema](#1-kopplingsschema)
2. [Styrkortet](#2-styrkortet)
3. [Komponentlista](#3-komponentlista)
4. [Kraftmatning](#4-kraftmatning)
5. [Nödstopp](#5-nödstopp-12v_safe)
6. [Ställdon och polvändning](#6-ställdon-och-polvändning)
7. [Pinout för ESPHome](#7-pinout-för-esphome)
8. [Plintplan](#8-plintplan)
9. [Krav på mjukvaran](#9-krav-på-mjukvaran)
10. [Driftsättning](#10-driftsättning)
11. [Kontrollera innan inkoppling](#11-kontrollera-innan-inkoppling)

---

## 1. Kopplingsschema

Färgerna betyder samma sak i alla bilder: **röd** = +12 V, **orange** = +12V_SAFE (bryts av nödstoppet), **svart** = 0 V, **lila** = signal eller motorledare, **brun** = 230 V AC. En fylld punkt betyder att ledningarna är ihopkopplade. En båge betyder att de korsar varandra utan kontakt.

### 1.1 Översikt

![Översikt över kraftfördelningen](docs/images/kopplingsschema-1-oversikt.svg)

### 1.2 Ställdon, relämodul och nödstopp

![Koppling av ställdon 1 med relämodul och nödstopp](docs/images/kopplingsschema-2-stalldon.svg)

### 1.3 Sensorer och ingångar

![Koppling av sensorer till DI1–DI8](docs/images/kopplingsschema-3-ingangar.svg)

### 1.4 Signaltorn

![Koppling av signaltorn till RO5–RO8](docs/images/kopplingsschema-4-signaltorn.svg)

---

## 2. Styrkortet

<img src="docs/images/waveshare-esp32-s3-poe-eth-8di-8ro.jpg" alt="Waveshare ESP32-S3-POE-ETH-8DI-8RO med numrerade delar" width="640">

| Nr | Del | Används här till |
| :---: | :--- | :--- |
| 1 | ESP32-S3 | Kör ESPHome |
| 2 | Reläer | `RO1`–`RO8` |
| 3 | Optokopplare för reläer | – |
| 4 | RESET-knapp | Omstart |
| 5 | Anslutning för PoE-modul | – |
| 6 | BOOT-knapp (`GPIO0`) | Håll in vid flashning om kortet inte hittas |
| 7 | Spänningsomvandlare | – |
| 8 | Digital isolation | – |
| 9 | Isolerad matning | – |
| 10 | Dubbelriktade optokopplare för ingångar | Gör att PNP-givare fungerar |
| 11 | Batterikontakt för RTC | Håller klockan igång vid strömavbrott |
| 12 | Summer (`GPIO46`) | Larm i skåpet |
| **13** | **Digitala ingångar** | **Sensorer och nödstopp, `DI1`–`DI8` + `COM`** |
| **14** | **28-polig stiftlist (2 × 14)** | **Temperatursensor** |
| 15 | Statuslysdioder | – |
| 16 | USB-C | Första flashningen |
| 17 | RGB-lysdiod WS2812 (`GPIO38`) | Status i skåpet |
| **18** | **Nätverksport (RJ45, PoE)** | **Nätverk** |
| 19 | Antennkontakt | Wi-Fi, behövs inte vid kabelanslutning |
| **20** | **DC-matning 7–36 V** | **12 V från PSU 1 via 2 A säkring** |
| 21 | CAN på `-C`, RS485 på kortet utan `-C` | Reserv |
| 22 | Bygel för 120 Ω-motstånd | Används inte |
| **23** | **Reläplintar** | **Tre skruvar per relä: `NO`, `COM` och `NC`** |

Bilden är märkt `ESP32-S3-POE-ETH-8DI-8RO`. `-C`-versionen har CAN i stället för RS485 vid nr 21–22. Följ alltid märkningen på ditt eget kort när du kopplar.

---

## 3. Komponentlista

| Antal | Komponent | Roll |
| :--- | :--- | :--- |
| 1 | Waveshare `ESP32-S3-POE-ETH-8DI-8RO-C` | Styrkort: Ethernet/PoE, 8 ingångar, 8 reläer, CAN |
| 2 | Mean Well `NDR-120-12` (12 V, 10 A, 120 W) | PSU 1: ställdon 1 + styrkort. PSU 2: ställdon 2 + sensorer/styrning |
| 2 | VEVOR linjärt ställdon 12 V DC, 3000 N, 500 mm, 5 mm/s | Lucka 1 och 2. Drar under 6 A, körtid ca 100 s enligt datablad, mäts på plats |
| 2 | 12 V 2-kanals relämodul med optokopplare (H/L-bygel) | Vänder polariteten till ställdonen |
| 2 | `P6KE18CA` (dubbelriktad TVS-diod, 600 W) | Tillval: dämpar gnistor och störningar, en per ställdon |
| 2 | `DZ47s-63Z-1P` 10 A DC-automatsäkring (polär) | `F1` och `F2` |
| 1 | Säkring 2 A med hållare | Waveshare `DC+` |
| 1 | Säkring 4 A med hållare | `PTFIX #2` |
| 1 | Nödstopp (NO/NC) | Bryter `+12V_SAFE` med NC-kontakten |
| 4 | Heschen M18 induktiv givare `LJ18A3-5-Z/BY` (PNP NO, 5 mm) | Känner av helt öppen och helt stängd lucka, två per lucka. Reagerar bara på metall |
| 2 | `ME-8111` brytare (1NO + 1NC) | Egenbyggd klämlist: #1 på lucka 1, #2 på lucka 2. Stoppar luckan om något kläms. NC-kontakten används |
| 1 | Signaltorn 12 V DC (röd, gul, grön, summer) | Status och förvarning |
| 1 | `TMP117`, `SHT4x` eller `DS18B20` | Temperatur, välj en |
| 1 | Motstånd 4,7 kΩ | Behövs bara för `DS18B20` |
| 2 | Phoenix Contact `PTFIX 6/18X2,5-NS35A` | `PTFIX #1` = 0 V, `PTFIX #2` = +12 V styr/sensor |
| 15 | Genomgångsplintar (DIN) | Plint 1–15 |
| 1 | Elskåp IP65 400 × 600 × 200 mm | Med DIN-skenor, kabelkanaler, ändplattor, ändstöd och kondensventil |

---

## 4. Kraftmatning

> [!IMPORTANT]
> Koppla **aldrig** ihop `+V` från PSU 1 och PSU 2. Bara `-V` kopplas ihop, på `PTFIX #1`.

### 230 V AC (1,5 mm²)

| Ledare | Väg |
| :--- | :--- |
| `L` (brun/svart) | Plint 1 → `L` på PSU 1 och PSU 2 |
| `N` (blå) | Plint 2 → `N` på PSU 1 och PSU 2 |
| `PE` (gul/grön) | Skyddsjordskruv i skåp och dörr, samt `PE` på PSU 1 och PSU 2 |

Jordfelsbrytare och säkring för 230 V sitter utanför skåpet och ingår inte i det här projektet.

Sätt ändplatta och mellanrum mellan 230 V-plintarna (1–2) och 12 V-plintarna (3–15).

### 12 V DC

| Från | Via | Till | Area |
| :--- | :--- | :--- | :--- |
| PSU 1 `+V` | `F1` 10 A | Relämodul 1: `R1 NO` + `R2 NO` | 2,5 mm² |
| PSU 1 `+V` | Säkring 2 A | Waveshare `DC+` | 0,75 mm² |
| PSU 2 `+V` | `F2` 10 A | Relämodul 2: `R1 NO` + `R2 NO` | 2,5 mm² |
| PSU 2 `+V` | Säkring 4 A | `PTFIX #2` | 1,5 mm² |
| PSU 1 `-V` och PSU 2 `-V` | – | `PTFIX #1` | 2,5 mm² |
| Waveshare `DC-` | – | `PTFIX #1` | 0,75 mm² |

* **Inställning:** PSU 1 = 12,0 V. PSU 2 = 12,8 V, vilket ger sensorerna marginal när motorn startar. `V ADJ` går från 12 till 14 V.
* **`F1` och `F2` är polära.** Anslut matningen från nätaggregatet på sidan märkt `+`.
* **Placera 2 A- och 4 A-säkringarna nära nätaggregatet**, så att den tunna kabeln skyddas i hela sin längd.
* **Överlast:** Nätaggregatet begränsar strömmen till cirka 10,5–13 A. `F1` och `F2` löser därför långsamt eller inte alls vid kortslutning på 12 V-sidan.
* **Mata kortet på ett sätt.** Schemat använder `DC+`/`DC-`. Anslut då nätverket till en port utan PoE.

---

## 5. Nödstopp (`+12V_SAFE`)

Nödstoppets NC-kontakt bryter matningen till motorreläernas spolar, styrsignalerna och statussignalen till styrkortet samtidigt.

| Från | Till | Funktion |
| :--- | :--- | :--- |
| `PTFIX #2` (+12 V) | Nödstopp NC, in | Matar nödstoppskretsen |
| Nödstopp NC, ut | Plint 7–9 (byglade) | Skapar `+12V_SAFE` |
| Plint 7 | `DC+` på relämodul 1 och 2 | Reläerna släpper vid nödstopp |
| Plint 8 | `COM` på `RO1`–`RO4` | Styrsignal till relämodulerna |
| Plint 9 | `DI7` (`GPIO10`) | `ON` = drift OK, `OFF` = nödstopp eller kabelbrott |

När reläerna släpper hamnar båda motorledarna på 0 V. Motorn blir strömlös och bromsas.

**Bygel på relämodulen:** schemat gäller läge **`H`** (high-level trigger). Väljer du `L` ska `COM` på `RO1`–`RO4` kopplas till `PTFIX #1` (0 V) i stället för plint 8. Blanda inte lägena.

---

## 6. Ställdon och polvändning

| Anslutning | Ställdon 1 (lucka 1) | Ställdon 2 (lucka 2) | Area |
| :--- | :--- | :--- | :--- |
| Relämodul `DC+` | Plint 7 | Plint 7 | 0,75 mm² |
| Relämodul `DC-` | `PTFIX #1` | `PTFIX #1` | 0,75 mm² |
| Relämodul `IN1` (öppna) | `RO1 NO` | `RO3 NO` | 0,75 mm² |
| Relämodul `IN2` (stäng) | `RO2 NO` | `RO4 NO` | 0,75 mm² |
| `R1 NO` + `R2 NO` (byglade) | `F1` ut | `F2` ut | 2,5 mm² |
| `R1 NC` + `R2 NC` (byglade) | `PTFIX #1` | `PTFIX #1` | 2,5 mm² |
| `R1 COM` → ställdon röd (+) | Plint 3 (`M1+`) | Plint 5 (`M2+`) | 2,5 mm² |
| `R2 COM` → ställdon svart (−) | Plint 4 (`M1-`) | Plint 6 (`M2-`) | 2,5 mm² |
| Tillval: `P6KE18CA` (valfri riktning) | Mellan plint 3 och 4 | Mellan plint 5 och 6 | – |

**TVS-dioderna är tillval.** Kopplingen fungerar utan dem, eftersom båda motorledarna läggs på 0 V när reläerna släpper. Medan reläkontakten växlar är motorn ändå bruten några millisekunder. Dioden dämpar spänningsspiken då, vilket sparar kontakterna och minskar störningar i skåpet.

### Så här rör sig ställdonet

| `IN1` | `IN2` | Motorledare + / − | Resultat |
| :---: | :---: | :---: | :--- |
| Av | Av | 0 V / 0 V | Stopp |
| **På** | Av | +12 V / 0 V | Öppnar |
| Av | **På** | 0 V / +12 V | Stänger |
| På | På | +12 V / +12 V | Stopp, ingen kortslutning. Spärras ändå i mjukvaran |

**Vila:** minst 20 minuter efter varje öppning eller stängning. Det är gott om marginal mot VEVORs 25 % intermittens, som kräver cirka 6–7 minuter efter drygt 2 minuters körning.

---

## 7. Pinout för ESPHome

### Reläer via I2C-expandern `TCA9554` (`0x20`)

Använd komponenten `pca9554`.

| Relä | Expander-pin | `COM` | `NO` | Funktion |
| :--- | :---: | :--- | :--- | :--- |
| `RO1` | 0 | Plint 8 (`+12V_SAFE`) | Relämodul 1 `IN1` | Öppna lucka 1 |
| `RO2` | 1 | Plint 8 (`+12V_SAFE`) | Relämodul 1 `IN2` | Stäng lucka 1 |
| `RO3` | 2 | Plint 8 (`+12V_SAFE`) | Relämodul 2 `IN1` | Öppna lucka 2 |
| `RO4` | 3 | Plint 8 (`+12V_SAFE`) | Relämodul 2 `IN2` | Stäng lucka 2 |
| `RO5` | 4 | `PTFIX #2` (+12 V) | Signaltorn röd | Larm/nödstopp |
| `RO6` | 5 | `PTFIX #2` (+12 V) | Signaltorn gul | Lucka i rörelse |
| `RO7` | 6 | `PTFIX #2` (+12 V) | Signaltorn grön | Drift OK |
| `RO8` | 7 | `PTFIX #2` (+12 V) | Signaltorn summer | Larm/förvarning |

Signaltornets gemensamma minus går till `PTFIX #1`. Har tornet gemensam plus: koppla dess plus till `PTFIX #2` och `COM` på `RO5`–`RO8` till `PTFIX #1`.

### Digitala ingångar

Kortets `COM` för ingångarna ska till `PTFIX #1` (0 V), eftersom givarna är PNP. Använd `inverted: true` och `mode: {input: true, pullup: true}` på alla ingångar.

| Ingång | GPIO | Komponent | Plint | `ON` betyder |
| :--- | :--- | :--- | :---: | :--- |
| `DI1` | `GPIO4` | M18 #1 | 10 | Lucka 1 öppen |
| `DI2` | `GPIO5` | M18 #2 | 11 | Lucka 1 stängd |
| `DI3` | `GPIO6` | M18 #3 | 12 | Lucka 2 öppen |
| `DI4` | `GPIO7` | M18 #4 | 13 | Lucka 2 stängd |
| `DI5` | `GPIO8` | Klämlist lucka 1, ME-8111 #1 (NC) | 14 | Fri (`OFF` = något kläms eller kabelbrott) |
| `DI6` | `GPIO9` | Klämlist lucka 2, ME-8111 #2 (NC) | 15 | Fri (`OFF` = något kläms eller kabelbrott) |
| `DI7` | `GPIO10` | Nödstopp (NC) | 9 | Drift OK (`OFF` = nödstopp eller kabelbrott) |
| `DI8` | `GPIO11` | Reserv | – | – |

M18-givarna: **brun** → `PTFIX #2`, **blå** → `PTFIX #1`, **svart** → plint 10–13.
Klämlisterna (ME-8111): ena NC-polen → `PTFIX #2`, den andra → plint 14 eller 15.

### Bussar och inbyggda funktioner

| Funktion | GPIO | Kommentar |
| :--- | :--- | :--- |
| Ethernet `W5500` | `CLK` 15, `MOSI` 13, `MISO` 14, `CS` 16, `INT` 12 | `type: W5500` |
| I2C | `SCL` 41, `SDA` 42 | `TCA9554` på `0x20`, RTC `PCF85063` på `0x51` |
| CAN (`-C`) | `TX` 17, `RX` 18 | Reserv |
| RGB-lysdiod | 38 | WS2812 |
| Summer | 46 | PWM (`ledc`) |
| BOOT-knapp | 0 | – |
| TF-kort | 45, 47, 48 | Används inte |

### Temperatursensor på stiftlisten

| Alternativ | Signal | Matning | Kommentar |
| :--- | :--- | :--- | :--- |
| A: `TMP117` (`0x48`) eller `SHT4x` (`0x44`) | `GPIO41` = SCL (stift 14), `GPIO42` = SDA (stift 16) | 3V3 (stift 18), GND (stift 20) | Delar I2C-buss med reläerna. Håll kabeln under 1 m |
| B: `DS18B20` | `GPIO21` (stift 22) | 3V3 (stift 18), GND (stift 20) | 4,7 kΩ mellan data och 3V3. Bäst för lång kabel |

> [!CAUTION]
> Stiftnumren är inte bekräftade mot Waveshares ritning. Gå efter texten på kortet och mät 3,3 V mellan `3V3` och `GND` innan sensorn ansluts. Koppla aldrig 12 V till stiftlisten.

---

## 8. Plintplan

| Plint | Signal | Anmärkning |
| :---: | :--- | :--- |
| **1** | 230 V AC `L` | Avskild med ändplatta |
| **2** | 230 V AC `N` | Avskild med ändplatta |
| **3** | `M1+` | Ställdon 1 röd (+) |
| **4** | `M1-` | Ställdon 1 svart (−) |
| **5** | `M2+` | Ställdon 2 röd (+) |
| **6** | `M2-` | Ställdon 2 svart (−) |
| **7** | `+12V_SAFE` (byglad 7–9) | Relämodul 1 och 2 `DC+` |
| **8** | `+12V_SAFE` (byglad 7–9) | `RO1`–`RO4` `COM` |
| **9** | `+12V_SAFE` (byglad 7–9) | `DI7` |
| **10** | M18 #1 | `DI1` |
| **11** | M18 #2 | `DI2` |
| **12** | M18 #3 | `DI3` |
| **13** | M18 #4 | `DI4` |
| **14** | Klämlist lucka 1 (ME-8111 #1) | `DI5` |
| **15** | Klämlist lucka 2 (ME-8111 #2) | `DI6` |

---

## 9. Krav på mjukvaran

* **Spärr:** `RO1`/`RO2` och `RO3`/`RO4` får aldrig vara på samtidigt. Använd `interlock` med `interlock_wait_time: 300ms`.
* **Uppstart:** alla reläer ska vara av efter omstart (`restore_mode: ALWAYS_OFF`).
* **Maximal körtid:** ej fastställd, mäts när luckorna är monterade. Stängning väntas ta över 2 minuter. Sätt gränsen cirka 15 % över den uppmätta tiden. Uteblir ändläget: stanna och tänd rött.
* **Ändlägen:** `DI1`–`DI4` stoppar luckan när den är helt öppen eller helt stängd.
* **Klämlist:** `DI5` `OFF` stoppar lucka 1 direkt och `DI6` `OFF` stoppar lucka 2 direkt. Luckan får inte stängas så länge listen är påverkad, men den ska gå att öppna så att det som sitter fast kommer loss.
* **Nödstopp:** när `DI7` blir `OFF` ska `RO1`–`RO4` stängas av, pågående körning avbrytas och rött tändas.
* **Ingen automatisk återstart:** när nödstoppet återställs ska luckan stå still tills någon ger ett nytt kommando.
* **Vila:** spärra nya körningar av samma ställdon i 20 minuter efter en öppning eller stängning. Undantag: efter en klämning ska luckan kunna öppnas direkt.

---

## 10. Driftsättning

1. Slå **från** `F1` och `F2`.
2. Slå på 230 V. Ställ in PSU 1 på 12,0 V och PSU 2 på 12,8 V.
3. Mät plint 7 mot `PTFIX #1`: cirka 12,8 V i drift och 0 V med intryckt nödstopp.
4. Påverka varje sensor (`DI1`–`DI7`) och kontrollera i ESPHome-loggen. Håll metall framför M18-givarna.
5. Testa `RO1`–`RO8` ett i taget. Kontrollera att motorreläerna släpper direkt vid nödstopp.
6. Starta om styrkortet och kontrollera att inget motorrelä slår till.
7. Återställ nödstoppet och kontrollera att inget motorrelä slår till av sig själv.
8. Slå på `F1` och provkör ställdon 1, helst utan last. Gör sedan samma sak med `F2` och ställdon 2.
9. Mät tiden för öppning och stängning med luckan monterad och ställ in maximal körtid. Vila 20 minuter mellan körningarna.
10. Går ställdonet åt fel håll: byt plats på ställdonets två ledare på plint 3–4 eller 5–6.
11. Tryck på nödstoppet under gång, åt båda hållen.
12. Testa klämlisten under stängning med ett mjukt föremål, aldrig med handen. Luckan ska stanna direkt och gå att öppna.

---

## 11. Kontrollera innan inkoppling

- [ ] **Ingångsplinten (nr 13)** har tio skruvar på bilden: `DI1`–`DI8`, `COM` och en till. Läs märkningen på kortet och använd `COM`, inte `DGND`.
- [ ] **Stiftlistan:** stämmer stift 14, 16, 18, 20 och 22 med texten på kortet?
- [ ] **Klämlisterna** ska reagera längs hela kanten, men inte påverkas av karmen innan givaren för stängd lucka har slagit till.
- [ ] **M18-givarna** ska slå till innan ställdonets inbyggda ändstopp bryter. Annars larmar maxtiden varje gång.
- [ ] **Relämodulen:** bygeln står på `H` och kontakterna tål minst 10 A vid 30 V DC.

## Källor

* [Waveshare Wiki: ESP32-S3-ETH-8DI-8RO-C](https://www.waveshare.com/wiki/ESP32-S3-ETH-8DI-8RO-C)
* [Waveshare Wiki: ESP32-S3-ETH-8DI-8RO](https://www.waveshare.com/wiki/ESP32-S3-ETH-8DI-8RO) (numrering och GPIO för ingångar)
* [ESPHome Devices: Waveshare ESP32-S3-ETH-8DI-8RO](https://devices.esphome.io/devices/waveshare-esp32-s3-eth-8di-8ro/)
* [Mean Well NDR-120-12](https://www.led-card.com/PDF/NDR-120-12.pdf)
* [VEVOR ställdon 12 V, 3000 N, 500 mm](https://vevor.ca/linear-actuators-c_11633/vevor-linear-actuator-12v-20-inch-ip65-waterproof-actuator-660lbs-3000n-0-19-s-p_010975272158)
