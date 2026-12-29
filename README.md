# Automatisk foderautomat för hästar

Foderautomat med två luckor som öppnas och stängs efter ett schema. Schemat väljs efter utetemperaturen. Styrkortet är ett **Waveshare ESP32-S3-POE-ETH-8DI-8DO** med ESPHome. Det sköter allt självt, även när Home Assistant eller nätverket är borta.

## Målbild

| Framsida och inlastning | Inlastning och baksida |
| :---: | :---: |
| [![Framsidan med hög skjutlucka](docs/images/malbild-framsida.jpg)](docs/images/malbild-framsida.jpg) | [![Baksidan med elskåp, signaltorn och nödstopp](docs/images/malbild-baksida.jpg)](docs/images/malbild-baksida.jpg) |

Bilderna visar utseendet. **Måtten finns i ritningen:**

[![Skalenlig ritning av foderstationen från fem håll](docs/images/ritning-foderstation.svg)](docs/images/ritning-foderstation.svg)

## Så fungerar den

* **Scheman:** ett per femte grad, från −25 till 20 °C, med egna tider och ättid. Det ifyllda schema som ligger närmast medeltemperaturen de senaste 3 timmarna används. Båda luckorna följer samma tider.
* **Fri tillgång:** luckorna kan stå öppna dygnet runt, vid valda temperaturer eller alltid.
* **Utfodring:** luckorna öppnas på klockslaget, står öppna under ättiden (minst 20 minuter) och stängs sedan.
* **Klämskydd:** kläms något stannar luckan, backar i 10 sekunder och försöker igen. Tredje gången blir det larm.
* **Signaltorn:** grönt = redo eller utfodring, gult = rörelse, påfyllning eller varning, rött = larm.
* **Knapp på skåpet:** kort tryck pausar allt för påfyllning. Håll in 3 sekunder för att kvittera larm.
* **Telefonlarm:** skickas till Android via Home Assistant. Notis kommer också om en utfodring uteblir eller när det är dags att fylla på hö.

### Så ser det ut i Home Assistant

**Översikt:** visar om allt fungerar och vad varje givare känner av.

[![Översikten i Home Assistant](docs/images/ha-oversikt.png)](docs/images/ha-oversikt.png)

**Schema:** tider, ättid och fri tillgång för varje temperatur.

[![Schemasidan i Home Assistant](docs/images/ha-schema.png)](docs/images/ha-schema.png)

**Styrning:** kör luckorna, mata nu, stoppa allt, påfyllningsläge, kvittera larm och återställ funktion.

[![Styrsidan i Home Assistant](docs/images/ha-styrning.png)](docs/images/ha-styrning.png)

**Diagnostik:** händelselogg, klocka, omstarter, körtider och räknare. Kurvorna i bilden är påhittade.

[![Diagnostiksidan i Home Assistant](docs/images/ha-diagnostik.png)](docs/images/ha-diagnostik.png)

**Test:** testläge för byggtiden, med varje lampa, summern, luckorna och alla givare.

[![Testsidan i Home Assistant](docs/images/ha-test.png)](docs/images/ha-test.png)

