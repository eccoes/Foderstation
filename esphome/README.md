# ESPHome för foderautomaten

| Fil | Innehåll |
| :--- | :--- |
| `home-assistant.yaml` | Det enda som behövs i ESPHome Builder. Hämtar resten från GitHub |
| `foderautomat.yaml` | Huvudfil: kortet, givare, knappar och signaltorn |
| `paket/lucka.yaml` | En lucka, används två gånger |
| `paket/schema.yaml` | Ett temperaturschema, används tio gånger (−25 till 20 °C) |
| `paket/natverk.yaml` | Wi-Fi, med nätverkskabel som reserv |
| `paket/rgb.yaml` | Lysdioden inne i skåpet |
| `foderlogik.h` | All styrlogik |
| `test/` | Simulerade tester av logiken |

## Kom igång

Kräver ESPHome 2026.11 eller senare. Se versionen i ESPHome Builder och uppdatera tillägget om den är äldre.

### Med ESPHome Builder i Home Assistant

Programmet består av flera filer. Du behöver inte kopiera dem: en kort fil hämtar resten från GitHub när du bygger.

1. Öppna **ESPHome Builder** och tryck **Secrets** uppe till höger. Lägg till tre rader sist och spara:
   ```yaml
   foder_api_nyckel: "en egen nyckel"
   foder_wifi_namn: "namnet på ditt Wi-Fi"
   foder_wifi_losenord: "lösenordet till ditt Wi-Fi"
   ```
   Nyckeln ska vara 32 slumpade byte i base64, alltså 44 tecken som slutar med `=`. Den finns att hämta på [ESPHomes sida om API-nyckeln](https://esphome.io/components/api/#configuration-variables), eller med `openssl rand -base64 32`.
2. Tryck **+ New device**, välj **Continue** och skriv namnet `foderautomat`. Välj **ESP32-S3** och **Skip** när den frågar om installation.
3. Tryck **Edit** på den nya enheten. Ta bort allt som står där, klistra in hela [`home-assistant.yaml`](home-assistant.yaml) och tryck **Save**.
4. Anslut kortet med USB-C till datorn som har Home Assistant öppet i Chrome eller Edge. Tryck **Install** och välj **Plug into this computer**. Första bygget tar 5–15 minuter.

   Det valet kräver att Home Assistant öppnas via `https`. Saknas det, eller går det inte att välja: välj **Manual download** och **Factory format**. Öppna sedan [web.esphome.io](https://web.esphome.io) i Chrome eller Edge på datorn med kortet, tryck **Connect** och **Install**, och välj filen.
5. Därefter går uppdateringar via Wi-Fi: **Install** och **Wirelessly**.
6. Lägg till enheten i Home Assistant när den dyker upp under **Inställningar → Enheter och tjänster**.

Varje gång du bygger hämtas den senaste versionen från GitHub, högst en gång per dygn. Bygg om när något har ändrats i programmet.

### Från en dator

1. Kopiera `secrets.yaml.exempel` till `secrets.yaml`. Lägg in en egen nyckel (`openssl rand -base64 32`) samt namn och lösenord till ditt Wi-Fi.
2. Kör `esphome run foderautomat.yaml` med USB-C första gången. Därefter går det via nätverket.
3. Lägg till enheten i Home Assistant.

### Därefter

Följ **Driftsättning** i [huvuddokumentet](../README.md#10-driftsättning). **Schema aktivt** är avstängt tills du slår på det.

## Scheman

![Schemasidan med testvärden](../docs/images/ha-schema.png)

På sidan **Schema** i Home Assistant finns en rad för var femte grad. Tryck på en rad för att ändra den:

* **Bestämda tider:** skriv till exempel `7`, `0730` eller `7.30`. Ta bort en tid med **×**. En rad utan tider visar vilket schema som används i stället.
* **Luckan är öppen:** ättiden, minst 20 minuter eftersom ställdonet måste vila.
* **Fri tillgång:** luckorna står öppna dygnet runt vid den temperaturen. Tiderna sparas till nästa gång du väljer **Bestämda tider**.

Raden med grön punkt gäller nu. **≤ −25°** gäller även när det är kallare, och **≥ 20°** även när det är varmare.

Det ifyllda schema som ligger närmast medeltemperaturen de senaste 3 timmarna används. Mitt emellan två väljs det kallare. Ett byte kräver att det nya schemat är minst en grad närmare, så att valet inte fladdrar.

* Klockslaget är när luckan **börjar** öppnas.
* Det krävs minst 2 timmar mellan två utfodringar, även när temperaturen byter schema mitt på dagen. Kortare avstånd i ett schema visas som fel i **Schemakontroll**, och schemat används inte.
* Schemana sparas i kortet och fungerar utan Home Assistant, så länge klockan är ställd.
* Vid bortfall av temperaturgivaren används senast beräknade tre timmars medeltemperatur i upp till sex timmar. Därefter används temperaturen i skåpet, och saknas även den **Reservtemperatur**. Skåpet är oftast några grader varmare än ute. Startar kortet om medan givaren ute är borta används skåpet eller reservtemperaturen direkt. **Temperatur för schemat** på sidan Schema visar vilken som gäller.

### Fri tillgång

Fri tillgång väljs per temperatur, eller med knappen **Fri tillgång vid alla temperaturer** som gäller även om **Schema aktivt** är av.

* Luckorna öppnas med vanlig förvarning och står sedan öppna, även på natten.
* När fri tillgång är slut stängs de med förvarning och klämskydd, men aldrig under **Natt från** till **Natt till** eller när klockan inte är ställd. Då väntar de. Det gäller även om du stänger av fri tillgång för hand.
* Efter **larm, Stoppa allt eller om du stänger en lucka för hand** är fri tillgång pausad för den luckan. Kvittering öppnar den inte. Tryck **Mata nu** eller öppna luckan för att fortsätta. Gul lampa blinkar så länge, och efter 10 minuter kommer en notis.
* Efter ett strömavbrott står en öppen lucka kvar. En stängd lucka öppnas, om fri tillgång inte var pausad och inget larm finns.
* Efter en omstart väntar kortet i upp till tre minuter på temperaturen innan luckorna får ändra läge.

### Utebliven utfodring

Blir en utfodring inte av får du en notis med klockslag och lucka, och gul lampa blinkar. Det gäller när:

* luckan har ett larm som inte är kvitterat
* påfyllningsläget var på så länge att tiden gick ut
* automaten var utan ström vid utfodringstiden. Då kommer notisen när strömmen är tillbaka.

Tryck **Mata nu** om hästarna ska få mat ändå. Varningen försvinner när luckan öppnas eller när någon kvitterar. En utfodring som hoppas över för att den ligger för nära den förra räknas inte som utebliven. Är alla scheman tomma eller felaktiga kommer också en notis.

### Påminnelse om påfyllning

Automaten kan inte se hur mycket hö som är kvar. Den räknar i stället hur länge luckorna har stått öppna sedan senaste påfyllningen (**Öppettid, hö** på översikten, medelvärdet av båda luckorna).

1. Låt **Påminn efter** stå på 0 tills du har sett hur många timmar en bal räcker.
2. Ställ sedan in lite mindre än så. Vid den gränsen kommer en notis.

Tiden nollas när påfyllningsläget har varit på i minst två minuter och slås av. Fyller du på med nödstoppet intryckt i stället trycker du **Höet är påfyllt**. Vid fri tillgång äter hästarna inte hela tiden, så då räcker balen fler timmar än vid bestämda tider.

### Egna sidor i Home Assistant

[`foderautomat_dashboard.yaml`](../homeassistant/foderautomat_dashboard.yaml) innehåller fem sidor:

* **Översikt:** status för luckor, ställdon, givare, klämlister, nödstopp, temperatur, signaltorn och nätverk. Överst står det om allt fungerar eller vad som behöver ses över. Inget kan startas av misstag härifrån.
* **Schema:** tider, ättid och fri tillgång.
* **Styrning:** luckor, **Mata nu**, kvittering, **Återställ funktion**, påminnelse om påfyllning, summer och nattdämpning.
* **Diagnostik:** händelselogg, klocka, omstarter, körtider och räknare.
* **Test:** testläge för byggtiden och felsökning.

![Översikten med testvärden](../docs/images/ha-oversikt.png)

![Styrsidan med testvärden](../docs/images/ha-styrning.png)

![Diagnostiksidan med testvärden](../docs/images/ha-diagnostik.png)

1. Kopiera [`foderschema-card.js`](../homeassistant/foderschema-card.js) till mappen `www` bredvid `configuration.yaml`, till exempel med tillägget File editor eller Samba. Skapa mappen om den saknas, och starta då om Home Assistant.
2. Öppna **Inställningar → Instrumentpaneler → ⋮ → Resurser** och lägg till `/local/foderschema-card.js` som **JavaScript-modul**. Syns inte Resurser behöver du slå på avancerat läge i din profil.
3. Skapa en ny instrumentpanel, öppna YAML-redigeraren för hela panelen och klistra in filen. Ersätt allt innehåll om du redan har en tidigare version.
4. Ladda om sidan. Står det att kortet inte finns: töm webbläsarens cache.

Filen innehåller både schemakortet och händelseloggen. När den uppdateras höjer du siffran sist i adressen, till exempel `/local/foderschema-card.js?v=3`, så att den nya filen läses in.

| På översikten | Betyder |
| :--- | :--- |
| **Systemstatus** | `OK`: allt fungerar. `Varning`: något behöver ses över, orsaken står överst på sidan. Påfyllningsläge och avstängt schema räknas dit. `Larm`: en lucka är stoppad. `Startar`: kortet läser in givarna. `Otillgänglig`: Home Assistant har ingen kontakt med kortet |
| **Öppen** och **Stängd** | `På` när givaren känner av luckan. Båda är `Av` när luckan är mitt emellan |
| **Klämlist** | `OK` när listen är fri. `Problem` när den är intryckt eller har kabelbrott |
| **Nödstopp** | `Säker` i normal drift. `Osäker` när det är intryckt eller har kabelbrott |
| **Ställdon** och **Signaltorn** | Vad styrkortet begär, inte en mätning. Att luckan verkligen rör sig syns på givarna |

## Knappen på skåpet

* **Kort tryck:** påfyllningsläge av eller på. Alla rörelser stannar och gul lampa lyser fast. När du slår av det väntar luckorna 30 sekunder innan de fortsätter där de var.
* **Håll in 3 sekunder:** kvitterar larm. Det går inte så länge nödstoppet är intryckt.

En utfodring som skulle ha startat under påfyllningen börjar efteråt, om det inte har gått för lång tid (ungefär 45 minuter). Är läget på i 30 minuter kommer en notis.

> Påfyllningsläget är bara mjukvara. Tryck in nödstoppet innan du sticker in händer eller armar vid luckan.

## Testläge

Sidan **Test** i Home Assistant är till för byggtiden och felsökning. Slå på **Testläge** först. Då:

* står schemat och fri tillgång still, och luckorna står kvar som de står,
* kan varje lampa i signaltornet och summern provas för sig. En lampa lyser i 5 sekunder, summern piper i 1 sekund,
* lägger ett kort tryck på knappen på skåpet bara en rad i händelseloggen, i stället för att slå på påfyllningsläget,
* visas alla givare, klämlister, nödstoppet och knappen live,
* körs luckorna för hand med samma skydd som vanligt: förvarning, klämlist, ändlägen, maxtid och nödstopp.

Testläget ger gul lampa och **Varning** i systemstatus, och stängs av sig självt efter två timmar och när kortet startar om. Utan givare och ställdon går det att prova reläerna: luckan stannar efter 12 sekunder, eftersom startlägets givare aldrig släpper, och det blir larm.

## Återställ efter larm

1. Ta reda på varför det larmade. Ta bort is, snö och annat som sitter i vägen.
2. Tryck **Kvittera larm**. Inget rör sig.
3. Se till att ingen står vid luckorna och tryck **Återställ funktion** på sidan Styrning. Gult blinkar i 5 sekunder innan luckorna rör sig.

Luckorna körs dit de ska vara just nu:

| Enligt schemat | Luckan |
| :--- | :--- |
| Minst 5 minuter kvar av en utfodring | Öppnas och stängs när ättiden är slut, men tidigast efter 20 minuter |
| Ingen utfodring nu, eller schemat är avstängt | Stängs |
| Fri tillgång | Öppnas |

En lucka som redan står rätt rör sig inte. En lucka som har stannat på vägen startar direkt, men en som står helt öppen eller stängd kan behöva vila i upp till 20 minuter först. Klämskyddet fungerar som vanligt. Luckor som inte följer schemat berörs inte. Händer inget: titta på **Händelse** under knappen, där står varför.

## Säkerhet

| Händelse | Vad som händer |
| :--- | :--- |
| Varje klämning | Luckan stannar direkt och backar i 10 sekunder (ungefär 4–5 cm) |
| Första klämningen | Luckan stängs igen när listen har varit fri i 5 sekunder |
| Andra klämningen | Luckan väntar minst en minut och försöker igen |
| Tredje klämningen | Röd lampa och larm. Luckan står kvar tills någon trycker **Kvittera larm** och stänger den |
| Listen är påverkad i 5 minuter i sträck | Röd lampa och larm |
| Nödstopp | Ett eget relä bryter motorströmmen, även om styrkortet har hängt sig. Kräver **Kvittera larm**, även efter omstart. Stannade luckan på vägen kan du sedan öppna eller stänga den för hand direkt, utan att vänta på vilan |
| Luckan lämnar inte ändläget inom 12 s (fastfrusen) | Motorn stannar. Ett nytt försök efter en minut, sedan larm. Gör så här: ta bort hindret, tryck **Kvittera larm** och kör luckan för hand. Den behöver inte vila först. Sitter den fortfarande fast stannar den igen efter 12 s. Vid handkörd öppning blir det då larm direkt, utan nytt försök |
| Ändläget nås inte i tid | Luckan stannar och larmar |
| Båda givarna på en lucka är på samtidigt | Luckan stannar, larm om givarfel |
| En givare tappar signalen i 1 minut när luckan står still | Larm. Under utfodring: varning, luckan stängs som vanligt, sedan larm |
| Givarna slår till i fel ordning | Luckan stannar, larm. Kontrollera metallskräp, givarnas avstånd och att motorns ledare inte är omkastade |
| Luckan står halvöppen utan att en utfodring pågår | Fast gult och notis. Den rör sig inte av sig själv |
| Strömavbrott mitt i en rörelse, även om luckan inte hunnit lämna öppet läge | Luckan står kvar med rött larm. Kvittera och tryck **Återställ funktion**, eller kör den för hand |
| Strömavbrott med öppen lucka | Luckan stängs när ättiden är slut. Vid fri tillgång står den kvar öppen |
| Strömavbrott vid utfodringstid | Den utfodringen hoppas över, och en notis kommer när strömmen är tillbaka |

Räkningen av klämningar börjar om när luckan har stängts helt. Samma sak gäller när du stänger luckan för hand.

Ett larm avbryter utfodringen på den lucka det gäller, och luckan får inga nya utfodringar förrän larmet är kvitterat. Kvitteringen startar aldrig någon rörelse.

## Signaltorn

| Läge | Grön | Gul | Röd | Summer |
| :--- | :--- | :--- | :--- | :--- |
| Redo, luckorna stängda | Fast (släckt på natten) | – | – | – |
| Utfodring pågår, lucka öppen | Blinkar | – | – | – |
| Fri tillgång, lucka öppen | Fast (släckt på natten) | – | – | – |
| Lucka i rörelse, eller väntar på nytt försök | – | Blinkar | – | Ett pip före start, tyst på natten |
| Påfyllningsläge, manuellt läge, schemat avstängt eller halvöppen lucka | – | Fast | – | – |
| Varning: Home Assistant borta i 5 minuter, givaren för utetemperatur eller givaren i skåpet svarar inte, skåpet är varmare än 30 °C eller kallare än −20 °C, en luckgivare har tappat signalen, klockan är inte ställd, inget giltigt schema finns, en utfodring uteblev, fri tillgång är pausad, kortet startade om oväntat eller klockkretsen hade tappat tiden | Fast (blinkar vid utfodring) | Blinkar | – | – |
| Larm: nödstopp, klämning, fastfrusen lucka, för lång körtid | – | – | Fast | Kort pip var 10:e sekund i 2 minuter |
| Givarfel: båda på samtidigt, tappad signal eller fel ordning | – | – | Blinkar | Som ovan |

Larmar den ena luckan medan den andra rör sig blinkar gult samtidigt med rött. Förvarningen är 5 sekunder före varje rörelse, utom vid öppning efter klämning.

Natten är 22–06 och går att ändra. Bara den fasta gröna lampan och förvarningspipet påverkas.

## Nätverk

Wi-Fi används i första hand. Nätverkskabel behövs inte, men ansluter du en blir den reserv: kortet byter själv när Wi-Fi tappar kontakten och går tillbaka när det fungerar igen. **Nätverk** i Home Assistant visar vad som används. Går automaten på kabeln i 5 minuter kommer en notis.

* **Wi-Fi-signal** på sidan Diagnostik ska helst vara −70 dBm eller närmare noll. Är den sämre än −80 dBm: flytta antennen eller routern.
* Utan kabel finns ingen reserv. Försvinner Wi-Fi får du larm om att automaten saknar kontakt efter 5 minuter.
* Med kabel: kabel och Wi-Fi får var sin IP-adress. Låt båda ligga i samma nät, och lägg till automaten i Home Assistant som `foderautomat.local` i stället för med IP-adress. Annars hittar Home Assistant den inte efter ett byte.
* Antennen måste vara ansluten. Skåpet är av plast, men monteringsplåten skymmer signalen. Sätt därför antennen utanpå skåpet.
* Är allt nätverk borta fortsätter schemat som vanligt. Kortet startar inte om.

## Lysdioden inne i skåpet

Ljuset pulserar varannan sekund så länge programmet går. Lyser det stilla har kortet hängt sig.

Grön = nätverk och Home Assistant fungerar. Blå = nätverket fungerar men Home Assistant är borta. Röd = larm eller inget nätverk.

## Larm till telefonen

Automationen finns i [`homeassistant/foderautomat_larm.yaml`](../homeassistant/foderautomat_larm.yaml).

1. Installera Home Assistant-appen på Android-telefonen och logga in.
2. Skapa en ny automation i Home Assistant, välj **Redigera i YAML** och klistra in filen.
3. Byt `notify.mobile_app_min_telefon` till din telefon, till exempel `notify.mobile_app_pixel_10_pro_xl`. Lägg till en rad per telefon. Byt `sida` till adressen till foderautomatens sida, så öppnas den när du trycker på en notis.
4. Stäng av eventuell batterioptimering för appen i telefonen.
5. Ska larmet höras även i **Stör ej**: tillåt det för kanalen `alarm_stream` i telefonens inställningar för appens notiser. Kanalen syns först när ett larm har skickats.
6. Prova genom att trycka in nödstoppet.

Larmet skickas igen var tionde minut tills det är kvitterat. Telefonen larmar också om kortet har varit borta i 5 minuter, eller om livstecknet har stått still lika länge. Är Home Assistant eller internet nere kommer inget larm fram.

### Vanliga notiser

[`foderautomat_notiser.yaml`](../homeassistant/foderautomat_notiser.yaml) läggs in på samma sätt. Den säger till om utebliven utfodring, dags att fylla på, glömt påfyllningsläge, förlorat Wi-Fi när kabel finns, trasig temperaturgivare, trög lucka, halvöppen lucka, oväntad omstart och klockkrets som har tappat tiden.

## Körtider

Kör varje lucka en hel öppning och en hel stängning. Tryck sedan på **Spara uppmätta körtider**. Då sparas normaltiderna, och **maximal körtid** sätts 15 % över den längsta. Fram till dess gäller 180 s för maximal körtid.

Kortet sparar sedan de tio senaste hela körningarna för varje lucka och riktning, och räknar ut medianen. Sparar du aldrig själv blir medianen av de tio första normaltid för varningen. Tryck på knappen igen efter service, så sparas de nya medianerna.

Innan normaltiderna är sparade räknas en hel körning under 20 s som orimligt snabb. Därefter gäller halva normaltiden.

**Går trögt** slås på i två fall:

| Det som händer | Varning när |
| :--- | :--- |
| Luckan blir långsammare efter hand | Medianen ligger mer än 10 % över normaltiden |
| En körning tar plötsligt mycket längre tid | Den tar mer än 20 % längre än medianen av de tidigare. Försvinner när nästa körning är normal |

**Lucka 1, körtider** på sidan Diagnostik talar om vilket det är. Båda gränserna följer **Gräns för trög lucka**. Kyla gör ställdonet långsammare, så höj den första vintern om det varnar i onödan.

Diagrammet längst ned visar körtiden vecka för vecka under ett år. Går luckan långsammare på vintern och kommer tillbaka på våren är det kylan. Kommer den inte tillbaka är det slitage eller något som tar emot.

Antal öppningar och stängningar räknas per lucka.

## Diagnostik

### Händelseloggen

Kortet sparar de 50 senaste händelserna, och sidan visar de 20 senaste. De finns kvar efter strömavbrott, och även det som hände utan nätverk kommer med. Den sista sekunden före ett strömavbrott kan saknas. Händelser innan klockan var ställd får rätt tid i efterhand.

### Klockan

| Visas | Betyder |
| :--- | :--- |
| **Klocka:** OK, vintertid eller sommartid | Klockan är ställd |
| Inte ställd, schemat står still | Varken klockkretsen eller Home Assistant har gett någon tid. Gul lampa |
| Hoppade fram eller bakåt | Klockan ändrades mer än 30 sekunder på en gång. Visas i ett dygn |
| **Klockkrets:** OK | Klockkretsen på kortet gick högst 9 sekunder fel när Home Assistant ställde den |
| Gick fel, rättad | Den gick minst 10 sekunder fel. Normalt efter lång tid utan nätverk |
| Hade tappat tiden | Batteriet på kortet är slut, saknas eller sitter fel. Varning och notis |

* **När sommartiden börjar** hoppar klockan från 02 till 03. En utfodring däremellan körs kl. 03.
* **När vintertiden börjar** kommer timmen 02–03 två gånger. Utfodringen körs bara den första gången.
* Hoppar klockan förbi en utfodring med högst en dryg timme körs den direkt. Är hoppet längre får du en notis om att den uteblev.

### Omstarter

| Orsak | Att göra |
| :--- | :--- |
| Strömmen slogs på eller RESET-knappen | Normalt efter strömavbrott |
| Uppdatering eller omstart från programmet | Normalt |
| Watchdog, styrkortet hade hängt sig | Händer det mer än en gång: läs loggen i ESPHome och sök fel i programmet |
| Programfel | Läs loggen i ESPHome |
| För låg spänning | Kontrollera PSU 1, 2 A-säkringen och matningen till kortet |

De tre sista är oväntade. De ger gul lampa och notis tills någon kvitterar. Vad utgångarna gör under tiden står i [Om styrkortet hänger sig](../README.md#om-styrkortet-hänger-sig).

## Automatiska kontroller på GitHub

[`kontroll.yml`](../.github/workflows/kontroll.yml) körs på varje pull request och varje gång `main` ändras. Den bygger testerna med `-Wall -Wextra` där varningar räknas som fel, kör alla simuleringar, kontrollerar alla YAML-filer, provar larm och notiser i Home Assistant, bygger programmet för styrkortet och kör det mot ett simulerat kort.

Resultatet syns på pull requesten som **Godkänt**. För att GitHub ska vägra slå ihop en pull request som är röd måste det krävas: **Settings → Rules → Rulesets → New branch ruleset**, välj `main`, slå på **Require status checks to pass** och lägg till `Godkänt`. Då går det inte heller att spara direkt till `main` utan pull request, om du inte lägger till dig själv i **Bypass list**.

## Testa logiken

```sh
g++ -std=c++17 -Wall -Wextra -o /tmp/t test/test_foderlogik.cpp && /tmp/t
```

## Testa hela programmet mot ett simulerat kort

```sh
pip install esphome==2026.12.1
python test/integration/kor.py
```

Här körs det riktiga ESPHome-programmet på en dator, mot simulerade kretsar, reläer, luckor och givare. Testerna provar bland annat att utgångskretsen slutar svara, att en utgång eller ett relä fastnar, att givare fastnar, nödstopp under rörelse, att programmet hänger sig och strömavbrott precis vid ändläget. Det tar ungefär tre minuter och fungerar på Linux.

Tiden för omstart på det riktiga kortet, störningar på kablarna och Wi-Fi går inte att simulera. Det provas med [listan i driftsättningen](../README.md#prova-fel-utan-motorström).
