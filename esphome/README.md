# ESPHome för foderautomaten

| Fil | Innehåll |
| :--- | :--- |
| `foderautomat.yaml` | Huvudfil: kortet, givare, knappar och signaltorn |
| `paket/lucka.yaml` | En lucka, används två gånger |
| `paket/schema.yaml` | Ett temperaturschema, används tio gånger (−25 till 20 °C) |
| `foderlogik.h` | All styrlogik |
| `test/` | Simulerade tester av logiken |

## Kom igång

1. Kopiera `secrets.yaml.exempel` till `secrets.yaml` och lägg in en egen nyckel (`openssl rand -base64 32`).
2. Kör `esphome run foderautomat.yaml` med USB-C första gången. Därefter går det via nätverket.
3. Lägg till enheten i Home Assistant.
4. Följ **Driftsättning** i [huvuddokumentet](../README.md#10-driftsättning). **Schema aktivt** är avstängt tills du slår på det.

## Scheman

Varje nivå har två fält i Home Assistant:

* **Schema −5 °C tider:** till exempel `07:00, 12:00, 17:00, 22:00`. Tomt fält = nivån används inte.
* **Schema −5 °C ättid:** hur länge luckan står helt öppen, minst 20 minuter eftersom ställdonet måste vila.

Det ifyllda schema som ligger närmast utetemperaturen används. Mitt emellan två väljs det kallare. Ett byte kräver att det nya schemat är minst en halv grad närmare, så att valet inte fladdrar.

* Klockslaget är när luckan **börjar** öppnas.
* Det krävs minst 2 timmar mellan två utfodringar, även när temperaturen byter schema mitt på dagen. Kortare avstånd i ett schema visas som fel i **Schemakontroll**, och schemat används inte.
* Schemana sparas i kortet och fungerar utan Home Assistant, så länge klockan är ställd.
* Slutar temperaturgivaren svara används senaste värdet i 6 timmar, därefter **Reservtemperatur**.

## Säkerhet

| Händelse | Vad som händer |
| :--- | :--- |
| Varje klämning | Luckan stannar direkt och backar i 10 sekunder (ungefär 4–5 cm) |
| Första klämningen | Luckan stängs igen när listen har varit fri i 5 sekunder |
| Andra klämningen | Luckan väntar minst en minut och försöker igen |
| Tredje klämningen | Röd lampa och larm. Luckan står kvar tills någon trycker **Kvittera larm** och stänger den |
| Listen är påverkad i 5 minuter i sträck | Röd lampa och larm |
| Nödstopp | Allt stannar. Kräver **Kvittera larm**, även efter omstart |
| Ändläget nås inte i tid | Luckan stannar och larmar |
| Båda givarna på en lucka är på samtidigt | Larm om givarfel |
| Strömavbrott under utfodring | Luckan stängs när ättiden är slut |
| Strömavbrott vid utfodringstid | Den utfodringen hoppas över |

Räkningen av klämningar börjar om när luckan har stängts helt. Samma sak gäller när du stänger luckan för hand.

Ett larm avbryter utfodringen på den lucka det gäller, och luckan får inga nya utfodringar förrän larmet är kvitterat.

## Signaltorn

| Ljus | Betyder |
| :--- | :--- |
| Gult | En lucka öppnas eller stängs, eller väntar på ett nytt försök efter klämning |
| Grönt | Båda luckorna står helt öppna eller helt stängda |
| Rött | Larm |
| Släckt | En lucka har stoppats för hand halvvägs |

Gult tänds 5 sekunder före varje rörelse och summern piper kort. Undantaget är öppning efter klämlarm, som går direkt.

## Larm till telefonen

Automationen finns i [`homeassistant/foderautomat_larm.yaml`](../homeassistant/foderautomat_larm.yaml).

1. Installera Home Assistant-appen på Android-telefonen och logga in.
2. Skapa en ny automation i Home Assistant, välj **Redigera i YAML** och klistra in filen.
3. Byt `notify.mobile_app_min_telefon` till din telefon. Lägg till en rad per telefon.
4. Stäng av eventuell batterioptimering för appen i telefonen.
5. Ska larmet höras även i **Stör ej**: tillåt det för kanalen `alarm_stream` i telefonens inställningar för appens notiser. Kanalen syns först när ett larm har skickats.
6. Prova genom att trycka in nödstoppet.

Larmet skickas igen var tionde minut tills det är kvitterat. Telefonen larmar också om kortet har varit borta i 5 minuter. Är Home Assistant eller internet nere kommer inget larm fram.

## Maximal körtid

Startvärdet är 180 s per lucka. Läs av **uppmätt öppningstid** och **uppmätt stängningstid** i Home Assistant efter provkörning och sätt **maximal körtid** cirka 15 % över den längsta.

## Testa logiken

```sh
g++ -std=c++17 -o /tmp/t test/test_foderlogik.cpp && /tmp/t
```