Bilderna visar exempelvärden. Så lägger du in sidorna: [Egna sidor i Home Assistant](esphome/README.md#egna-sidor-i-home-assistant).

### Innehåll i mapparna

| Mapp | Innehåll |
| :--- | :--- |
| [`esphome/`](esphome/README.md) | Programmet och bruksanvisningen: scheman, lampor, knapp, larm |
| [`homeassistant/`](homeassistant) | Egna sidor, larm och notiser till telefonen |
| [`docs/images/`](docs/images) | Målbild, ritning, kopplingsscheman och bilder från Home Assistant |

[![Kontroll](https://github.com/eccoes/Foderstation/actions/workflows/kontroll.yml/badge.svg)](https://github.com/eccoes/Foderstation/actions/workflows/kontroll.yml)

Programmet är testat i simulering och går att bygga för styrkortet, men har ännu inte körts på riktig hårdvara.

> [!WARNING]
> **Ställdonen trycker med upp till 3000 N.** Nödstoppet bryter motorströmmen med en egen relämodul, även om styrkortet har hängt sig. Modulen är inget certifierat säkerhetsrelä: en kontakt som har bränt fast märks inte av sig själv. Testa därför nödstoppet [varje månad](#testa-nödstoppet-varje-månad).

> [!CAUTION]
> 230 V-delen ska kopplas spänningslös. Fast anslutning till elnätet ska göras av ett registrerat elinstallationsföretag.

> [!NOTE]
> **Klämlisten stoppar luckan via ESPHome.** Hänger sig styrkortet under stängning stoppar den inte luckan, se [Om styrkortet hänger sig](#om-styrkortet-hänger-sig).

## Innehåll

1. [Kopplingsschema](#1-kopplingsschema)
2. [Styrkortet](#2-styrkortet)
3. [Komponentlista](#3-komponentlista)
4. [Kraftmatning](#4-kraftmatning)
5. [Nödstopp](#5-nödstopp-12v_safe)
6. [Ställdon och polvändning](#6-ställdon-och-polvändning)
7. [Pinout för ESPHome](#7-pinout-för-esphome)
8. [Plintplan](#8-plintplan)
9. [Säkerhetsfunktioner](#9-säkerhetsfunktioner)
10. [Driftsättning](#10-driftsättning)
11. [Kontrollera innan inkoppling](#11-kontrollera-innan-inkoppling)

---

## 1. Kopplingsschema

Färgerna betyder samma sak i alla bilder: **röd** = +12 V, **orange** = +12V_SAFE (bryts av nödstoppet), **svart** = 0 V, **lila** = signal eller motorledare, **brun** = 230 V AC. En fylld punkt betyder att ledningarna är ihopkopplade. En båge betyder att de korsar varandra utan kontakt.

### Komplett elschema

Hela kopplingen i en bild. Klicka på bilden för att förstora den, eller skriv ut [PDF:en i A3](docs/elschema-komplett.pdf). Märken med samma namn är ihopkopplade: alla `0 V` går till `PTFIX #1` och alla `+12 V` till `PTFIX #2`. Avsnitt D i högerkanten har kabelarea, säkringar, byglar, plintplan och det som aldrig får kopplas, så att schemat räcker för att koppla in allt.

[![Komplett elschema för foderautomaten](docs/images/elschema-komplett.svg)](docs/images/elschema-komplett.svg)

Bilderna nedan visar samma koppling, en del i taget.

### 1.1 Översikt

![Översikt över kraftfördelningen](docs/images/kopplingsschema-1-oversikt.svg)

### 1.2 Ställdon, relämodul och nödstopp

![Koppling av ställdon 1 med relämodul och nödstopp](docs/images/kopplingsschema-2-stalldon.svg)

### 1.3 Sensorer och ingångar

![Koppling av sensorer till DI1–DI8](docs/images/kopplingsschema-3-ingangar.svg)

### 1.4 Signaltorn och summer

![Koppling av signaltorn och summer till DO5–DO8](docs/images/kopplingsschema-4-signaltorn.svg)

---

## 2. Styrkortet

| Del | Används här till |
| :--- | :--- |
| Digitala ingångar `DI1`–`DI8`, `DICOM`, `DGND` | Sensorer, klämlister, nödstopp och knapp |
| Digitala utgångar `DO1`–`DO8`, `DOCOM`, `DGND` | Relämoduler, signaltorn och summer |
| DC-matning 7–36 V | 12 V från PSU 1 via 2 A säkring |
| Antennkontakt (SMA) | Wi-Fi, nätverk i första hand. Antennen måste sitta på |
| Nätverksport (RJ45, PoE 802.3af) | Reserv. Kan lämnas tom |
| USB-C | Första flashningen |
| Stift/plint `IO1`, 3V3, GND | Temperaturgivare |
| Batterihållare för RTC | Håller klockan igång vid strömavbrott. Bara laddningsbara 1220-celler (3–3,3 V), **inte CR1220** |
| CAN och RS485 | Reserv |

### Så fungerar utgångarna

Utgångarna är transistorer med öppen kollektor. De lämnar **inte** ut 12 V, utan **kopplar mot 0 V** när de är på. Varje utgång klarar 5–40 V och högst 500 mA. Det ger tre regler:

1. Bygeln på ställdonens relämoduler ska stå på **`L`** (low-level trigger).
2. Signaltornet måste ha **gemensam plus**.
3. Utgångarnas `DGND` ska till `PTFIX #1`, annars finns ingen returväg.

> [!WARNING]
> Koppla `DOCOM` till `PTFIX #2`, **aldrig till `+12V_SAFE`**. `DOCOM` är gemensam för skyddsdioderna i alla utgångar. Ligger den på `+12V_SAFE` kan ström från signaltornet mata kretsen bakvägen när nödstoppet är intryckt.

---

## 3. Komponentlista

### Amazon (beställt den 17 december 2026)

| Behov | Produkt | Roll | Länk | Pris | Summa |
| :---: | :--- | :--- | :--- | ---: | ---: |
| 1 | Waveshare Industrial ESP32-S3 Control Board, 8-Channel Digital Input & Output (`ESP32-S3-POE-ETH-8DI-8DO`) | Styrkort: Ethernet/PoE, 8 ingångar, 8 transistorutgångar | [Länk](https://www.amazon.se/dp/B0FLY1R1CB) | 659,89 kr | 659,89 kr |
| 2 | DEWIN DIN-skena strömförsörjning 120 W, DC 12 V 10 A | PSU 1: ställdon 1 + styrkort. PSU 2: ställdon 2 + givare/styrning | [Länk](https://www.amazon.se/dp/B0GK8C7G7S) | 379,09 kr | 758,18 kr |
| 2 | VEVOR linjärt ställdon 3000 N, DC 12 V, 500 mm, 5 mm/s, IP65 | Lucka 1 och 2. Drar under 6 A, körtid ca 100 s enligt datablad, mäts på plats | [Länk](https://www.amazon.se/dp/B0DJVZ829D) | 578,99 kr | 1 157,98 kr |
| 3 | Innfeeltech 6 st DC 12 V relämodul, 2 kanaler, optokopplare, hög/låg nivå | 2 st vänder polariteten till ställdonen (bygel på `L`). **1 st är nödstoppsrelä** (bygel på `H`). 3 st i reserv | [Länk](https://www.amazon.se/dp/B0D8NRRHK5) | 239,18 kr (förp.) | 239,18 kr |
| 1 | Greluma 12 V/24 V 6-vägs säkringsdosa för flatsäkringar | `F1`, `F2`, 2 A och 4 A, se nedan | [Länk](https://www.amazon.se/dp/B0BZR81NHT) | 119,90 kr | 119,90 kr |
| 1 | Heschen nödstopp med låda, vridupplåsning, 1NO 1NC | Bryter `+12V_SAFE` med NC-kontakten. Flera nödstopp seriekopplas | [Länk](https://www.amazon.se/dp/B07LFXB8PF) | 163,49 kr | 163,49 kr |
| 4 | Heschen M18 induktiv närhetssensor `LJ18A3-5-Z/BY`, 5 mm, PNP NO, 10–30 V DC | Känner av helt öppen och helt stängd lucka, två per lucka. Reagerar bara på metall | [Länk](https://www.amazon.se/dp/B071JFK2L8) | 128,79 kr | 515,16 kr |
| 2 | APIELE 2 st `ME-8111` vattentäta ändlägesbrytare, 1NC-1NO | Egenbyggd klämlist: #1 på lucka 1, #2 på lucka 2. Stoppar luckan om något kläms. NC-kontakten används | [Länk](https://www.amazon.se/dp/B0FL26D46R) | 121,35 kr (förp.) | 121,35 kr |
| 1 | Signaltorn, industriellt LED-signalljus, 3 nivåer, DC 12 V/24 V, fast och blinkande | Status och förvarning. Ska ha **gemensam plus**, kontrollera vid leverans. Högst 500 mA per lampa. Summern är separat | [Länk](https://www.amazon.se/dp/B0C7PHPVZZ) | 386,22 kr | 386,22 kr |
| 35 | SQLJYU 60 st plintar `PCT-211` för DIN-skena, 0,08–4 mm² | Plint 1–9 och `G1`–`G6` (15 st), `PTFIX #1` = 0 V (10 st) och `PTFIX #2` = +12 V (10 st), se nedan. 25 st i reserv. 230 V går inte på plintarna | [Länk](https://www.amazon.se/dp/B0DJ2T3LDX) | 278,19 kr (förp.) | 278,19 kr |
| 1 | Gebildet 22 mm rostfri momentan tryckknapp, 12–24 V LED, 1NO1NC, svart med grön LED | Påfyllningsläge och kvittering, på skåpets utsida | [Länk](https://www.amazon.se/dp/B0CKS9X3RK) | 109,99 kr | 109,99 kr |
| 1 | Eightwood utomhusantenn 6 dBi Dual Band, RP-SMA/SMA, 300 cm RG174-kabel | Wi-Fi, automatens nätverk i första hand | [Länk](https://www.amazon.se/dp/B0H1QZFXJB) | 199,99 kr | 199,99 kr |
| 1 | BOXEXPERT fördelningsskåp för utomhusbruk, IP65, med regntak, 600 × 400 × 200 mm, grått | Kapsling | [Länk](https://www.amazon.se/dp/B0DN1QXWMR) | 952,95 kr | 952,95 kr |
| 3 | Greluma 3 st DIN-skena 30 cm, aluminium, 35 × 7,5 mm | Montering i skåpet. Kapas vid behov | [Länk](https://www.amazon.se/dp/B0C3HCN1BS) | 81,90 kr (förp.) | 81,90 kr |
| 1 | Lhbwhiz DIN-skenadapterset för kretskort, 20 st (10 uppsättningar) | Fäster relämodulerna på DIN-skenan | [Länk](https://www.amazon.se/dp/B0D52LKT74) | 114,61 kr (förp.) | 114,61 kr |
| 1 | Caianwin kabelgenomföringsset M12/M16/M20/M25, IP68, 42 st | Kabelgenomföringar till skåp och dosor | [Länk](https://www.amazon.se/dp/B0CYLPM7T7) | 140,99 kr (förp.) | 140,99 kr |
| 1 | BAURIX THESEUS crimptång för ändhylsor, sexkant, 2000 hylsor 0,25–6 mm² | Verktyg och ändhylsor | [Länk](https://www.amazon.se/dp/B08NF8ZPG9) | 363,36 kr | 363,36 kr |
| | Skillnad mot beställningens totalsumma (rabatt) | | | | −71,80 kr |
| | **Summa Amazon** | | | | **6 291,53 kr** |

> [!NOTE]
> **`PTFIX #1` och `PTFIX #2` är numera två grupper av plintar**, inte egna block. Namnen finns kvar i scheman och tabeller:
>
> * **`PTFIX #1` (0 V):** 10 plintar med en hel kopplingsskena. Ger 20 anslutningar, 15 behövs.
> * **`PTFIX #2` (+12 V):** 10 plintar med en hel kopplingsskena. Ger 20 anslutningar, 12 behövs.
> * **Plint 7–9 (`+12V_SAFE`):** en bit kopplingsskena med 3 hål.
>
> Sätt ett ändstöd mellan grupperna och fila av kapade skenor, så att de inte kan nudda varandra. Placera nätaggregatens `-V` i mitten av 0 V-gruppen med relämodulernas 2,5 mm²-kablar intill.

### Övrigt

| Behov | Produkt | Roll | Länk | Pris | Summa |
| :---: | :--- | :--- | :--- | ---: | ---: |
| 3 | TVS-diod `1.5KE18CA` (DO-201, 18 V, 1,5 kW, dubbelriktad) | Skyddsdioder: en per ställdon och en för nödstoppet | [Länk](https://www.electrokit.com/en/1.5ke18ca-do-201-18v-1500w-spanningsskydd) | 6,00 kr | 18,00 kr |
| 2 | `DS18B20` i vattentätt hölje, 3-trådig, −55 till +125 °C | En ute, styr vilket schema som används. En i skåpet, övervakar skåpet och är reserv för den ute | [Länk](https://www.amazon.se/temperatursensorer-vattent%C3%A4t-kompatibel-Raspberry-mikrokontroller/dp/B0GCK17F5T) | 100,00 kr | 100,00 kr |
| 1 | Batteri `ML1220` (3 V, laddningsbart) | Håller styrkortets klocka igång vid strömavbrott. Inte `CR1220` | [Länk](https://www.electrokit.com/en/battery-ml1220-3v-17mah-rechargeable) | 49,00 kr | 49,00 kr |
| 1 | Motstånd 4,7 kΩ | Mellan data och 3V3 på `DS18B20` | [Länk](https://www.electrokit.com/motstand-metallfilm-0.6w-14.7kohm-4k7) | 1,00 kr | 1,00 kr |
| 1 | Aktiv summer 12 V DC (piezo med egen ton), högst 500 mA | Förvarning och larm, kopplas till `DO8`. Utanpå skåpet krävs IP65, inuti blir ljudet svagare | – | – | – |
| 2 | Kopplingsdosa IP65 | En vid varje ställdon, för skarven och skyddsdioden | – | – | – |
| 4 | WAGO-klämma, minst 3 poler, för 2,5 mm² | Två per dosa: kabel från skåpet, ställdonets ledare och dioden | – | – | – |
| 3 | WAGO 221, 2 st 3-poliga (`L` och `N`) och 1 st 5-polig (`PE`), med DIN-hållare | 230 V i skåpet, se avsnitt 4 | – | – | – |
| 4 | Flatsäkring (ATO): 1 st 2 A, 1 st 4 A, 2 st 7,5 A | 2 A: Waveshare `DC+`. 4 A: `PTFIX #2`. 7,5 A: `F1` (ställdon 1) och `F2` (ställdon 2) | – | finns hemma | – |
| 8 | Isolerad kabelsko för flatstift 6,3 mm | Säkringsdosan | – | finns hemma | – |
| | **Summa övrigt** | | | | **168,00 kr** |

**Totalt: 6 459,53 kr**

`(förp.)` betyder att priset gäller hela förpackningen, övriga priser är per styck. Summa Amazon är vad beställningen kostade.

**Saknar pris och ingår inte i summan:** summer, kopplingsdosor, WAGO-klämmor och kabel. Frakt för det som inte köps på Amazon tillkommer.

---

## 4. Kraftmatning

> [!IMPORTANT]
> Koppla **aldrig** ihop `+V` från PSU 1 och PSU 2. Bara `-V` kopplas ihop, på `PTFIX #1`.

### 230 V AC (1,5 mm²)

| Ledare | Väg |
| :--- | :--- |
| `L` (brun/svart) | WAGO 3-polig → `L` på PSU 1 och PSU 2 |
| `N` (blå) | WAGO 3-polig → `N` på PSU 1 och PSU 2 |
| `PE` (gul/grön) | WAGO 5-polig → monteringsplåten och `PE` på PSU 1 och PSU 2 |

Skåpet är av plast och ska inte jordas, men **monteringsplåten ska ha skyddsjord**. Använd en egen skruv med ringkabelsko och tandbricka, och mät att plåten och DIN-skenorna har kontakt med `PE`.

Jordfelsbrytare och säkring för 230 V sitter utanför skåpet och ingår inte i det här projektet.

230 V kopplas i WAGO-klämmor (221-serien, 450 V och 32 A) i DIN-hållare, inte på plintarna. Sätt dem i en egen grupp med ett ändstopp och lite mellanrum till 12 V-plintarna, och märk gruppen 230 V. Plintnumreringen börjar därför på 3.

### 12 V DC

| Från | Via | Till | Area |
| :--- | :--- | :--- | :--- |
| PSU 1 `+V` | `F1` 7,5 A → nödstoppsrelä kanal 1 (`COM` → `NO`) | Relämodul 1: `R1 NO` + `R2 NO` | 2,5 mm² |
| PSU 1 `+V` | Säkring 2 A | Waveshare `DC+` | 0,75 mm² |
| PSU 2 `+V` | `F2` 7,5 A → nödstoppsrelä kanal 2 (`COM` → `NO`) | Relämodul 2: `R1 NO` + `R2 NO` | 2,5 mm² |
| PSU 2 `+V` | Säkring 4 A | `PTFIX #2` | 1,5 mm² |
| PSU 1 `-V` och PSU 2 `-V` | – | `PTFIX #1` | 2,5 mm² |
| Waveshare `DC-` | – | `PTFIX #1` | 0,75 mm² |
| Waveshare `DGND` (utgångar) | – | `PTFIX #1` | 0,75 mm² |
| `PTFIX #2` | – | Waveshare `DOCOM` | 0,75 mm² |

* **Inställning:** båda nätaggregaten på 12,0 V. Spänningen ställs med skruven på nätaggregatet, ofta märkt `V ADJ`.
* **Om spänningen sjunker när en motor startar** (styrkortet startar om, givare blinkar till eller nödstoppslarm utan att någon tryckt): mät på `PTFIX #2` och Waveshare `DC+` under start. Skruva upp det nätaggregat det gäller till högst 13 V. Räcker det inte, använd ett eget nätaggregat till styrkort och givare enligt nedan.
* **Säkringsboxen:** alla fyra säkringarna sitter i samma box, men varje säkring har egna anslutningar. Bygla inte ihop matningarna: `F1` och 2 A matas från PSU 1, `F2` och 4 A från PSU 2. Använd isolerade kabelskor för flatstift 6,3 mm.
* **Placera säkringsboxen nära nätaggregaten** och använd 2,5 mm² fram till boxen, så att den tunnare kabeln är skyddad i hela sin längd.
* **Byt aldrig till en större säkring än den som står här.** Löser en säkring ut igen finns det ett fel.
* **Överlast:** Nätaggregatet begränsar strömmen vid kortslutning. Det kan därför ta en stund innan `F1` eller `F2` löser ut.
* **Mata kortet på ett sätt.** Schemat använder `DC+`/`DC-`. Använder du nätverksporten som reserv ska den gå till en port utan PoE.

### Eget nätaggregat till styrkort och givare (tillval)

Ett tredje nätaggregat på 12 V gör att motorerna inte kan störa styrkortet och givarna. 5 A (60 W) räcker. Bara matningen till de två små säkringarna flyttas:

| Säkring | Matas nu från | Flyttas till |
| :--- | :--- | :--- |
| 2 A (Waveshare `DC+`) | PSU 1 `+V` | PSU 3 `+V` |
| 4 A (`PTFIX #2`) | PSU 2 `+V` | PSU 3 `+V` |

`-V` på PSU 3 kopplas till `PTFIX #1`, men `+V` får inte kopplas ihop med de andra nätaggregaten. `L`, `N` och `PE` kopplas som på de andra. `F1` och `F2` ändras inte.

---

## 5. Nödstopp (`+12V_SAFE`)

Nödstoppets NC-kontakt bryter `+12V_SAFE`. Då händer tre saker samtidigt, utan hjälp av styrkortet:

1. **Nödstoppsreläet släpper** och bryter motorströmmen till båda ställdonen.
2. Relämodulerna förlorar sin matning och släpper.
3. `DI7` blir `OFF`, så att ESPHome larmar och kräver kvittering.

Motorn stannar alltså även om en kontakt i en relämodul har bränt fast.

| Från | Till | Funktion |
| :--- | :--- | :--- |
| `PTFIX #2` (+12 V) | Nödstopp NC, in | Matar nödstoppskretsen |
| Nödstopp NC, ut | Plint 7–9 (byglade) | Skapar `+12V_SAFE` |
| Plint 7 | `DC+`, `IN1` och `IN2` på nödstoppsreläet | Motorströmmen bryts vid nödstopp |
| Plint 7 | `1.5KE18CA` → `PTFIX #1` | Skyddar nödstoppets kontakt |
| Plint 7 | `DC+` på relämodul 1 | Reläerna släpper vid nödstopp |
| Plint 8 | `DC+` på relämodul 2 | Reläerna släpper vid nödstopp |
| Plint 9 | `DI7` (`GPIO10`) | `ON` = drift OK, `OFF` = nödstopp eller kabelbrott |

### Nödstoppsreläet

Nödstoppsreläet är en likadan relämodul som de två som styr ställdonen. Själva nödstoppsknappen bryter bara den lilla styrströmmen till reläerna. Motorströmmen går genom relämodulens kontakter, så knappen slits inte och bränns inte sönder.

Modulen har två sorters plintar. `DC+` och `DC-` matar bara modulen själv och dess spolar, från plint 7. Kontakterna `COM`, `NO` och `NC` är **potentialfria**, alltså strömbrytare utan egen spänning. Motorströmmen kopplas in på `COM` från `F1` och `F2` och går ut på `NO` till relämodulerna. Ställdonens relämoduler får alltså sin motorström genom nödstoppsreläet, och sin egen matning till `DC+` från plint 7 och 8.

| Kontakter | Kanal 1 (ställdon 1) | Kanal 2 (ställdon 2) | Area |
| :--- | :--- | :--- | :--- |
| `COM` | `F1` ut | `F2` ut | 2,5 mm² |
| `NO` | Relämodul 1: `R1 NO` + `R2 NO` | Relämodul 2: `R1 NO` + `R2 NO` | 2,5 mm² |
| `NC` | Används inte | Används inte | – |

| Styrsida (0,75 mm²) | Kopplas till |
| :--- | :--- |
| `DC+` | Plint 7 |
| `IN1` och `IN2` (byglade) | Plint 7 |
| `DC-` | `PTFIX #1` |
| H/L-bygel | **`H`**, till skillnad från ställdonens moduler som står på `L` |

* **Använd `NO`, aldrig `NC`.** Reläet är draget i normal drift. Går en kabel av eller försvinner matningen blir motorerna strömlösa.
* **Håll kanalerna åtskilda på kontaktsidan.** De matas från var sitt nätaggregat och får inte byglas.

> [!WARNING]
> Svarar inte styrkortet när du har tryckt in nödstoppet: dra ur säkringarna `F1` och `F2` innan du återställer det. Reläet drar igen så fort nödstoppet släpps, och det är styrkortet som ser till att luckorna står still tills larmet är kvitterat.

### Skyddsdiod för nödstoppet

En `1.5KE18CA` sitter mellan plint 7 och `PTFIX #1`, åt valfritt håll. Den dämpar spänningsspiken från reläspolen när nödstoppet bryter. En räcker även om det finns flera nödstopp.

> [!WARNING]
> Sätt aldrig dioden över själva nödstoppskontakten. Går den sönder blir den oftast kortsluten, och då bryter nödstoppet inte längre.

### Testa nödstoppet varje månad

Relämodulerna släpper samtidigt som nödstoppsreläet, så det räcker inte att se att luckan stannar. Tryck in nödstoppet och mät mot `PTFIX #1` på relämodulernas `R1 NO`. Det ska vara 0 V på båda. Visar någon 12 V har kontakten bränt fast, och nödstoppsreläets modul måste bytas.

### När reläerna släpper

När reläerna släpper hamnar båda motorledarna på 0 V. Motorn blir strömlös och bromsas.

**Bygeln på ställdonens relämoduler** ska stå på **`L`**. På `H` fungerar inte styrningen, eftersom kortets utgångar bara kan koppla mot 0 V.

---

## 6. Ställdon och polvändning

| Anslutning | Ställdon 1 (lucka 1) | Ställdon 2 (lucka 2) | Area |
| :--- | :--- | :--- | :--- |
| Relämodul `DC+` | Plint 7 | Plint 8 | 0,75 mm² |
| Relämodul `DC-` | `PTFIX #1` | `PTFIX #1` | 0,75 mm² |
| Relämodul `IN1` (öppna) | `DO1` | `DO3` | 0,75 mm² |
| Relämodul `IN2` (stäng) | `DO2` | `DO4` | 0,75 mm² |
| `R1 NO` + `R2 NO` (byglade) | Nödstoppsrelä kanal 1 `NO` | Nödstoppsrelä kanal 2 `NO` | 2,5 mm² |
| `R1 NC` + `R2 NC` (byglade) | `PTFIX #1` | `PTFIX #1` | 2,5 mm² |
| `R1 COM` → ställdon röd (+) | Plint 1 (`M1+`) | Plint 3 (`M2+`) | 2,5 mm² |
| `R2 COM` → ställdon svart (−) | Plint 2 (`M1-`) | Plint 4 (`M2-`) | 2,5 mm² |
| `1.5KE18CA` i dosan vid ställdonet | Mellan `M1+` och `M1-` | Mellan `M2+` och `M2-` | – |

### Kabel till luckorna

En 7-ledad kabel, 7 × 1,5 mm², går från skåpet till varje lucka. Den bär både motorströmmen och givarna. Färgerna är samma för båda luckorna:

| Färg | Signal | Lucka 1, plint | Lucka 2, plint |
| :--- | :--- | :---: | :---: |
| Röd | Ställdon + | 1 | 3 |
| Svart | Ställdon − | 2 | 4 |
| Brun | +12 V till givarna och klämlisten | `PTFIX #2` | `PTFIX #2` |
| Grön | 0 V till givarna | `PTFIX #1` | `PTFIX #1` |
| Gul | Givare öppen | `G1` | `G3` |
| Blå | Givare stängd | `G2` | `G4` |
| Grå | Klämlist, retur | 5 | 6 |

Grön är här 0 V i en 12 V-kabel, inte skyddsjord. Skyddsjord är alltid gulgrön och finns bara på 230 V-sidan.

Vid luckan skarvas kabeln i en IP65-dosa: röd och svart till ställdonet, brun, grön, gul och blå till givarnas brun, blå och svart, och brun och grå till klämlistens två poler. Märk ledarna i båda ändar.

### Kopplingsdosa och skyddsdiod vid ställdonet

Ställdonets kabel skarvas med röd och svart i samma IP65-dosa. Dioden sitter mellan de två WAGO-klämmorna.

| WAGO-klämma | Ställdon 1 | Ställdon 2 |
| :--- | :--- | :--- |
| Plus | Röd från plint 1 + ställdonets röda + diodens ena ben | Röd från plint 3 + ställdonets röda + diodens ena ben |
| Minus | Svart från plint 2 + ställdonets svarta + diodens andra ben | Svart från plint 4 + ställdonets svarta + diodens andra ben |

När motorströmmen bryts under gång uppstår en spänningsspik som sliter på reläkontakterna. Dioden dämpar den nära motorn, där den uppstår.

* **En diod per ställdon räcker.** Den är dubbelriktad och skyddar åt båda körriktningarna.
* **Den kan sitta åt valfritt håll**, men beteckningen måste sluta på `CA`. En enkelriktad diod, till exempel `1.5KE18A`, kortsluter när luckan byter riktning.
* Isolera benen med krympslang så att de inte kan nudda varandra.
* Sätt kabelförskruvningarna nedåt, så att vatten inte rinner in längs kabeln.

### Så här rör sig ställdonet

| `IN1` (`DO1`/`DO3`) | `IN2` (`DO2`/`DO4`) | Motorledare + / − | Resultat |
| :---: | :---: | :---: | :--- |
| Av | Av | 0 V / 0 V | Stopp |
| **På** | Av | +12 V / 0 V | Öppnar |
| Av | **På** | 0 V / +12 V | Stänger |
| På | På | +12 V / +12 V | Stopp, ingen kortslutning. Spärras ändå i mjukvaran |

**Vila:** minst 20 minuter efter varje hel öppning eller stängning. Det är gott om marginal mot VEVORs 25 % intermittens, som kräver cirka 6–7 minuter efter drygt 2 minuters körning.

---

## 7. Pinout för ESPHome

### Utgångar via I2C-expandern `TCA9554` (`0x20`)

Använd komponenten `pca9554` med `inverted: true` på alla utgångar.

| Utgång | Expander-pin | Kopplas till | Funktion |
| :--- | :---: | :--- | :--- |
| `DO1` | 0 | Relämodul 1 `IN1` | Öppna lucka 1 |
| `DO2` | 1 | Relämodul 1 `IN2` | Stäng lucka 1 |
| `DO3` | 2 | Relämodul 2 `IN1` | Öppna lucka 2 |
| `DO4` | 3 | Relämodul 2 `IN2` | Stäng lucka 2 |
| `DO5` | 4 | Signaltorn röd | Larm, nödstopp, givarfel |
| `DO6` | 5 | Signaltorn gul | Rörelse, påfyllningsläge, varning |
| `DO7` | 6 | Signaltorn grön | Redo, utfodring pågår |
| `DO8` | 7 | Separat summer, minus | Larm/förvarning |
| `DOCOM` | – | `PTFIX #2` (+12 V) | Skyddsdioder |
| `DGND` | – | `PTFIX #1` (0 V) | Returväg |

Signaltornets gemensamma plus går till `PTFIX #2`. Ett torn med gemensam minus kan inte kopplas direkt till kortet. Det behöver en extra 4-kanals relämodul.

**Summern** sitter inte i signaltornet. Koppla dess plus (röd) till `PTFIX #2` och minus (svart) till `DO8`. Den måste vara **aktiv**, alltså ljuda så fort den får 12 V. En passiv summer ger bara ett klick.

### Digitala ingångar

Kortets `DICOM` ska till `PTFIX #1` (0 V), eftersom givarna är PNP. Använd `inverted: true` och `mode: {input: true, pullup: true}` på alla ingångar.

| Ingång | GPIO | Komponent | Plint | `ON` betyder |
| :--- | :--- | :--- | :---: | :--- |
| `DI1` | `GPIO4` | M18 #1 | G1 | Lucka 1 öppen |
| `DI2` | `GPIO5` | M18 #2 | G2 | Lucka 1 stängd |
| `DI3` | `GPIO6` | M18 #3 | G3 | Lucka 2 öppen |
| `DI4` | `GPIO7` | M18 #4 | G4 | Lucka 2 stängd |
| `DI5` | `GPIO8` | Klämlist lucka 1, ME-8111 #1 (NC) | 5 | Fri (`OFF` = något kläms eller kabelbrott) |
| `DI6` | `GPIO9` | Klämlist lucka 2, ME-8111 #2 (NC) | 6 | Fri (`OFF` = något kläms eller kabelbrott) |
| `DI7` | `GPIO10` | Nödstopp (NC) | 9 | Drift OK (`OFF` = nödstopp eller kabelbrott) |
| `DI8` | `GPIO11` | Knapp på skåpet (NO) | G5 | Intryckt |

M18-givarna: **brun** → `PTFIX #2`, **blå** → `PTFIX #1`, **svart** → plint `G1`–`G4`.
Klämlisterna (ME-8111): ena NC-polen → `PTFIX #2`, den andra → plint 5 eller 6.
Knappen: ena polen → `PTFIX #2`, den andra → plint `G5`.

### Bussar och inbyggda funktioner

| Funktion | GPIO | Kommentar |
| :--- | :--- | :--- |
| Ethernet `W5500` | `CLK` 15, `MOSI` 13, `MISO` 14, `CS` 16, `INT` 12, `RST` 39 | `type: W5500` |
| I2C | `SCL` 41, `SDA` 42 | `TCA9554` på `0x20`, RTC `PCF85063` på `0x51` |
| CAN | `TX` 2, `RX` 3 | Reserv |
| RS485 | `TX` 17, `RX` 18, `RTS` 21 | Reserv |
| Temperaturgivare, 2 st `DS18B20` | 1 (`IO1`) | 1-Wire, båda på samma ledning |
| RGB-lysdiod | 38 | WS2812, visar nätverk och larm inne i skåpet |
| Kortets egen summer | 46 | Används inte, den separata summern på `DO8` används |
| BOOT-knapp | 0 | – |
| TF-kort | 45, 47, 48 | Används inte |

### Temperaturgivare

`DS18B20` klarar lång kabel och passar därför utomhus. Det sitter två givare, kopplade parallellt på samma tre ledare och samma 4,7 kΩ-motstånd:

| Givare | Placering | Används till |
| :--- | :--- | :--- |
| Ute | I skugga och skyddad från regn, en bit från skåpet, gärna under bordets kant på norrsidan | Väljer schema efter temperaturen |
| I skåpet | Mitt i skåpet, inte direkt på ett nätaggregat | Varning över 30 °C och under −20 °C. Reserv när givaren ute är borta |

**Vilken är vilken?** ESPHome ordnar givarna efter deras unika nummer. Håll givaren som ska sitta ute i handen en minut efter första starten. Stiger **Temperatur i skåpet** i stället för **Utetemperatur**: byt `givare_ute` och `givare_skap` överst i `home-assistant.yaml` i ESPHome Builder, eller i `foderautomat.yaml`, så att den ena blir `"0"` och den andra `"1"`.

| Givare | Kortet |
| :--- | :--- |
| Data (oftast gul) | `IO1` (`GPIO1`) |
| Plus (röd) | 3V3 |
| Minus (svart) | GND |

Sätt 4,7 kΩ mellan data och 3V3. Placera givaren i skugga, inte mot en varm vägg.

> [!CAUTION]
> `IO1` är oisolerad och tål högst 3,3 V. Kortet har en bygel som väljer spänning för den plinten: ställ den på 3,3 V och mät innan givaren ansluts. Koppla aldrig 12 V dit. `GPIO21` kan inte användas, den styr RS485.

---

## 8. Plintplan

Plintarna sitter i fyra grupper med ändstöd emellan. Grupp 1 har plint 1–9 och givargruppen har `G1`–`G6`, så att det inte blir två plintar med samma nummer.

| Plint | Signal | Anmärkning |
| :---: | :--- | :--- |
| – | 230 V AC `L`, `N` och `PE` | WAGO-klämmor i DIN-hållare, i egen grupp |
| **1** | `M1+` | Ställdon 1 röd (+) |
| **2** | `M1-` | Ställdon 1 svart (−) |
| **3** | `M2+` | Ställdon 2 röd (+) |
| **4** | `M2-` | Ställdon 2 svart (−) |
| **5** | Klämlist lucka 1 (ME-8111 #1) | `DI5` |
| **6** | Klämlist lucka 2 (ME-8111 #2) | `DI6` |
| **7** | `+12V_SAFE` (byglad 7–9) | Nödstoppsreläets `DC+`, `IN1` och `IN2`, skyddsdiod till 0 V och relämodul 1 `DC+` |
| **8** | `+12V_SAFE` (byglad 7–9) | Relämodul 2 `DC+` |
| **9** | `+12V_SAFE` (byglad 7–9) | `DI7` |
| **G1** | M18 #1, lucka 1 öppen | `DI1` |
| **G2** | M18 #2, lucka 1 stängd | `DI2` |
| **G3** | M18 #3, lucka 2 öppen | `DI3` |
| **G4** | M18 #4, lucka 2 stängd | `DI4` |
| **G5** | Knapp på skåpet | `DI8` |
| **G6** | Reserv | |
| `PTFIX #1` | 0 V | 10 plintar, byglade |
| `PTFIX #2` | +12 V | 10 plintar, byglade |

---

## 9. Säkerhetsfunktioner

Hur automaten används och vad den gör vid varje larm står i [bruksanvisningen](esphome/README.md#säkerhet).

### Skydd i kopplingen

De här fungerar även om styrkortet har hängt sig.

| Skydd | Så fungerar det |
| :--- | :--- |
| Nödstoppsrelä | Bryter motorströmmen till båda ställdonen. Reläet är draget i normal drift, så ett kabelbrott eller förlorad matning stannar också motorerna |
| Dubbelt brytande | Vid nödstopp släpper både nödstoppsreläet och ställdonens relämoduler |
| Ingen kortslutning vid relähaveri | Slår båda reläerna på en relämodul till får båda motorledarna +12 V, och motorn stannar |
| Säkringar | Egen säkring för varje ställdon, styrkortet och `PTFIX #2` |
| Skyddsdioder | Skyddar reläkontakterna och nödstoppets kontakt mot spänningsspikar |
| Skyddsjord | Monteringsplåten och båda nätaggregaten |

### Skydd i programmet

| Skydd | Så fungerar det |
| :--- | :--- |
| Spärr | `DO1`/`DO2` och `DO3`/`DO4` kan aldrig vara på samtidigt. Spärren finns både i styrlogiken och i ESPHome |
| Vändpaus | Motorn är strömlös i minst 1 sekund innan den får gå åt andra hållet, även när den backar efter klämning |
| Uppstart | Alla utgångar är av. En avbruten rörelse återupptas aldrig, se [Strömavbrott](#strömavbrott) |
| Kvittering | Tar bara bort larmet. Den startar aldrig en rörelse |
| Återställ funktion | Kör luckorna till planerat läge, med förvarning och klämskydd. Fungerar först när larmet är kvitterat |
| Förvarning | Gult blinkar i 5 sekunder före varje rörelse, utom vid öppning efter klämning |
| Ändlägen | `DI1`–`DI4` stoppar luckan när den är helt öppen eller helt stängd |
| Klämlist | `DI5`/`DI6` stoppar luckan vid stängning. Den backar i 10 sekunder och försöker igen när listen är fri, andra gången tidigast efter en minut. Tredje gången blir det larm, liksom om listen är påverkad i 5 minuter i sträck. Luckan går inte att stänga så länge listen är påverkad |
| Nödstopp | Motorströmmen bryts av nödstoppsreläet, utan hjälp av programmet. `DI7` stänger också av `DO1`–`DO4`. Inget rör sig igen förrän larmet är kvitterat |
| Fastfrusen lucka | Har luckan inte lämnat ändläget inom 12 s stannar motorn. Ett nytt försök efter en minut, sedan larm |
| Maximal körtid | 180 s tills de riktiga tiderna är uppmätta, därefter 15 % över den längsta. Sedan larm |
| Båda givarna på samtidigt | Luckan stannar och larmar efter 1 s |
| Givare tappar signalen när luckan står still | Larm efter 1 minut. Händer det under utfodring varnar automaten, stänger luckan som vanligt och larmar sedan |
| Givare ändras aldrig under en rörelse | Startlägets givare: motorn stannar efter 12 s, ett nytt försök, sedan larm. Slutlägets givare: larm vid maximal körtid |
| Givare i fel ordning | Luckan stannar och larmar om den når andra ändläget orimligt snabbt, om startlägets givare kommer tillbaka under rörelsen eller om luckan byter ändläge utan att motorn har gått |
| Kabelbrott | Klämlister och nödstopp är kopplade så att ett kabelbrott räknas som påverkad klämlist respektive nödstopp |
| Vila | 20 minuter efter varje öppning eller stängning. En lucka som har stoppats på vägen går att köra för hand direkt, även efter nödstopp. Nya försök efter klämning, fastfrysning eller påfyllning fortsätter samma rörelse och väntar inte |
| Påfyllningsläge | Alla rörelser stoppas. Luckorna väntar 30 sekunder efter att läget har slagits av |
| Uppdatering och omstart | Motorerna stängs av innan kortet uppdateras eller startar om |
| Utan nätverk | Schemat fortsätter. Kortet startar inte om för att nätverket eller Home Assistant saknas |
| Trasig temperaturgivare | Vid bortfall används senast beräknade tre timmars medeltemperatur i upp till sex timmar. Därefter används temperaturen i skåpet, och saknas även den reservtemperaturen |
| Skåpets temperatur | Varning över 30 °C och under −20 °C. Automaten ska stå avstängd på sommaren |
| Dubbel utfodring | Minst 2 timmar mellan två utfodringar, även om klockan ställs tillbaka |
| Klockan hoppar | Ättid och mellanrum räknas om, så att en lucka varken stängs för tidigt eller står öppen för länge |
| Utgångarna | Styrkortet läser tillbaka utgångskretsen två gånger i sekunden. Har den fel läge skrivs rätt läge dit. Hjälper inte det blir det larm efter ungefär 2 sekunder |
| Livstecken | Styrlogiken räknar upp ett värde varje minut. Står det still i 5 minuter larmar telefonen |
| Fri tillgång | Pausas efter larm, stopp och stängning för hand, så att en kvittering aldrig öppnar en lucka. Stänger aldrig på natten |

### Om styrkortet hänger sig

En watchdog startar om styrkortet när programmet har stått still i 5 sekunder. Utgångarna sitter i en egen krets (`TCA9554`) som **behåller sitt läge tills kortet har startat om**:

| Steg | Utgångar och motor |
| :--- | :--- |
| Programmet hänger sig | Utgångarna ligger kvar. En motor som gick fortsätter gå, och klämlist, ändlägesgivare och `DI7` stoppar den inte |
| Efter 5 sekunder | Watchdogen startar om kortet. Utgångarna ligger fortfarande kvar |
| Någon sekund in i uppstarten | Kretsen nollställs: alla utgångar släpps, reläerna slår ifrån och motorn stannar |
| När ingångarna är lästa, ungefär 5 sekunder senare | Stod luckan mellan ändlägena blir det rött larm. Inget rör sig förrän någon kvitterar och kör luckan |
| Därefter | Varningen **styrkortet startade om oväntat**, en rad i händelseloggen och en notis |

En lucka kan alltså fortsätta i ungefär 6–8 sekunder, vilket är 3–4 cm. Uppstartstiden är uppskattad och behöver mätas på det riktiga kortet. Under den tiden är det bara **nödstoppet** som stannar luckan, eftersom nödstoppsreläet inte går via styrkortet. Ställdonets inbyggda ändlägen stannar det i slutet av slaget.

* Försvinner 12 V till kortet släpper alla utgångar direkt.
* Vid uppdatering och vanlig omstart stängs motorerna av först.
* Kraschar programmet tio gånger i rad under uppstarten startar ESPHome i felsäkert läge. Då går bara nätverk och uppdatering, och inget schema körs.
* Slutar utgångskretsen svara kan kortet varken stänga av reläerna eller använda signaltornet och summern. Telefonen larmar, och det är nödstoppet som gäller.

### Strömavbrott

Försvinner 12 V stannar motorerna direkt. Det här händer när strömmen kommer tillbaka:

| Luckan när strömmen försvann | När strömmen är tillbaka |
| :--- | :--- |
| Öppnades, stängdes eller backade, och står mellan ändlägena | Står kvar där den är. Rött larm. Någon måste kvittera och sedan köra luckan för hand |
| Hade börjat stängas men inte hunnit lämna öppet läge (gäller från förvarningen) | Som ovan: står kvar, rött larm |
| Skulle just börja öppnas, eller hade inte hunnit lämna stängt läge | Förblir stängd. Utfodringen hoppas över och en notis kommer |
| Helt öppen under utfodring, stängningen hade inte börjat | Stängs när ättiden är slut, efter 5 sekunders förvarning. Har tiden redan gått ut stängs den direkt efter förvarningen |
| Stängd | Inget händer. Nästa utfodring går enligt schemat. Notis om en utfodring uteblev under avbrottet |
| Helt öppen vid fri tillgång | Står kvar öppen |
| Stängd vid fri tillgång, utan larm eller paus | Öppnas, efter 5 sekunders förvarning |

Läget avgörs av givarna när kortet startar. Dessutom sparas att en stängning har börjat redan under förvarningen, alltså innan motorn startar. Samma sak gäller om kortet startar om av någon annan orsak.

| Det som försvinner | Vad som händer |
| :--- | :--- |
| 230 V eller båda nätaggregaten | Som tabellen ovan. Hinner kortet märka att 12 V försvinner innan det slocknar räknas det inte som nödstopp |
| Bara PSU 1 eller 2 A-säkringen | Kortet slocknar, alla reläer i ställdonens moduler släpper och båda luckorna stannar. Därefter som tabellen ovan |
| Bara PSU 2, 4 A-säkringen eller ett kort avbrott som kortet klarar | Nödstoppsreläet släpper och båda luckorna stannar. Kortet larmar för nödstopp och inget rör sig förrän någon kvitterar |
| `F1` eller `F2` | Bara den luckan stannar. Larm när den inte når ändläget i tid |

Kvittering startar aldrig en rörelse. Nästa rörelse kräver antingen att någon kör luckan, att någon trycker **Återställ funktion** eller att det blir dags för nästa utfodring enligt schemat. Fri tillgång fortsätter först när någon trycker **Mata nu** eller **Återställ funktion**, eller öppnar luckan.

### Det här skyddar inte säkerhetsfunktionerna mot

* **Klämlisten går via styrkortet.** Har kortet hängt sig stoppar den inte luckan. Då är det nödstoppet som gäller, se [Om styrkortet hänger sig](#om-styrkortet-hänger-sig).
* **Kontrollen av utgångarna** ser att kretsen har rätt läge, inte att reläet eller motorn verkligen följer med.
* **Klämlisten gäller bara vid stängning.** Den känner inte av något som kläms när luckan öppnas eller backar.
* **Kabelbrott till en M18-givare** märks bara direkt om givaren är på när kabeln går av. Annars märks det när luckan körs och ändläget uteblir.
* **En kontakt som har bränt fast i nödstoppsreläet** märks bara vid [månadstestet](#testa-nödstoppet-varje-månad).
* **Telefonlarmet** kräver att Home Assistant och internet fungerar.
* Inget här är certifierat som personskydd.

> [!WARNING]
> Påfyllningsläget är bara mjukvara. Tryck in nödstoppet innan du sticker in händer eller armar vid luckan.

---

## 10. Driftsättning

### Förbered

1. Lägg in programmet via USB-C innan kortet kopplas in i skåpet, se [Kom igång](esphome/README.md#kom-igång). Låt **Schema aktivt** vara avstängt.
2. Låt säkringarna `F1` och `F2` vara **urdragna**. Sätt i 2 A och 4 A. Kontrollera att skyddsdioderna i dosorna är märkta `1.5KE18CA`.
3. Slå på 230 V. Ställ in båda nätaggregaten på 12,0 V.
4. Mät plint 7 mot `PTFIX #1`: cirka 12 V i drift och 0 V med intryckt nödstopp.
5. Skruva på antennen innan kortet får ström. Lägg till automaten och dess [egna sidor](esphome/README.md#egna-sidor-i-home-assistant) i Home Assistant. Kontrollera **Wi-Fi-signal** med skåpdörren stängd: −70 dBm eller närmare noll är bra.

### Testa utan motorström

6. Påverka en givare i taget och kontrollera i Home Assistant att rätt **givare öppen**, **givare stängd** eller **klämlist** ändras. Håll metall framför M18-givarna. Slår båda givarna på samma lucka till samtidigt blir det givarfel, kvittera då larmet.
7. Testa signaltornet: nödstoppet ger rött och pip, knappen på skåpet ger fast gult. Lyser lamporna tvärtom är utgångarna inverterade åt fel håll i ESPHome.
8. Kvittera larmet. Öppna lucka 1 från Home Assistant: gult blinkar och efter 5 sekunder ska `R1` på relämodul 1 slå till. Tryck in nödstoppet och kontrollera att både det och nödstoppsreläet släpper direkt. Gör likadant med lucka 2 och relämodul 2. Stängningen (`R2`) testas med motor i steg 13.
9. Återställ nödstoppet och kvittera. Nödstoppsreläet drar, men inget relä på relämodulerna får slå till.
10. Starta om styrkortet med luckorna stängda. Inget relä på relämodulerna får slå till. Stäng sedan av Wi-Fi i routern några minuter: schemat ska fortsätta, och automaten ska komma tillbaka i Home Assistant av sig själv när Wi-Fi är på igen. Har du en nätverkskabel som reserv ska den ta över under tiden.

### Testsidan

Sidan **Test** i Home Assistant visar alla givare live och provar varje lampa, summern och luckorna för sig. Använd den under bygget, se [Testläge](esphome/README.md#testläge).

### Prova fel utan motorström

Gör det här efter steg 10, med `F1` och `F2` **urdragna**. Lyssna på reläerna och titta på lysdioderna på relämodul 1. Simuleringen har redan provat samma fel, men bara det riktiga kortet visar att reläer och kablar följer med. Säger lucka 1 att ställdonet vilar: använd lucka 2, eller vänta. Utan metall framför givarna går luckan att köra direkt.

| Prov | Gör så här | Ska hända | OK |
| :--- | :--- | :--- | :---: |
| Givare fastnar | Metall framför **stängd**. Öppna luckan | `R1` slår till och släpper efter 12 s. Ett nytt försök efter en minut, sedan larm | ☐ |
| Båda givarna | Metall framför **öppen** och **stängd** samtidigt | Larm inom ungefär 2 s | ☐ |
| Ändläge | Öppna med metall framför **stängd**. Ta bort den när `R1` slår till, vänta 25 s och håll metall framför **öppen** | `R1` släpper direkt, inget larm | ☐ |
| Strömavbrott under rörelse | Som ovan, men bryt 230 V medan ingen givare är på. Slå på igen | Inget relä på relämodulerna slår till. Rött larm, även efter 5 minuter. Efter kvittering händer inget | ☐ |
| Strömavbrott vid ändläget | Som ovan, men bryt 230 V i samma stund som metallen når **öppen**, och låt den vara kvar | Inget relä slår till. Antingen öppen utan larm eller rött larm | ☐ |
| Kortet hänger sig | Lägg till [`provning.yaml`](esphome/paket/provning.yaml) enligt texten i filen. Öppna luckan, ta bort metallen när `R1` slår till och tryck **PROV häng programmet** | `R1` släpper efter ungefär 6–8 s. Sedan rött larm, och **Orsak till senaste omstart** visar Watchdog. Skriv upp tiden: ______ s | ☐ |
| Nödstopp när kortet har hängt sig | Som ovan, men tryck in nödstoppet direkt efter | Nödstoppsreläet släpper direkt, utan att vänta på kortet | ☐ |

Tar det mer än 10 sekunder innan `R1` släpper ska orsaken hittas innan motorerna kopplas in. Ta bort `provning.yaml` ur programmet när proven är klara.

### Testa med motor

Räkna med 20 minuters vila mellan körningarna på samma ställdon, även efter steg 8.

11. Sätt i `F1` och `F2` med nödstoppet intryckt. Återställ nödstoppet men kör inget. Mät mot `PTFIX #1` på `R1 NO` på båda relämodulerna: cirka 12 V i drift och 0 V med intryckt nödstopp. Dra sedan ur båda med nödstoppet intryckt, återställ det och kvittera.
12. Sätt i `F1` och öppna lucka 1. Går ställdonet åt fel håll: tryck på nödstoppet, dra ur `F1` och byt plats på ställdonets två ledare på plint 1–2 (plint 3–4 för lucka 2). Gör sedan samma sak med `F2` och lucka 2.
13. Kör varje lucka en hel öppning och en hel stängning. Tryck sedan på **Spara uppmätta körtider**.
14. Tryck på nödstoppet under gång, åt båda hållen. Bryt också 230 V under gång och slå på igen: luckan ska stå still med rött larm, även efter kvittering.
15. Testa klämlisten under stängning med ett mjukt föremål, aldrig med handen. Luckan ska stanna direkt, backa i 10 sekunder och sedan stängas själv när listen är fri. Testa också tre klämningar i rad: då ska rött tändas.

### Ta i drift

16. Lägg in [telefonlarmet och notiserna](esphome/README.md#larm-till-telefonen) och prova med nödstoppet.
17. Fyll i scheman, kontrollera att **Schemakontroll** visar OK och slå på **Schema aktivt**.

---

## 11. Kontrollera innan inkoppling

- [ ] **Plintarnas märkning:** hitta `DICOM`, `DOCOM` och `DGND` på kortet. Namnen är hämtade från Waveshares systerkort med samma in- och utgångar och kan stå som `COM`.
- [ ] **Signaltornet** har gemensam plus.
- [ ] **Summern** är aktiv och för 12 V DC, med plus till `PTFIX #2` och minus till `DO8`.
- [ ] **Skyddsjord:** monteringsplåten och DIN-skenorna har kontakt med `PE`.
- [ ] **`IO1`:** bygeln för spänningen står på 3,3 V.
- [ ] **Klämlisterna** ska reagera längs hela kanten, men inte påverkas av karmen innan givaren för stängd lucka har slagit till.
- [ ] **M18-givarna** ska slå till innan ställdonets inbyggda ändstopp bryter. Annars larmar maxtiden varje gång.
- [ ] **Batteriet** till klockan är laddningsbart, inte CR1220.
- [ ] **Nödstoppsreläet:** bygeln står på `H`, och både `IN1` och `IN2` är kopplade till plint 7. Båda reläerna ska dra i normal drift.
- [ ] **Skyddsdioderna:** märkta `1.5KE18CA`, en i varje dosa mellan plus och minus, och en mellan plint 7 och `PTFIX #1`.
- [ ] **Ställdonens relämoduler:** bygeln står på `L` och kontakterna tål minst 10 A vid 30 V DC.

## Källor

* [Waveshare: ESP32-S3-POE-ETH-8DI-8DO](https://docs.waveshare.com/ESP32-S3-POE-ETH-8DI-8DO)
* [Waveshare: Modbus POE ETH IO 8CH](https://docs.waveshare.com/Modbus_POE_ETH_IO_8CH) (systerkort, koppling av `DICOM` och `DOCOM`)
* [ESPHome Devices: Waveshare ESP32-S3-ETH-8DI-8DO](https://devices.esphome.io/devices/waveshare-esp32-s3-eth-8di-8do/)
* [VEVOR ställdon 12 V, 3000 N, 500 mm](https://vevor.ca/linear-actuators-c_11633/vevor-linear-actuator-12v-20-inch-ip65-waterproof-actuator-660lbs-3000n-0-19-s-p_010975272158)
