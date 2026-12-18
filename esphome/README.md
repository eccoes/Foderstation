# ESPHome för foderautomaten

| Fil | Innehåll |
| :--- | :--- |
| `foderautomat.yaml` | Huvudfil: kortet, givare, knappar och signaltorn |
| `paket/lucka.yaml` | En lucka, används två gånger |
| `paket/schema.yaml` | Ett temperaturschema, används tio gånger (−25 till 20 °C) |
| `paket/natverk.yaml` | Nätverkskabel och Wi-Fi |
| `paket/rgb.yaml` | Lysdioden inne i skåpet |
| `foderlogik.h` | All styrlogik |
| `test/` | Simulerade tester av logiken |

## Kom igång

Kräver ESPHome 2026.11 eller senare.

1. Kopiera `secrets.yaml.exempel` till `secrets.yaml`. Lägg in en egen nyckel (`openssl rand -base64 32`) samt namn och lösenord till ditt Wi-Fi.
2. Kör `esphome run foderautomat.yaml` med USB-C första gången. Därefter går det via nätverket.
3. Lägg till enheten i Home Assistant.
4. Följ **Driftsättning** i [huvuddokumentet](../README.md#10-driftsättning). **Schema aktivt** är avstängt tills du slår på det.

## Scheman

Varje nivå har två fält i Home Assistant:

* **Schema minus 5 grader tider:** till exempel `07:00, 12:00, 17:00, 22:00`. Tomt fält = nivån används inte.
* **Schema minus 5 grader ättid:** hur länge luckan står helt öppen, minst 20 minuter eftersom ställdonet måste vila.

Det ifyllda schema som ligger närmast medeltemperaturen de senaste 3 timmarna används. Mitt emellan två väljs det kallare. Ett byte kräver att det nya schemat är minst en grad närmare, så att valet inte fladdrar.

* Klockslaget är när luckan **börjar** öppnas.
* Det krävs minst 2 timmar mellan två utfodringar, även när temperaturen byter schema mitt på dagen. Kortare avstånd i ett schema visas som fel i **Schemakontroll**, och schemat används inte.
* Schemana sparas i kortet och fungerar utan Home Assistant, så länge klockan är ställd.
* Vid bortfall av temperaturgivaren används senast beräknade tre timmars medeltemperatur i upp till sex timmar. Därefter används **Reservtemperatur**. Startar kortet om medan givaren är borta används reservtemperaturen direkt.

### Egna sidor i Home Assistant

[`foderautomat_dashboard.yaml`](../homeassistant/foderautomat_dashboard.yaml) innehåller två sidor:

* **Översikt:** status för luckor, ställdon, givare, klämlister, nödstopp, temperatur, signaltorn och nätverk. Överst står det om allt fungerar eller vad som behöver ses över. Inget kan startas av misstag härifrån.
* **Styrning och scheman:** luckor, **Mata nu**, kvittering, scheman, summer och nattdämpning.

![Översikten med testvärden](../docs/images/ha-oversikt.png)

Skapa en ny instrumentpanel, öppna YAML-redigeraren för hela panelen och klistra in filen. Ersätt allt innehåll om du redan har en tidigare version.

| På översikten | Betyder |
| :--- | :--- |
| **Öppen** och **Stängd** | `På` när givaren känner av luckan. Båda är `Av` när luckan är mitt emellan |
| **Klämlist** | `OK` när listen är fri. `Problem` när den är intryckt eller har kabelbrott |
| **Nödstopp** | `Säker` i normal drift. `Osäker` när det är intryckt eller har kabelbrott |
| **Ställdon** och **Signaltorn** | Vad styrkortet begär, inte en mätning. Att luckan verkligen rör sig syns på givarna |

## Knappen på skåpet

* **Kort tryck:** påfyllningsläge av eller på. Alla rörelser stannar och gul lampa lyser fast. När du slår av det väntar luckorna 30 sekunder innan de fortsätter där de var.
* **Håll in 3 sekunder:** kvitterar larm. Det går inte så länge nödstoppet är intryckt.

En utfodring som skulle ha startat under påfyllningen börjar efteråt, om det inte har gått för lång tid (ungefär 45 minuter). Är läget på i 30 minuter kommer en notis.

> Påfyllningsläget är bara mjukvara. Tryck in nödstoppet innan du sticker in händer eller armar vid luckan.

## Säkerhet

| Händelse | Vad som händer |
| :--- | :--- |
| Varje klämning | Luckan stannar direkt och backar i 10 sekunder (ungefär 4–5 cm) |
| Första klämningen | Luckan stängs igen när listen har varit fri i 5 sekunder |
| Andra klämningen | Luckan väntar minst en minut och försöker igen |
| Tredje klämningen | Röd lampa och larm. Luckan står kvar tills någon trycker **Kvittera larm** och stänger den |
| Listen är påverkad i 5 minuter i sträck | Röd lampa och larm |
| Nödstopp | Ett eget relä bryter motorströmmen, även om styrkortet har hängt sig. Kräver **Kvittera larm**, även efter omstart |
| Luckan lämnar inte ändläget inom 12 s (fastfrusen) | Motorn stannar. Ett nytt försök efter en minut, sedan larm. Kör du öppningen för hand blir det larm direkt |
| Ändläget nås inte i tid | Luckan stannar och larmar |
| Båda givarna på en lucka är på samtidigt | Luckan stannar, larm om givarfel |
| En givare tappar signalen i 1 minut när luckan står still | Larm. Under utfodring: varning, luckan stängs som vanligt, sedan larm |
| Givarna slår till i fel ordning | Luckan stannar, larm. Kontrollera metallskräp, givarnas avstånd och att motorns ledare inte är omkastade |
| Luckan står halvöppen utan att en utfodring pågår | Fast gult och notis. Den rör sig inte av sig själv |
| Strömavbrott mitt i en rörelse, även om luckan inte hunnit lämna öppet läge | Luckan står kvar med rött larm. Kvittera och kör den för hand |
| Strömavbrott med öppen lucka | Luckan stängs när ättiden är slut |
| Strömavbrott vid utfodringstid | Den utfodringen hoppas över |

Räkningen av klämningar börjar om när luckan har stängts helt. Samma sak gäller när du stänger luckan för hand.

Ett larm avbryter utfodringen på den lucka det gäller, och luckan får inga nya utfodringar förrän larmet är kvitterat. Kvitteringen startar aldrig någon rörelse.

## Signaltorn

| Läge | Grön | Gul | Röd | Summer |
| :--- | :--- | :--- | :--- | :--- |
| Redo, luckorna stängda | Fast (släckt på natten) | – | – | – |
| Utfodring pågår, lucka öppen | Blinkar | – | – | – |
| Lucka i rörelse, eller väntar på nytt försök | – | Blinkar | – | Ett pip före start, tyst på natten |
| Påfyllningsläge, manuellt läge, schemat avstängt eller halvöppen lucka | – | Fast | – | – |
| Varning: Home Assistant borta i 5 minuter, givaren för utetemperatur svarar inte, en luckgivare har tappat signalen eller klockan är inte ställd | Fast (blinkar vid utfodring) | Blinkar | – | – |
| Larm: nödstopp, klämning, fastfrusen lucka, för lång körtid | – | – | Fast | Kort pip var 10:e sekund i 2 minuter |
| Givarfel: båda på samtidigt, tappad signal eller fel ordning | – | – | Blinkar | Som ovan |

Larmar den ena luckan medan den andra rör sig blinkar gult samtidigt med rött. Förvarningen är 5 sekunder före varje rörelse, utom vid öppning efter klämning.

Natten är 22–06 och går att ändra. Bara den fasta gröna lampan och förvarningspipet påverkas.

## Nätverk

Kabeln används i första hand och Wi-Fi är reserv. Kortet byter själv när kabeln tappar kontakten och går tillbaka när den fungerar igen. **Nätverk** i Home Assistant visar vad som används, och du får en notis om kabeln har varit borta i 5 minuter.

* Kabel och Wi-Fi får var sin IP-adress. Låt båda ligga i samma nät, och lägg till automaten i Home Assistant som `foderautomat.local` i stället för med IP-adress. Annars hittar Home Assistant den inte efter ett byte.
* Antennen måste vara ansluten och sitta utanför skåpet om det är av metall.
* Är allt nätverk borta fortsätter schemat som vanligt. Kortet startar inte om.

## Lysdioden inne i skåpet

Grön = nätverk och Home Assistant fungerar. Blå = nätverket fungerar men Home Assistant är borta. Röd = larm eller inget nätverk.

## Larm till telefonen

Automationen finns i [`homeassistant/foderautomat_larm.yaml`](../homeassistant/foderautomat_larm.yaml).

1. Installera Home Assistant-appen på Android-telefonen och logga in.
2. Skapa en ny automation i Home Assistant, välj **Redigera i YAML** och klistra in filen.
3. Byt `notify.mobile_app_min_telefon` till din telefon. Lägg till en rad per telefon.
4. Stäng av eventuell batterioptimering för appen i telefonen.
5. Ska larmet höras även i **Stör ej**: tillåt det för kanalen `alarm_stream` i telefonens inställningar för appens notiser. Kanalen syns först när ett larm har skickats.
6. Prova genom att trycka in nödstoppet.

Larmet skickas igen var tionde minut tills det är kvitterat. Telefonen larmar också om kortet har varit borta i 5 minuter. Är Home Assistant eller internet nere kommer inget larm fram.

### Vanliga notiser

[`foderautomat_notiser.yaml`](../homeassistant/foderautomat_notiser.yaml) läggs in på samma sätt. Den säger till om glömt påfyllningsläge, trasig nätverkskabel, trasig temperaturgivare, trög lucka och halvöppen lucka.

## Körtider

Kör varje lucka en hel öppning och en hel stängning. Tryck sedan på **Spara uppmätta körtider**. Då sparas normaltiderna, och **maximal körtid** sätts 15 % över den längsta. Fram till dess gäller 180 s.

Innan normaltiderna är sparade räknas en hel körning under 20 s som orimligt snabb. Därefter gäller halva normaltiden.

Tar en körning mer än 10 % längre än normalt slås **går trögt** på. Kyla gör ställdonet långsammare, så justera **Gräns för trög lucka** första vintern om det varnar i onödan.

Antal öppningar och stängningar räknas per lucka.

## Testa logiken

```sh
g++ -std=c++17 -o /tmp/t test/test_foderlogik.cpp && /tmp/t
```
