// Styrlogik för foderautomaten.
// Ren C++ utan beroenden till ESPHome, så att den kan testas på en vanlig dator
// (se test/test_foderlogik.cpp). foderautomat.yaml kopplar ihop den med in- och utgångar.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace foder {

enum Larm : uint8_t { INGET = 0, NODSTOPP, KLAMNING, MAXTID_OPPNA, MAXTID_STANG, GIVARFEL, SITTER_FAST, AVBRUTEN, GIVARE_TAPPAD, FEL_ORDNING, UTGANGSFEL };
enum Fas : uint8_t { VILANDE = 0, SKA_OPPNA, OPPEN, SKA_STANGA };  // var i en utfodring luckan är
enum Rorelse : uint8_t { STILLA = 0, FORVARNAR, KOR };

// Det som måste överleva en omstart.
struct SparadLucka {
  uint32_t stang_vid;   // klockslag (epoch) då luckan senast ska börja stängas
  uint32_t vila_till;   // klockslag då ställdonet har vilat klart
  uint16_t attid_s;     // hur länge luckan ska stå öppen
  uint8_t fas;          // bit 0-1: fas, bit 2: fri tillgång pausad, bit 3: fri tillgång, bit 4-6: klämningar, bit 7: rörelsen påbörjad
  uint8_t larm;
};
struct Sparat {
  SparadLucka lucka[2];
  uint32_t senaste_start;  // senaste utfodringens start (epoch)
  uint32_t oppningar[2];
  uint32_t stangningar[2];
  uint32_t senast_foder;   // när en lucka senast sågs öppen (epoch)
  uint32_t oppet_min;      // öppettid sedan påfyllningen, sparas var tionde minut
  uint32_t pafylld;        // senaste påfyllningen (epoch)
};
static_assert(sizeof(Sparat) == 14 * sizeof(uint32_t), "ändra storleken på sparat i foderautomat.yaml");

// Händelseloggen. Lägg bara till nya koder sist, de sparas i styrkortet.
enum Kod : uint8_t {
  L_TOM = 0, L_OMSTART, L_UTFODRING, L_UTEBLEV, L_FOR_NARA, L_OPPNAD, L_STANGD, L_KLAMD, L_LARM, L_KVITTERAD, L_STOPPAD,
  L_HAND_OPPNA, L_HAND_STANG, L_PAFYLLNING, L_PAFYLLNING_AV, L_PAFYLLT, L_FRI, L_FRI_SLUT, L_KLOCKA_STALLD, L_KLOCKA_FRAM,
  L_KLOCKA_BAK, L_SOMMARTID, L_VINTERTID, L_RTC_SKILLNAD, L_RTC_TAPPAT, L_HA_BORTA, L_HA_TILLBAKA, L_TEMP_BORTA,
  L_TEMP_TILLBAKA, L_TROG, L_ATERSTALL, L_SKAP_VARMT, L_SKAP_KALLT, L_SKAP_OK, L_SKAPGIVARE_BORTA, L_SKAPGIVARE_TILLBAKA,
  L_TESTLAGE, L_TESTLAGE_AV, L_KNAPP_TEST, L_TEST_UTGANG
};
enum Orsak : uint8_t { O_OKAND = 0, O_STROM, O_PROGRAM, O_WATCHDOG, O_KRASCH, O_UNDERSPANNING, O_USB };
struct Logg {
  uint32_t tid;   // epoch, eller sekunder sedan start om klockan inte var ställd
  uint8_t kod;
  uint8_t lucka;  // 0 = gäller inte en viss lucka
  uint16_t v;
};
struct Korhist {
  static constexpr int N = 10;
  uint16_t tid[N];  // tiondels sekunder
  uint16_t antal, plats;
  uint16_t normal;  // median av de tio första, används om ingen normaltid är sparad
  uint16_t plotslig;
};
// Statistik och händelselogg. Sparas i styrkortet men påverkar aldrig luckorna.
struct Historik {
  static constexpr int N = 50;
  Korhist kor[2][2];  // [lucka][öppning, stängning]
  uint32_t klamningar[2];
  uint32_t uteblivna, omstarter, ovantade;
  uint32_t utfodring, dag, idag;  // senaste utfodringen (epoch), dagnummer och antal den dagen
  uint32_t plats;
  Logg logg[N];
};
static_assert(sizeof(Historik) == 137 * 4, "Ändra även storleken på historik i foderautomat.yaml");

// Läser klockkretsens sju register (BCD, UTC). Returnerar epoch, eller 0 om klockan har stannat eller är ogiltig.
inline uint32_t rtc_tid(const uint8_t *r) {
  auto bcd = [](uint8_t x) { return (x >> 4) * 10 + (x & 15); };
  if (r[0] & 0x80)
    return 0;
  int s = bcd(r[0] & 0x7F), m = bcd(r[1] & 0x7F), h = bcd(r[2] & 0x3F), d = bcd(r[3] & 0x3F), man = bcd(r[5] & 0x1F), ar = 2000 + bcd(r[6]);
  if (s > 59 || m > 59 || h > 23 || d < 1 || d > 31 || man < 1 || man > 12 || ar < 2024)
    return 0;
  int y = ar - (man <= 2), era = y / 400, yoe = y - era * 400, doy = (153 * (man + (man > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int dagar = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
  return static_cast<uint32_t>(dagar) * 86400 + h * 3600 + m * 60 + s;
}

// Tider som är gemensamma för båda luckorna.
struct Installning {
  uint32_t vila_s = 20 * 60;
  uint32_t forvarning_ms = 5000;
  uint32_t vandpaus_ms = 1000;
  uint32_t klamvantan_s = 5 * 60;  // så länge väntar stängningen på att klämlisten blir fri
  uint8_t klam_max = 3;            // vid så många klämningar under samma stängning blir det larm
  uint32_t fri_ms = 5000;          // listen ska ha varit fri så länge före ett nytt försök
  uint32_t backa_ms = 10000;       // så länge backar luckan efter varje klämning
  uint32_t klampaus_ms = 60000;    // väntan efter andra klämningen
  uint32_t fast_s = 12;            // har luckan inte lämnat sitt ändläge efter så lång tid sitter den fast
  uint32_t fastpaus_ms = 60000;    // väntan före det enda nya försöket
  uint32_t pafyllning_ms = 120000;    // så länge ska påfyllningsläget ha varit på för att räknas som påfyllt
  uint32_t testlage_ms = 2 * 3600 * 1000UL;  // testläget stängs av sig självt efter så lång tid
  uint32_t service_efter_ms = 30000;  // så länge står luckorna still efter påfyllningsläget
  uint32_t tappad_ms = 60000;      // så länge får ett känt ändläge saknas innan givaren räknas som tappad
  uint32_t orimlig_ms = 1000;      // så länge ska en orimlig kombination bestå
  float kortast_s = 20;            // snabbare från ändläge till ändläge är orimligt när normaltiden inte är känd
  float trog_procent = 10;         // körtid över normalt som ger varning
  uint32_t klockhopp_s = 30;       // större ändring än så räknas som att klockan har hoppat
  uint32_t mellanrum_min = 120;    // minsta tid mellan två utfodringar
};

struct Ingangar {
  bool oppen = false;
  bool stangd = false;
  bool list_fri = false;
};

class Lucka {
 public:
  Ingangar in;
  uint32_t maxtid_s = 180;
  Fas fas = VILANDE;
  Larm larm = INGET;
  uint32_t larm_ms = 0;
  std::string meddelande;
  float normal_oppna = 0, normal_stang = 0;  // 0 = ingen körtidsvarning
  uint32_t oppningar = 0, stangningar = 0, klamda = 0;
  Korhist kor[2] = {};  // öppning, stängning
  float tid_oppna = NAN, tid_stang = NAN;  // senaste uppmätta körtid i sekunder

  bool ut_oppna() const { return rorelse_ == KOR && riktning_ > 0; }
  bool ut_stang() const { return rorelse_ == KOR && riktning_ < 0; }
  bool i_rorelse() const { return rorelse_ != STILLA; }
  int riktning() const { return rorelse_ == STILLA ? 0 : riktning_; }

  void ladda(const SparadLucka &s, uint32_t ms) {
    fas = static_cast<Fas>(s.fas & 3);
    fri_ = s.fas & FRI;
    fri_paus_ = s.fas & FRI_PAUS;
    klam_antal_ = fas == SKA_STANGA ? (s.fas >> 4) & 7 : 0;
    bool paborjad = s.fas & PABORJAD;
    larm = s.larm <= UTGANGSFEL ? static_cast<Larm>(s.larm) : INGET;
    stang_vid_ = s.stang_vid;
    vila_till_ = s.vila_till;
    attid_s_ = s.attid_s;
    oppen_ms_ = vantar_ms_ = klam_ms_ = fri_sedan_ms_ = larm_ms = ms;
    // En avbruten rörelse återupptas aldrig. Står luckan mellan ändlägena blir det larm, oavsett vad
    // som är sparat. En öppning som inte hunnit börja hoppas över. En öppen lucka stängs när ättiden är slut.
    if (larm == INGET && !in.oppen && !in.stangd)
      larm = AVBRUTEN;
    // Gränsfall: stängningen hade börjat men luckan hann inte lämna givaren för öppen.
    if (larm == INGET && fas == SKA_STANGA && in.oppen && paborjad)
      larm = AVBRUTEN;
    if (larm != INGET || (fas == SKA_OPPNA && !in.oppen) || (fri_ && fas == OPPEN && !in.oppen))
      fas = VILANDE;
    if (larm != INGET)
      fri_paus_ = true;
    if (fas != OPPEN && fas != SKA_OPPNA)
      fri_ = false;
    if (fas == VILANDE)
      klam_antal_ = 0;
  }
  SparadLucka spara() const {
    // Räknas som påbörjad redan under förvarningen. Då är det sparat i flash innan motorn startar.
    bool paborjad = i_rorelse() || klam_antal_ > 0 || fast_antal_ > 0 || fortsatt_;
    return {stang_vid_, vila_till_, attid_s_,
            static_cast<uint8_t>(fas | klam_antal_ << 4 | (fri_ ? FRI : 0) | (fri_paus_ ? FRI_PAUS : 0) | (paborjad ? PABORJAD : 0)), larm};
  }

  uint32_t vila_kvar(uint32_t ms, uint32_t epoch, const Installning &c) const {
    if (har_kort_) {
      uint32_t gatt = (ms - vila_ms_) / 1000;
      return gatt >= c.vila_s ? 0 : c.vila_s - gatt;
    }
    if (epoch == 0 || vila_till_ <= epoch)
      return 0;
    return std::min(vila_till_ - epoch, c.vila_s);
  }

  // Startar en hel utfodring: öppna, vänta ättiden, stäng.
  bool mata(uint32_t attid_s, uint32_t ms, uint32_t epoch, const Installning &c) {
    if (larm != INGET || fas != VILANDE || i_rorelse())
      return false;
    attid_s_ = static_cast<uint16_t>(std::max<uint32_t>(attid_s, c.vila_s));
    // Preliminär sluttid. Den gäller bara om strömmen försvinner innan luckan är öppen.
    stang_vid_ = epoch ? epoch + maxtid_s + c.vila_s + attid_s_ : 0;
    fas = SKA_OPPNA;
    klam_antal_ = fast_antal_ = 0;
    vantar_ms_ = ms;
    meddelande.clear();
    return true;
  }

  // Kör luckan dit den ska vara enligt schemat, efter larm eller stopp. kvar_s = återstående ättid, 0 = stängd.
  // Returnerar false om luckan redan står rätt eller sköts av en pågående utfodring.
  bool aterstall(uint32_t kvar_s, uint32_t ms, uint32_t epoch, const Installning &c) {
    if (larm != INGET || fas != VILANDE || i_rorelse() || (kvar_s == 0 && in.stangd))
      return false;
    bool oppen = in.oppen;
    if (kvar_s == 0) {
      fas = SKA_STANGA;
      klam_antal_ = fast_antal_ = 0;
      vantar_ms_ = ms;
      meddelande.clear();
    } else {
      mata(kvar_s, ms, epoch, c);  // en öppen lucka stängs sedan när ättiden är slut
    }
    fri_ = false;
    utan_vila();
    return kvar_s == 0 || !oppen;
  }
  // Nästa rörelse väntar inte på vilan om luckan har stoppats på vägen.
  void utan_vila() { fortsatt_ = mitt_emellan_(); }

  // Fri tillgång: luckan öppnas och står öppen tills fri_slut. Returnerar true när den börjar.
  // Efter larm, stopp eller handkörd stängning är den pausad, så att en kvittering aldrig startar en rörelse.
  bool fri_start(uint32_t ms, const Installning &c) {
    if (larm != INGET || fri_paus_ || fri_)
      return false;
    if (fas == VILANDE) {
      if (i_rorelse())
        return false;
      fas = in.oppen ? OPPEN : SKA_OPPNA;
      klam_antal_ = fast_antal_ = 0;
    } else if (fas == SKA_STANGA) {
      if (i_rorelse() || !in.oppen || klam_antal_ > 0 || fast_antal_ > 0 || fortsatt_)
        return false;  // låt stängningen bli klar först
      fas = OPPEN;
    }
    fri_ = true;
    attid_s_ = static_cast<uint16_t>(c.vila_s);
    stang_vid_ = 0;
    oppen_ms_ = vantar_ms_ = ms;
    meddelande.clear();
    return true;
  }
  void fri_slut(uint32_t ms) {
    fri_ = false;
    if (fas == OPPEN) {
      fas = SKA_STANGA;
      vantar_ms_ = ms;
    } else if (fas == SKA_OPPNA && !i_rorelse() && in.stangd) {
      fas = VILANDE;
    }  // en öppning som pågår körs klart, sedan stängs luckan efter ställdonets vila
  }
  bool fri() const { return fri_; }
  bool ta_missad() {
    bool m = missad_;
    missad_ = false;
    return m;
  }
  bool fri_pausad() const { return fri_paus_; }
  void fri_aterstall() { fri_paus_ = false; }

  bool trog(const Installning &c) const {
    return !trog_text(c).empty();
  }
  // Median av de senaste tio hela körningarna, i sekunder. 0 = öppning, 1 = stängning.
  float median(int r) const { return median_(kor[r], kor[r].antal) / 10.0f; }
  // Sparad normaltid, annars medianen av de tio första körningarna.
  float normal(int r) const {
    float n = r ? normal_stang : normal_oppna;
    return n > 0 ? n : kor[r].normal / 10.0f;
  }
  // Tom text = inget att anmärka på.
  std::string trog_text(const Installning &c) const {
    std::string t;
    for (int r = 0; r < 2; r++) {
      const char *vad = r ? "stängningen" : "öppningen";
      float n = normal(r), m = median(r);
      if (n > 0 && m > n * (1 + c.trog_procent / 100))
        t += (t.empty() ? "" : ", ") + std::string(vad) + " går " + std::to_string(static_cast<int>(std::lround((m / n - 1) * 100))) + " % långsammare än normalt";
      else if (kor[r].plotslig)
        t += (t.empty() ? "" : ", ") + std::string("senaste ") + vad + " tog ovanligt lång tid, " + std::to_string((kor[r].plotslig + 5) / 10) + " s";
    }
    return t;
  }
  void klockan_flyttad(int32_t s) {
    if (stang_vid_)
      stang_vid_ += s;
    if (vila_till_)
      vila_till_ += s;
  }

  void manuell_oppna(uint32_t ms, uint32_t epoch, const Installning &c, bool nodstopp_ok) {
    if (larm == INGET && nodstopp_ok)
      fri_paus_ = false;
    if (backar()) {  // låt backningen fortsätta till helt öppen lucka
      backar_ = efter_klamning_ = false;
      fas = VILANDE;
      klam_antal_ = fast_antal_ = 0;
      return;
    }
    if (in.oppen || riktning() > 0)
      return;
    // Efter en klämning ska luckan gå att öppna direkt, utan kvittering och utan vila.
    if (!nodstopp_ok || (larm != INGET && larm != KLAMNING)) {
      meddelande = "Kvittera larmet först";
      return;
    }
    if (riktning() < 0)
      avsluta_(ms, epoch, c, true);
    bool direkt = avbruten_stangning_ || klam_antal_ > 0 || larm == KLAMNING;
    uint32_t kvar = direkt || mitt_emellan_() ? 0 : vila_kvar(ms, epoch, c);
    if (kvar) {
      vila_meddelande_(kvar);
      return;
    }
    fas = VILANDE;
    fri_ = false;
    klam_antal_ = fast_antal_ = 0;
    starta_(+1, ms, direkt ? 0 : c.forvarning_ms);
  }

  void manuell_stang(uint32_t ms, uint32_t epoch, const Installning &c, bool nodstopp_ok) {
    if (in.stangd || riktning() < 0 || klam_antal_ > 0)
      return;
    if (!nodstopp_ok || larm != INGET) {
      meddelande = "Kvittera larmet först";
      return;
    }
    if (riktning() > 0) {
      meddelande = "Luckan öppnas, tryck stopp först";
      return;
    }
    if (!in.list_fri) {
      meddelande = "Klämlisten är påverkad";
      return;
    }
    uint32_t kvar = efter_klamning_ || mitt_emellan_() ? 0 : vila_kvar(ms, epoch, c);
    if (kvar) {
      vila_meddelande_(kvar);
      return;
    }
    fas = SKA_STANGA;  // försöker igen efter klämning, precis som vid utfodring
    fri_ = false;
    fri_paus_ = true;
    vantar_ms_ = ms;
    starta_(-1, ms, c.forvarning_ms);
  }

  // Stoppar och avbryter pågående utfodring. Luckan blir stående där den är.
  void stopp(uint32_t ms, uint32_t epoch, const Installning &c) {
    if (i_rorelse())
      avsluta_(ms, epoch, c, true);
    fas = VILANDE;
    fri_ = false;
    fri_paus_ = true;
    klam_antal_ = fast_antal_ = 0;
    fortsatt_ = false;
    meddelande = "Stoppad";
  }

  void satt_larm(Larm l, uint32_t ms, uint32_t epoch, const Installning &c) {
    if (i_rorelse())
      avsluta_(ms, epoch, c, true);
    fas = VILANDE;
    fri_ = false;
    fri_paus_ = true;
    klam_antal_ = fast_antal_ = 0;
    fortsatt_ = false;
    if (larm == l)
      return;
    larm = l;
    larm_ms = ms;
    meddelande.clear();
  }

  void kvittera() {
    larm = INGET;
    meddelande.clear();
  }

  bool backar() const { return backar_ && i_rorelse(); }
  int klamningar() const { return klam_antal_; }
  // Luckan står still men kommer att röra sig av sig själv inom kort.
  bool vantar_pa_forsok() const { return (klam_antal_ > 0 || fast_antal_ > 0) && !i_rorelse(); }
  bool vantar_fastfrusen() const { return fast_antal_ > 0 && !i_rorelse(); }
  bool halvoppen() const { return !in.oppen && !in.stangd && !i_rorelse() && fas == VILANDE; }

  void tick(uint32_t ms, uint32_t epoch, const Installning &c, bool paus = false) {
    if (!in.list_fri)
      fri_sedan_ms_ = ms;
    // Öppen och stängd samtidigt är omöjligt: givare eller kabel är trasig.
    if (in.oppen && in.stangd) {
      if (!fel_) {
        fel_ = true;
        fel_ms_ = ms;
      } else if (ms - fel_ms_ >= 1000 && larm == INGET) {
        satt_larm(GIVARFEL, ms, epoch, c);
      }
    } else {
      fel_ = false;
    }
    vakta_stillastaende_(ms, epoch, c, paus);
    if (paus) {  // påfyllningsläge: stå still, men kom ihåg vad som pågick
      if (i_rorelse()) {
        bool mitt_i = rorelse_ == KOR && fas != VILANDE;
        avsluta_(ms, epoch, c, true);
        fortsatt_ |= mitt_i;
      }
      vantar_ms_ = ms;
      return;
    }
    kor_(ms, epoch, c);
    if (larm == INGET)
      utfodring_(ms, epoch, c);
  }

  // Givaren för det läge luckan borde stå i: +1 öppen, -1 stängd, 0 inget fel.
  int tappad_givare() const { return tappad_; }

 protected:
  static float median_(const Korhist &k, int n) {
    n = std::min<int>(n, Korhist::N);
    if (n <= 0)
      return 0;
    uint16_t x[Korhist::N];
    for (int i = 0; i < n; i++) {
      int j = i;
      for (; j > 0 && x[j - 1] > k.tid[i]; j--)
        x[j] = x[j - 1];
      x[j] = k.tid[i];
    }
    return n % 2 ? x[n / 2] : (x[n / 2 - 1] + x[n / 2]) / 2.0f;
  }
  void ny_tid_(float tid, const Installning &c) {
    (riktning_ > 0 ? tid_oppna : tid_stang) = tid;
    Korhist &k = kor[riktning_ > 0 ? 0 : 1];
    uint16_t t = static_cast<uint16_t>(std::lround(tid * 10));
    k.plotslig = k.antal >= 5 && t > median_(k, k.antal) * (1 + 2 * c.trog_procent / 100) ? t : 0;
    k.tid[k.plats] = t;
    k.plats = (k.plats + 1) % Korhist::N;
    if (k.antal < Korhist::N && ++k.antal == Korhist::N && k.normal == 0)
      k.normal = static_cast<uint16_t>(median_(k, k.antal));
  }
  static constexpr uint8_t PABORJAD = 0x80, FRI = 0x08, FRI_PAUS = 0x04;
  bool fri_ = false, fri_paus_ = false, missad_ = false;
  int vantat_ = 0, tappad_ = 0;      // ändläge luckan senast stod i, och givare som har tappats
  uint32_t lage_ms_ = 0, fel_hall_ms_ = 0;
  bool lamnat_ = false;

  // Står luckan still i ett känt ändläge ska givaren där vara på, och den andra av.
  void vakta_stillastaende_(uint32_t ms, uint32_t epoch, const Installning &c, bool paus) {
    if (i_rorelse() || paus || larm != INGET || (in.oppen && in.stangd)) {
      vantat_ = 0;
      lage_ms_ = ms;
      if (i_rorelse() && riktning_ > 0)
        tappad_ = 0;
      return;
    }
    int nu = in.oppen ? 1 : in.stangd ? -1 : 0;
    if (nu != 0 && (vantat_ == 0 || nu == vantat_)) {
      vantat_ = nu;
      lage_ms_ = ms;
      if (tappad_ == nu)
        tappad_ = 0;
      if (tappad_ != 0 && fas == VILANDE)  // stängningen efter en tappad givare är klar
        satt_larm(GIVARE_TAPPAD, ms, epoch, c);
    } else if (nu != 0) {  // hoppade till andra ändläget utan att motorn gått
      if (ms - lage_ms_ >= c.orimlig_ms)
        satt_larm(FEL_ORDNING, ms, epoch, c);
    } else if (vantat_ != 0 && ms - lage_ms_ >= c.tappad_ms) {
      tappad_ = vantat_;
      vantat_ = 0;
      // Under utfodring får luckan stängas först, annars blir den stående öppen.
      if (fas == VILANDE)
        satt_larm(GIVARE_TAPPAD, ms, epoch, c);
    }
  }
  float kortast_rimliga_(const Installning &c) const {
    float normal = riktning_ > 0 ? normal_oppna : normal_stang;
    return normal > 0 ? normal / 2 : c.kortast_s;
  }

  Rorelse rorelse_ = STILLA;
  int riktning_ = 0;
  uint32_t start_ms_ = 0, paus_ms_ = 0;
  uint32_t vila_ms_ = 0, vila_till_ = 0;
  uint32_t stang_vid_ = 0, oppen_ms_ = 0, vantar_ms_ = 0;
  uint32_t fordrojning_ms_ = 0, fel_ms_ = 0;
  uint32_t klam_ms_ = 0, fri_sedan_ms_ = 0;
  uint16_t attid_s_ = 0;
  uint8_t klam_antal_ = fast_antal_ = 0;
  bool efter_klamning_ = false, backar_ = false, fortsatt_ = false;
  uint8_t fast_antal_ = 0;
  uint32_t fast_ms_ = 0;
  bool har_kort_ = false, avbruten_stangning_ = false, fel_ = false, fran_andlage_ = false;

  // Avbruten på vägen: går att köra för hand direkt, så att luckan inte blir stående halvöppen. Vid ändlägena gäller vilan.
  bool mitt_emellan_() const { return !in.oppen && !in.stangd; }
  void vila_meddelande_(uint32_t s) { meddelande = "Ställdonet vilar, " + std::to_string((s + 59) / 60) + " min kvar"; }

  void starta_(int riktning, uint32_t ms, uint32_t forvarning) {
    rorelse_ = FORVARNAR;
    backar_ = false;
    riktning_ = riktning;
    start_ms_ = ms;
    fordrojning_ms_ = forvarning;
    meddelande.clear();
  }

  void avsluta_(uint32_t ms, uint32_t epoch, const Installning &c, bool avbruten) {
    if (rorelse_ == KOR) {
      har_kort_ = true;
      vila_ms_ = paus_ms_ = ms;
      vila_till_ = epoch ? epoch + c.vila_s : 0;
      avbruten_stangning_ = avbruten && riktning_ < 0;
    }
    rorelse_ = STILLA;
  }

  // Fastfrusen eller blockerad. Ett nytt försök efter en minut, sedan larm. Handkörd öppning larmar direkt.
  void sitter_fast_(uint32_t ms, uint32_t epoch, const Installning &c) {
    avsluta_(ms, epoch, c, true);
    vila_ms_ = ms - c.vila_s * 1000;  // ställdonet har knappt rört sig, ingen vila behövs
    vila_till_ = 0;
    if (fas == VILANDE || fast_antal_ > 0) {
      satt_larm(SITTER_FAST, ms, epoch, c);
      return;
    }
    fast_antal_++;
    fast_ms_ = ms;
  }

  // Luckan stannar och backar varje gång så att det som sitter fast kommer loss.
  // Första gången: nytt försök när listen är fri. Andra: vänta också en minut. Tredje: larm.
  void klamd_(uint32_t ms, uint32_t epoch, const Installning &c) {
    avsluta_(ms, epoch, c, true);
    efter_klamning_ = true;
    klamda++;
    if (klam_antal_ + 1 >= c.klam_max) {
      satt_larm(KLAMNING, ms, epoch, c);
      backa_(ms);
      return;
    }
    klam_antal_++;
    klam_ms_ = vantar_ms_ = ms;
    fas = SKA_STANGA;
    backa_(ms);
  }
  // Vändpausen i kor_ gör att motorn hinner stanna före backningen.
  void backa_(uint32_t ms) {
    if (in.oppen)
      return;
    starta_(+1, ms, 0);
    backar_ = true;
  }

  void kor_(uint32_t ms, uint32_t epoch, const Installning &c) {
    if (rorelse_ == FORVARNAR) {
      if (riktning_ < 0 && !in.list_fri) {  // något är i vägen redan innan motorn startat
        rorelse_ = STILLA;
        meddelande = "Klämlisten är påverkad";
        return;
      }
      if (ms - start_ms_ < fordrojning_ms_ || (har_kort_ && ms - paus_ms_ < c.vandpaus_ms))
        return;
      rorelse_ = KOR;
      fortsatt_ = false;
      if (!backar_)
        efter_klamning_ = false;
      start_ms_ = ms;
      fran_andlage_ = riktning_ > 0 ? in.stangd : in.oppen;
      lamnat_ = !fran_andlage_;
      fel_hall_ms_ = ms;
    }
    if (rorelse_ != KOR)
      return;
    float tid = (ms - start_ms_) / 1000.0f;
    // Givaren vid startläget får inte komma tillbaka när luckan väl har lämnat den.
    bool startgivare = riktning_ > 0 ? in.stangd : in.oppen;
    if (!startgivare) {
      lamnat_ = true;
      fel_hall_ms_ = ms;
    } else if (lamnat_ && ms - fel_hall_ms_ >= c.orimlig_ms) {
      satt_larm(FEL_ORDNING, ms, epoch, c);
      return;
    }
    if (riktning_ > 0 ? in.oppen : in.stangd) {
      if (fran_andlage_ && !backar_ && tid < kortast_rimliga_(c)) {  // andra ändläget kom för tidigt
        satt_larm(FEL_ORDNING, ms, epoch, c);
        return;
      }
      if (fran_andlage_ && !backar_)
        ny_tid_(tid, c);
      if (!backar_)
        (riktning_ > 0 ? oppningar : stangningar)++;
      fast_antal_ = 0;
      avsluta_(ms, epoch, c, false);
    } else if (!lamnat_ && !backar_) {
      if (riktning_ < 0 && !in.list_fri)
        klamd_(ms, epoch, c);
      else if (tid >= c.fast_s)
        sitter_fast_(ms, epoch, c);
    } else if (backar_ && ms - start_ms_ >= c.backa_ms) {
      avsluta_(ms, epoch, c, false);
    } else if (riktning_ < 0 && !in.list_fri) {
      klamd_(ms, epoch, c);
    } else if (tid >= maxtid_s) {
      satt_larm(riktning_ > 0 ? MAXTID_OPPNA : MAXTID_STANG, ms, epoch, c);
    }
  }

  void utfodring_(uint32_t ms, uint32_t epoch, const Installning &c) {
    if (i_rorelse() || (fast_antal_ > 0 && ms - fast_ms_ < c.fastpaus_ms))
      return;
    switch (fas) {
      case SKA_OPPNA:
        if (in.oppen) {
          fas = OPPEN;
          oppen_ms_ = ms;
          stang_vid_ = epoch ? epoch + attid_s_ : 0;
        } else if (!fri_ && epoch && stang_vid_ && epoch >= stang_vid_) {  // långt strömavbrott eller lång påfyllning
          missad_ = in.stangd;
          fas = SKA_STANGA;
          vantar_ms_ = ms;
        } else if (fortsatt_ || vila_kvar(ms, epoch, c) == 0) {
          starta_(+1, ms, c.forvarning_ms);
        }
        break;
      case OPPEN:
        if (fri_)
          break;
        // Millisekundräknaren är reserv om klockan saknas.
        if ((epoch && stang_vid_ && epoch >= stang_vid_) || (ms - oppen_ms_) / 1000 >= attid_s_) {
          fas = SKA_STANGA;
          vantar_ms_ = ms;
        }
        break;
      case SKA_STANGA:
        if (in.stangd) {
          fas = VILANDE;
          klam_antal_ = fast_antal_ = 0;
          meddelande.clear();
        } else if (klam_antal_ == 0 && !fortsatt_ && vila_kvar(ms, epoch, c) != 0) {
          // Ett nytt försök fortsätter samma stängning och behöver därför ingen vila.
          vantar_ms_ = ms;
        } else if (in.list_fri) {
          vantar_ms_ = ms;
          meddelande.clear();
          if (klam_antal_ == 0 || (ms - fri_sedan_ms_ >= c.fri_ms && (klam_antal_ < 2 || ms - klam_ms_ >= c.klampaus_ms)))
            starta_(-1, ms, c.forvarning_ms);
        } else {
          meddelande = "Väntar på att klämlisten blir fri";
          if ((ms - vantar_ms_) / 1000 >= c.klamvantan_s)
            satt_larm(KLAMNING, ms, epoch, c);
        }
        break;
      default:
        break;
    }
  }
};

// Tolkar "07:00, 12:00, 17" till minuter efter midnatt. Returnerar false om något inte är en giltig tid.
inline bool tolka_tider(const std::string &text, std::vector<uint16_t> &ut) {
  ut.clear();
  std::string del;
  for (size_t i = 0; i <= text.size(); i++) {
    char t = i < text.size() ? text[i] : ',';
    if (t != ',' && t != ';' && t != ' ') {
      del += t;
      continue;
    }
    if (del.empty())
      continue;
    int tal[2] = {0, 0}, siffror[2] = {0, 0}, n = 0;
    for (char d : del) {
      if ((d == ':' || d == '.') && n == 0 && siffror[0] > 0) {
        n = 1;
      } else if (d >= '0' && d <= '9' && siffror[n] < 2) {
        tal[n] = tal[n] * 10 + (d - '0');
        siffror[n]++;
      } else {
        return false;
      }
    }
    if (tal[0] > 23 || tal[1] > 59 || (n == 1 && siffror[1] != 2))
      return false;
    ut.push_back(tal[0] * 60 + tal[1]);
    del.clear();
  }
  std::sort(ut.begin(), ut.end());
  ut.erase(std::unique(ut.begin(), ut.end()), ut.end());
  return true;
}

struct Schema {
  std::string text;
  std::vector<uint16_t> tider;
  uint32_t attid_min = 20;
  bool fri = false;  // luckorna står öppna dygnet runt, tiderna används inte
  std::string fel;
  bool anvands() const { return fri || (fel.empty() && !tider.empty()); }
};

class Styrning {
 public:
  Installning c;
  Lucka lucka[2];
  bool deltar[2] = {true, true};
  bool schema_pa = false;
  bool fri_alla = false;  // fri tillgång oavsett temperatur och schema
  bool nodstopp_ok = false;
  bool utgangar_ok = true;  // utgångskretsen svarar och har det läge som är begärt
  bool startad = false;
  Historik h = {};
  float reservtemperatur = 0;
  float skap_max = 30, skap_min = -20;  // varning utanför detta, med två graders marginal innan den försvinner
  std::map<int, Schema> scheman;

  void satt_tider(int niva, const std::string &text) {
    scheman[niva].text = text;
    kontrollera_(scheman[niva]);
  }
  void satt_attid(int niva, float minuter) {
    if (std::isnan(minuter))
      return;
    scheman[niva].attid_min = static_cast<uint32_t>(minuter);
    kontrollera_(scheman[niva]);
  }

  void satt_fri(int niva, bool pa) { scheman[niva].fri = pa; }

  void satt_temperatur(float t, uint32_t ms) {
    if (std::isnan(t) || t < -55 || t > 60 || t == 85.0f)
      return;
    // Ett enstaka värde som hoppar mer än 15 grader räknas inte. Kommer det tre gånger i rad är det sant.
    if (!std::isnan(temp_) && ms - temp_ms_ < 15 * 60 * 1000UL && std::fabs(t - temp_) > 15 && ++temp_hopp_ < 3)
      return;
    temp_hopp_ = 0;
    if (std::isnan(temp_) || ms - temp_ms_ > 6 * 3600 * 1000UL)
      temp_antal_ = temp_plats_ = 0;  // för gammalt för att räknas in i medelvärdet
    if (temp_antal_ == 0 || ms - prov_ms_ >= 55000) {
      prov_[temp_plats_] = t;
      temp_plats_ = (temp_plats_ + 1) % PROV;
      temp_antal_ = std::min(temp_antal_ + 1, PROV);
      prov_ms_ = ms;
    }
    temp_ = t;
    temp_ms_ = ms;
  }
  // Medelvärde av de senaste tre timmarna, ett prov i minuten.
  float medeltemperatur() const {
    if (temp_antal_ == 0)
      return NAN;
    float summa = 0;
    for (int i = 0; i < temp_antal_; i++)
      summa += prov_[i];
    return summa / temp_antal_;
  }
  // Givaren inne i skåpet. Övervakar skåpet och är reserv när givaren ute är borta.
  void satt_skapstemperatur(float t, uint32_t ms) {
    if (std::isnan(t) || t < -55 || t > 125 || t == 85.0f)
      return;
    skap_ = t;
    skap_ms_ = ms;
  }
  bool skap_fel(uint32_t ms) const { return std::isnan(skap_) || ms - skap_ms_ > 15 * 60 * 1000UL; }
  float skapstemperatur(uint32_t ms) const { return skap_fel(ms) ? NAN : skap_; }
  bool temp_fel(uint32_t ms) const { return std::isnan(temp_) || ms - temp_ms_ > 15 * 60 * 1000UL; }
  // Vid bortfall gäller senast beräknade tretimmarsmedel i sex timmar, därefter skåpets temperatur
  // och sist reservtemperaturen.
  float styrtemperatur(uint32_t ms) const {
    if (!std::isnan(temp_) && ms - temp_ms_ <= 6 * 3600 * 1000UL)
      return medeltemperatur();
    return skap_fel(ms) ? reservtemperatur : skap_;
  }
  // Varifrån temperaturen för schemat kommer just nu.
  const char *temperaturkalla(uint32_t ms) const {
    if (!std::isnan(temp_) && ms - temp_ms_ <= 6 * 3600 * 1000UL)
      return temp_fel(ms) ? "Senaste medeltemperatur ute" : "Givaren ute";
    return skap_fel(ms) ? "Reservtemperatur" : "Givaren i skåpet";
  }

  // Det ifyllda schema som ligger närmast temperaturen. Mitt emellan vinner det kallare.
  // Ett byte kräver att det nya är minst en grad närmare, så att valet inte fladdrar.
  const Schema *valj(uint32_t ms) {
    float t = styrtemperatur(ms);
    const Schema *bast = nullptr;
    int niva = 0;
    for (auto &p : scheman) {
      if (!p.second.anvands())
        continue;
      if (!bast || std::fabs(p.first - t) < std::fabs(niva - t)) {
        bast = &p.second;
        niva = p.first;
      }
    }
    if (bast && har_vald_ && vald_ != niva) {
      auto nu = scheman.find(vald_);
      if (nu != scheman.end() && nu->second.anvands() &&
          std::fabs(vald_ - t) - std::fabs(niva - t) < 1.0f)
        return &nu->second;
    }
    har_vald_ = bast != nullptr;
    vald_ = niva;
    return bast;
  }
  int vald_niva() const { return vald_; }

  void ladda(const Sparat &s, uint32_t ms) {
    for (int i = 0; i < 2; i++)
      lucka[i].ladda(s.lucka[i], ms);
    for (int i = 0; i < 2; i++) {
      lucka[i].oppningar = s.oppningar[i];
      lucka[i].stangningar = s.stangningar[i];
    }
    senaste_start = s.senaste_start;
    senast_foder = s.senast_foder;
    oppet_ms_ = static_cast<uint64_t>(s.oppet_min) * 120000;
    pafylld = s.pafylld;
    start_ms_ = ha_ms_ = ms_ = service_start_ms_ = ms;
    startad = true;
  }
  // Anropas direkt efter ladda.
  void ladda_historik(const Historik &s, Orsak orsak) {
    h = s;
    if (h.plats >= Historik::N)
      h = Historik{};
    for (int i = 0; i < 2; i++) {
      lucka[i].klamda = h.klamningar[i];
      for (int r = 0; r < 2; r++) {
        if (h.kor[i][r].antal > Korhist::N || h.kor[i][r].plats >= Korhist::N)
          h.kor[i][r] = Korhist{};
        lucka[i].kor[r] = h.kor[i][r];
      }
    }
    omstartsorsak = orsak;
    h.omstarter++;
    if (ovantad_omstart())
      h.ovantade++;
    for (auto &x : h.logg)  // från en tidigare start utan klocka, går inte att räkna om
      if (x.tid < TID_OKAND)
        x.tid = 0;
    logga(L_OMSTART, 0, orsak);
    visa_omstart_ = ovantad_omstart();
    if (rtc_tappat)  // Home Assistant hann före
      logga(L_RTC_TAPPAT);
    fore_fran_nu_();
  }
  bool ovantad_omstart() const { return omstartsorsak == O_WATCHDOG || omstartsorsak == O_KRASCH || omstartsorsak == O_UNDERSPANNING; }
  static const char *orsakstext(int o) {
    static const char *const T[] = {"Okänd", "Strömmen slogs på eller RESET-knappen", "Uppdatering eller omstart från programmet", "Watchdog, styrkortet hade hängt sig",
                                    "Programfel", "För låg spänning", "Omstart via USB"};
    return T[o <= O_USB ? o : 0];
  }
  // Vid strömavbrott försvinner nödstoppsslingans 12 V innan styrkortet slocknar. Därför sparas
  // inget förrän nödstoppet varat i fem sekunder, annars skulle varje strömavbrott bli ett larm.
  bool spara(Sparat &s, uint32_t ms) const {
    if (!startad)
      return false;
    for (auto &l : lucka)
      if (l.larm == NODSTOPP && ms - l.larm_ms < 5000)
        return false;
    for (int i = 0; i < 2; i++)
    {
      s.lucka[i] = lucka[i].spara();
      s.oppningar[i] = lucka[i].oppningar;
      s.stangningar[i] = lucka[i].stangningar;
    }
    s.senaste_start = senaste_start;
    s.senast_foder = senast_foder;
    s.oppet_min = static_cast<uint32_t>(oppet_ms_ / 1200000) * 10;
    s.pafylld = pafylld;
    return true;
  }

  // minut = minuter efter midnatt, eller -1 om klockan inte är ställd.
  void tick(uint32_t ms, uint32_t epoch, int minut) {
    if (!startad)
      return;
    skot_klockan_(ms, epoch, minut);
    if (!nodstopp_ok || !utgangar_ok) {
      for (auto &l : lucka)
        l.satt_larm(!nodstopp_ok ? NODSTOPP : UTGANGSFEL, ms, epoch, c);
    }
    if (service && !service_forra_)
      service_start_ms_ = ms;
    if (!service && service_forra_ && ms - service_start_ms_ >= c.pafyllning_ms)
      fylld(epoch);
    service_forra_ = service;
    if (service) {
      service_ms_ = ms;
      service_nyss_ = true;
    } else if (service_nyss_ && ms - service_ms_ >= c.service_efter_ms) {
      service_nyss_ = false;
    }
    for (auto &l : lucka)
      l.tick(ms, epoch, c, paus());
    if (ha_ansluten)
      ha_ms_ = ms;
    minut_ = minut;
    if (testlage && ms - testlage_start_ >= c.testlage_ms)
      satt_testlage(false);
    observera_(ms, epoch);
    livstecken = (ms - start_ms_) / 60000;
    rakna_oppet_(std::min<uint32_t>(ms - ms_, 1000), epoch);
    ms_ = ms;

    const Schema *s = valj(ms);
    skot_fri_(s, ms, minut);
    kolla_uteblivna_(s, ms, epoch, minut);
    if (minut < 0 || minut == senaste_minut_)
      return;
    bool forsta = senaste_minut_ < 0;
    // Minuter som klockan hoppar över tas igen, till exempel 02-03 när sommartiden börjar.
    int steg = forsta ? 1 : (minut - senaste_minut_ + 1440) % 1440;
    if (steg > 65)
      steg = 1;
    senaste_minut_ = minut;
    if (forsta || !schema_pa || testlage || fri_alla || !s || s->fri)
      return;
    int tid = -1;
    for (int i = steg - 1; i >= 0 && tid < 0; i--)
      if (std::binary_search(s->tider.begin(), s->tider.end(), (minut - i + 1440) % 1440))
        tid = (minut - i + 1440) % 1440;
    if (tid < 0)
      return;
    // Skyddar mot dubbel utfodring när temperaturen byter schema mitt på dagen, när klockan går bakåt
    // och när timmen 02-03 kommer två gånger.
    uint32_t sedan = epoch >= senaste_start ? epoch - senaste_start : senaste_start - epoch;
    if (senaste_start && sedan < c.mellanrum_min * 60 - 60) {
      logga(L_FOR_NARA, 0, tid);
      return;
    }
    if (lucka[0].fri() || lucka[1].fri())  // står redan öppna och väntar på att stänga
      return;
    mata(ms, epoch, s->attid_min);
    for (int i = 0; i < 2; i++)  // larm eller en lucka som inte är klar: den får ingen utfodring nu
      if (deltar[i] && lucka[i].fas != SKA_OPPNA && !lucka[i].in.oppen)
        uteblir_(i, tid);
  }
  // Utfodringar som inte blev av, per lucka. Försvinner när luckan öppnas eller någon kvitterar.
  std::string uteblivna() const {
    std::string r;
    if (uteblev_[0] >= 0 && uteblev_[0] == uteblev_[1])
      return "kl. " + klockslag(uteblev_[0]);
    for (int i = 0; i < 2; i++)
      if (uteblev_[i] >= 0)
        r += (r.empty() ? "kl. " : ", kl. ") + klockslag(uteblev_[i]) + " för lucka " + std::to_string(i + 1);
    return r;
  }
  // Öppettid sedan påfyllningen, som medelvärde av luckorna.
  float oppet_h() const { return oppet_ms_ / 7200000.0f; }
  bool dags_att_fylla() const { return pafyll_grans_h > 0 && oppet_h() >= pafyll_grans_h; }
  void fylld(uint32_t epoch) {
    oppet_ms_ = 0;
    pafylld = epoch;
    logga(L_PAFYLLT);
  }

  void mata(uint32_t ms, uint32_t epoch, uint32_t attid_min) {
    bool nagon = false;
    for (int i = 0; i < 2; i++)
      if (deltar[i] && nodstopp_ok && lucka[i].mata(attid_min * 60, ms, epoch, c))
        nagon = true;
    if (nagon) {
      senaste_start = epoch;
      senaste_start_minut_ = minut_;
    }
    if (nagon) {
      raknad_ = false;
      logga(L_UTFODRING);
    } else {
      handelse = "Utfodring kunde inte starta";
    }
  }
  // Påfyllningsläget, och en stund efter det så att man hinner undan.
  bool paus() const { return service || service_nyss_; }
  void oppna(int i, uint32_t ms, uint32_t epoch) {
    if (startad && !hindrad_(i)) {
      bool gick = lucka[i].i_rorelse();
      lucka[i].manuell_oppna(ms, epoch, c, nodstopp_ok);
      if (!gick && lucka[i].i_rorelse())
        logga(L_HAND_OPPNA, i + 1);
    }
  }
  void stang(int i, uint32_t ms, uint32_t epoch) {
    if (startad && !hindrad_(i)) {
      bool gick = lucka[i].i_rorelse();
      lucka[i].manuell_stang(ms, epoch, c, nodstopp_ok);
      if (!gick && lucka[i].i_rorelse())
        logga(L_HAND_STANG, i + 1);
    }
  }
  void mata_nu(uint32_t ms, uint32_t epoch) {
    if (!startad || paus()) {
      handelse = "Påfyllningsläge, utfodring startar inte";
      return;
    }
    const Schema *s = valj(ms);
    if (fri_galler_(s)) {
      bool larmar = false;
      for (int i = 0; i < 2; i++) {
        larmar |= deltar[i] && lucka[i].larm != INGET;
        if (deltar[i] && nodstopp_ok && lucka[i].larm == INGET)
          lucka[i].fri_aterstall();  // öppnas av skot_fri_ vid nästa varv
      }
      handelse = larmar || !nodstopp_ok ? "Kvittera larmet först" : "Fri tillgång";
      return;
    }
    mata(ms, epoch, s ? s->attid_min : 20);
  }

  // Kör luckorna till det läge schemat säger att de ska ha nu. Används efter larm och stopp, när någon har
  // kontrollerat att vägen är fri. Larmet måste vara kvitterat, så att en kvittering aldrig startar något.
  void aterstall(uint32_t ms, uint32_t epoch) {
    if (!startad || paus()) {
      handelse = "Återställ funktion: stäng av påfyllningsläget och vänta 30 sekunder";
      return;
    }
    if (larm() || !nodstopp_ok || !utgangar_ok) {
      handelse = "Återställ funktion: kvittera larmet först";
      return;
    }
    if (!fri_alla && (minut_ < 0 || epoch == 0 || (std::isnan(temp_) && ms - start_ms_ < 180000))) {
      handelse = minut_ < 0 || epoch == 0 ? "Återställ funktion: klockan är inte ställd" : "Återställ funktion: väntar på temperaturen, försök igen om några minuter";
      return;
    }
    const Schema *s = valj(ms);
    bool nagon = false, ny = false;
    if (fri_galler_(s)) {
      for (int i = 0; i < 2; i++) {
        if (!deltar[i] || lucka[i].in.oppen || lucka[i].i_rorelse())
          continue;
        lucka[i].fri_aterstall();  // öppnas av skot_fri_ vid nästa varv
        lucka[i].utan_vila();
        logga(L_ATERSTALL, i + 1, 1);
        nagon = true;
      }
    } else {
      // Återstående ättid, från klockslaget eller från den senaste utfodringen. Är det under fem minuter kvar stängs luckan.
      uint32_t kvar = 0;
      if (s && schema_pa)
        for (int t : s->tider)
          kvar = std::max<int>(kvar, s->attid_min - (minut_ - t + 1440) % 1440);
      const uint32_t attid = s ? s->attid_min : 20, sedan = epoch >= senaste_start ? (epoch - senaste_start) / 60 : UINT32_MAX;
      ny = kvar >= 5 && sedan >= attid;  // utfodringen hann aldrig börja
      if (senaste_start && sedan < attid)
        kvar = std::max(kvar, attid - sedan);
      if (kvar < 5)
        kvar = 0;
      for (int i = 0; i < 2; i++)
        if (deltar[i] && lucka[i].aterstall(kvar * 60, ms, epoch, c)) {
          logga(L_ATERSTALL, i + 1, kvar > 0);
          nagon = true;
        }
    }
    if (nagon && ny) {
      senaste_start = epoch;
      senaste_start_minut_ = minut_;
      raknad_ = false;
    }
    if (!nagon)
      handelse = "Återställ funktion: luckorna står redan rätt";
  }

  bool kvittera() {
    if (!nodstopp_ok || !utgangar_ok)
      return false;
    if (larm() || !uteblivna().empty() || visa_omstart_ || visa_rtc_)
      logga(L_KVITTERAD);
    visa_omstart_ = visa_rtc_ = false;
    for (auto &l : lucka)
      l.kvittera();
    uteblev_[0] = uteblev_[1] = -1;
    return true;
  }
  // Testläget: schemat och fri tillgång står still, och varje lampa och summern kan provas för sig.
  // Luckorna går att köra för hand med samma skydd som vanligt. Stängs av efter två timmar och vid omstart.
  void satt_testlage(bool pa) {
    if (pa == testlage)
      return;
    testlage = pa;
    test_utgang_ = -1;
    testlage_start_ = ms_;
    logga(pa ? L_TESTLAGE : L_TESTLAGE_AV);
  }
  // 0 röd, 1 gul, 2 grön, 3 summer, 4 alla lampor. Lyser i fem sekunder. Gör inget utanför testläget.
  bool testa_utgang(int u) {
    if (!testlage || u < 0 || u > 4)
      return false;
    test_utgang_ = u;
    test_start_ = ms_;
    logga(L_TEST_UTGANG, 0, u);
    return true;
  }
  // Knappen på skåpet i testläget: bara en rad i loggen.
  void knapp_test() { logga(L_KNAPP_TEST); }
  bool testlage = false;

  void stoppa_allt(uint32_t ms, uint32_t epoch) {
    logga(L_STOPPAD);
    for (auto &l : lucka)
      l.stopp(ms, epoch, c);
  }

  bool larm() const { return lucka[0].larm != INGET || lucka[1].larm != INGET; }
  bool i_rorelse() const { return lucka[0].i_rorelse() || lucka[1].i_rorelse(); }
  bool halvoppen_eller_manuell() const {
    for (auto &l : lucka)
      if (l.halvoppen() || (l.in.oppen && l.fas == VILANDE))
        return true;
    return false;
  }

  // Degraderad drift: automaten fungerar men något saknas. Tom text = inget fel.
  std::string varning() const {
    if (!startad || ms_ - start_ms_ < 120000)
      return "";
    std::string r;
    auto lagg_till = [&](const char *t) { r += (r.empty() ? "" : ", ") + std::string(t); };
    if (temp_fel(ms_)) lagg_till("temperaturgivaren svarar inte");
    if (skap_fel(ms_)) lagg_till("givaren i skåpet svarar inte");
    if (skap_varm_ || skap_kall_) {
      char t[48];
      snprintf(t, sizeof(t), "skåpet är %s, %.0f °C", skap_varm_ ? "varmt" : "kallt", skap_);
      lagg_till(t);
    }
    if (ms_ - ha_ms_ > 5 * 60000) lagg_till("Home Assistant är borta");
    if (minut_ < 0) lagg_till("klockan är inte ställd");
    if (visa_omstart_) {
      std::string t = orsakstext(omstartsorsak);
      t[0] += 'a' - 'A';
      lagg_till(("styrkortet startade om oväntat (" + t + ")").c_str());
    }
    if (visa_rtc_) lagg_till("klockkretsen hade tappat tiden, kontrollera batteriet på kortet");
    if (testlage) lagg_till("testläget är på, schemat står still");
    if (schema_pa && !fri_alla && !schema_finns_) lagg_till("inget giltigt schema finns");
    if (!uteblivna().empty()) lagg_till(("utfodringen uteblev " + uteblivna()).c_str());
    for (int i = 0; i < 2; i++)
      if (fri_nu_ && deltar[i] && lucka[i].fri_pausad() && lucka[i].larm == INGET && !lucka[i].i_rorelse())
        lagg_till(("fri tillgång är pausad för lucka " + std::to_string(i + 1) + ", tryck Mata nu").c_str());
    for (int i = 0; i < 2; i++)
      if (lucka[i].tappad_givare() != 0)
        lagg_till((givare_(i, lucka[i].tappad_givare()) + " har tappat signalen").c_str());
    return r;
  }

  bool natt() const {
    if (!nattdampning || minut_ < 0)
      return false;
    return nattetid_(minut_);
  }

  enum Lampa : uint8_t { AV = 0, FAST, BLINK };
  struct Ljus {
    Lampa gron = AV, gul = AV, rod = AV;
    const char *lage = "Startar";
  };
  Ljus ljus() const {
    Ljus u;
    if (!startad)
      return u;
    bool ror = i_rorelse() || lucka[0].vantar_pa_forsok() || lucka[1].vantar_pa_forsok();
    if (testlage && !larm()) {
      // Bara den lampa som provas lyser. Gult blinkar ändå när en lucka rör sig.
      u.gul = ror ? BLINK : AV;
      if (test_aktiv_(ms_)) {
        if (test_utgang_ == 0 || test_utgang_ == 4) u.rod = FAST;
        if (test_utgang_ == 1 || test_utgang_ == 4) u.gul = FAST;
        if (test_utgang_ == 2 || test_utgang_ == 4) u.gron = FAST;
      }
      u.lage = "Testläge";
      return u;
    }
    if (larm()) {
      bool bara_givare = true;
      for (auto &l : lucka)
        bara_givare &= l.larm == INGET || l.larm == GIVARFEL || l.larm == GIVARE_TAPPAD || l.larm == FEL_ORDNING;
      u.rod = bara_givare ? BLINK : FAST;
      u.gul = ror ? BLINK : AV;  // den andra luckan kan fortfarande röra sig
      u.lage = bara_givare ? "Sensorfel" : "Larm";
    } else if (paus()) {
      u.gul = FAST;
      u.lage = service ? "Påfyllningsläge" : "Påfyllning klar, startar strax";
    } else if (ror) {
      u.gul = BLINK;
      u.lage = "Lucka i rörelse";
    } else if ((!schema_pa && !fri_alla) || halvoppen_eller_manuell()) {
      u.gul = FAST;
      u.lage = schema_pa || fri_alla ? "Manuellt läge" : "Schemat är avstängt";
    } else {
      bool oppen = lucka[0].in.oppen || lucka[1].in.oppen || lucka[0].fas == OPPEN || lucka[1].fas == OPPEN;
      bool varnar = !varning().empty();
      bool fri = lucka[0].fri() || lucka[1].fri();
      u.gul = varnar ? BLINK : AV;
      u.gron = oppen && !fri ? BLINK : (natt() && !varnar) ? AV : FAST;
      u.lage = fri ? "Fri tillgång" : oppen ? "Utfodring pågår" : varnar ? "Varning" : "Redo";
    }
    return u;
  }
  // Hela automatens tillstånd i ett ord. Varning = något behöver ses över, även sådant som någon själv har valt.
  // När kortet är borta visar Home Assistant i stället att sensorn är otillgänglig.
  const char *systemstatus() const {
    if (!startad)
      return "Startar";
    if (larm())
      return "Larm";
    bool v = !varning().empty() || service || testlage || (!schema_pa && !fri_alla) || dags_att_fylla() || schemafel() != "OK";
    for (int i = 0; i < 2; i++)
      v |= !lucka[i].in.list_fri || lucka[i].trog(c) || (lucka[i].halvoppen() && ms_ - hel_ms_[i] >= 60000);
    return v ? "Varning" : "OK";
  }
  static bool lyser(Lampa l, uint32_t ms) { return l == FAST || (l == BLINK && ms / 500 % 2 == 0); }

  // Larm: ett kort pip var tionde sekund i två minuter. Förvarning: ett pip, tyst på natten.
  bool summer(uint32_t ms) {
    if (testlage && test_aktiv_(ms) && test_utgang_ == 3)
      return ms - test_start_ < 1000;
    for (auto &l : lucka)
      if (l.larm != INGET && ms - l.larm_ms < 120000 && (ms - l.larm_ms) % 10000 < 300)
        return true;
    bool ror = i_rorelse();
    if (ror && !rorde_)
      pip_ms_ = ms;
    rorde_ = ror;
    return ror && ms - pip_ms_ < 500 && !natt();
  }

  static std::string givare_(int i, int lage) {
    return std::string("givaren för ") + (lage > 0 ? "öppen" : "stängd") + " (DI" + std::to_string(i * 2 + (lage > 0 ? 1 : 2)) + ")";
  }
  std::string status(int i) const {
    const Lucka &l = lucka[i];
    if (l.backar())
      return l.larm == KLAMNING ? "Larm: något är i vägen, backar" : "Backar efter klämning";
    switch (l.larm) {
      case NODSTOPP: return nodstopp_ok ? "Nödstopp återställt, kvittera" : "Nödstopp intryckt";
      case KLAMNING:
        if (l.i_rorelse()) return "Öppnas efter klämning";
        return "Larm: något är i vägen för luckan";
      case MAXTID_OPPNA: return "Larm: öppnades inte i tid, " + givare_(i, 1) + " slog inte till";
      case MAXTID_STANG: return "Larm: stängdes inte i tid, " + givare_(i, -1) + " slog inte till";
      case AVBRUTEN: return "Larm: rörelsen avbröts av strömavbrott eller omstart";
      case SITTER_FAST: return "Larm: luckan sitter fast, eller så har givaren vid startläget hängt sig";
      case GIVARFEL: return "Larm: " + givare_(i, 1) + " och " + givare_(i, -1) + " är på samtidigt";
      case GIVARE_TAPPAD:
        return l.tappad_givare() ? "Larm: " + givare_(i, l.tappad_givare()) + " har tappat signalen" : "Larm: en givare har tappat signalen";
      case UTGANGSFEL: return utgangar_ok ? "Utgångarna svarar igen, kvittera" : "Larm: styrkortets utgångar svarar inte, använd nödstoppet";
      case FEL_ORDNING: return "Larm: givarna slog till i fel ordning";
      default: break;
    }
    if (l.ut_oppna()) return "Öppnas";
    if (l.ut_stang()) return "Stängs";
    if (l.i_rorelse()) return l.riktning() > 0 ? "Ska öppnas" : "Ska stängas";
    if (paus() && !l.in.stangd) return "Pausad för påfyllning";
    if (l.vantar_fastfrusen()) return "Sitter fast, försöker igen om en stund";
    if (l.vantar_pa_forsok())
      return "Klämning " + std::to_string(l.klamningar()) + " av " + std::to_string(c.klam_max) +
             (l.in.list_fri ? ", försöker strax igen" : ", väntar på fri väg");
    if (!l.meddelande.empty()) return l.meddelande;
    if (l.fas == SKA_OPPNA) return "Väntar på vila före öppning";
    if (l.fas == SKA_STANGA) return "Väntar på vila före stängning";
    if (l.in.oppen && l.fri()) return fri_vantar_ ? "Öppen, stängs när natten är slut" : "Öppen, fri tillgång";
    if (l.in.oppen) return l.fas == OPPEN ? "Öppen, utfodring pågår" : "Öppen";
    if (l.in.stangd) return "Stängd";
    if (l.fas == OPPEN) return "Utfodring pågår, " + givare_(i, 1) + " saknas";
    return "Delvis öppen";
  }

  std::string aktivt_schema(uint32_t ms) {
    if (fri_alla)
      return "Fri tillgång vid alla temperaturer";
    const Schema *s = valj(ms);
    if (!s)
      return "Inget schema ifyllt";
    if (s->fri)
      return std::to_string(vald_) + " °C: fri tillgång";
    std::string r = std::to_string(vald_) + " °C: ";
    for (size_t i = 0; i < s->tider.size(); i++)
      r += (i ? ", " : "") + klockslag(s->tider[i]);
    return r + " (" + std::to_string(s->attid_min) + " min)";
  }
  std::string nasta(uint32_t ms, int minut) {
    if (testlage)
      return "Testläge, schemat står still";
    if (fri_alla)
      return "Fri tillgång";
    if (!schema_pa)
      return "Schemat är avstängt";
    if (minut < 0)
      return "Väntar på klockan";
    const Schema *s = valj(ms);
    if (!s)
      return "Inget schema ifyllt";
    if (s->fri)
      return "Fri tillgång";
    for (auto t : s->tider)
      if (t > minut)
        return klockslag(t);
    return "i morgon " + klockslag(s->tider[0]);
  }
  std::string schemafel() const {
    std::string r;
    for (auto &p : scheman)
      if (!p.second.fel.empty() && !p.second.fri)
        r += (r.empty() ? "" : "; ") + std::to_string(p.first) + " °C: " + p.second.fel;
    return r.empty() ? "OK" : r;
  }
  // Händelseloggen -----------------------------------------------------------------------------
  void logga(Kod kod, int lucka_nr = 0, int v = 0) {
    uint32_t tid = klock_epoch_ ? klock_epoch_ + static_cast<int32_t>(ms_ - klock_ms_) / 1000 : (ms_ - start_ms_) / 1000 + 1;
    logga_(kod, lucka_nr, v, tid);
  }
  // Nummer 0 är den senaste. Tom kod när loggen är slut.
  Logg logg(int nr) const { return h.logg[(h.plats + Historik::N * 2 - 1 - nr) % Historik::N]; }
  // Tid att visa: epoch, eller 0 om den är okänd.
  static uint32_t loggtid(const Logg &x) { return x.tid >= TID_OKAND ? x.tid : 0; }
  static std::string loggtext(const Logg &x) {
    static const char *const LARM[] = {"", "nödstopp", "något är i vägen", "öppnades inte i tid", "stängdes inte i tid", "båda givarna på samtidigt",
                                       "sitter fast", "rörelsen avbröts", "givare tappade signalen", "givare i fel ordning", "utgångarna svarar inte"};
    std::string l = x.lucka ? "Lucka " + std::to_string(x.lucka) : "", v = std::to_string(x.v);
    switch (x.kod) {
      case L_OMSTART: return std::string("Styrkortet startade: ") + orsakstext(x.v);
      case L_UTFODRING: return "Utfodring startad";
      case L_UTEBLEV: return "Utfodringen kl. " + klockslag(x.v) + " uteblev" + (x.lucka ? " för lucka " + std::to_string(x.lucka) : "");
      case L_FOR_NARA: return "Utfodringen kl. " + klockslag(x.v) + " hoppades över, för nära den förra";
      case L_OPPNAD: return l + " öppnades" + (x.v ? " på " + v + " s" : "");
      case L_STANGD: return l + " stängdes" + (x.v ? " på " + v + " s" : "");
      case L_KLAMD: return l + " klämning " + v;
      case L_LARM: return (x.lucka ? l + " larm: " : "Larm: ") + LARM[x.v <= UTGANGSFEL ? x.v : 0];
      case L_KVITTERAD: return "Larm kvitterat";
      case L_STOPPAD: return "Stoppa allt";
      case L_HAND_OPPNA: return l + " öppnas för hand";
      case L_HAND_STANG: return l + " stängs för hand";
      case L_PAFYLLNING: return "Påfyllningsläge på";
      case L_PAFYLLNING_AV: return "Påfyllningsläge av";
      case L_PAFYLLT: return "Höet är påfyllt";
      case L_FRI: return l + " fri tillgång började";
      case L_FRI_SLUT: return l + " fri tillgång slutade";
      case L_KLOCKA_STALLD: return "Klockan ställdes";
      case L_KLOCKA_FRAM: return "Klockan hoppade fram " + v + " min";
      case L_KLOCKA_BAK: return "Klockan hoppade bakåt " + v + " min";
      case L_SOMMARTID: return "Sommartiden började";
      case L_VINTERTID: return "Vintertiden började";
      case L_RTC_SKILLNAD: return "Klockkretsen gick " + v + " s fel mot Home Assistant";
      case L_RTC_TAPPAT: return "Klockkretsen hade tappat tiden";
      case L_HA_BORTA: return "Home Assistant är borta";
      case L_HA_TILLBAKA: return "Home Assistant är tillbaka";
      case L_TEMP_BORTA: return "Temperaturgivaren svarar inte";
      case L_TEMP_TILLBAKA: return "Temperaturgivaren svarar igen";
      case L_TROG: return l + " går trögt";
      case L_SKAP_VARMT: return "Skåpet är varmt, " + v + " °C";
      case L_SKAP_KALLT: return "Skåpet är kallt, −" + v + " °C";
      case L_SKAP_OK: return "Temperaturen i skåpet är normal igen";
      case L_SKAPGIVARE_BORTA: return "Givaren i skåpet svarar inte";
      case L_SKAPGIVARE_TILLBAKA: return "Givaren i skåpet svarar igen";
      case L_TESTLAGE: return "Testläge på";
      case L_TESTLAGE_AV: return "Testläge av";
      case L_KNAPP_TEST: return "Knappen på skåpet trycktes";
      case L_TEST_UTGANG: {
        static const char *const U[] = {"röd lampa", "gul lampa", "grön lampa", "summer", "alla lampor"};
        return std::string("Test: ") + U[x.v <= 4 ? x.v : 4];
      }
      case L_ATERSTALL: return l + " återställs, ska vara " + (x.v ? "öppen" : "stängd");
      default: return "";
    }
  }

  // Klockan --------------------------------------------------------------------------------------
  // rtc = klockkretsens tid (0 = har tappat tiden), jämförs med Home Assistant innan den ställs om.
  void jamfor_rtc(uint32_t rtc, uint32_t ratt) {
    int64_t d = static_cast<int64_t>(rtc) - ratt;
    if (rtc == 0) {
      if (!rtc_tappat && startad)
        logga(L_RTC_TAPPAT);
      visa_rtc_ |= !rtc_tappat;
      rtc_tappat = true;
      return;
    }
    rtc_skillnad = static_cast<int32_t>(std::max<int64_t>(-99999, std::min<int64_t>(99999, d)));
    if (std::abs(rtc_skillnad) > std::abs(rtc_varst))
      rtc_varst = rtc_skillnad;
    if (std::abs(rtc_skillnad) >= 10 && startad)
      logga(L_RTC_SKILLNAD, 0, std::min<int32_t>(65535, std::abs(rtc_skillnad)));
  }
  std::string klockstatus() const {
    if (minut_ < 0)
      return "Inte ställd, schemat står still";
    if (hopp_s_ && ms_ - hopp_ms_ < 86400000UL)
      return std::string("Hoppade ") + (hopp_s_ > 0 ? "fram " : "bakåt ") + std::to_string((std::abs(hopp_s_) + 30) / 60) + " min det senaste dygnet";
    return zon_ == 60 ? "OK, vintertid" : zon_ == 120 ? "OK, sommartid" : "OK";
  }
  std::string rtcstatus() const {
    if (rtc_tappat)
      return "Hade tappat tiden, kontrollera batteriet";
    if (rtc_skillnad == INT32_MIN)
      return "Inte jämförd än";
    if (std::abs(rtc_varst) >= 10)
      return "Gick " + std::to_string(std::abs(rtc_varst)) + " s fel, rättad";
    return "OK";
  }
  bool rtc_tappat = false, visa_rtc_ = false, visa_omstart_ = false;
  int32_t rtc_skillnad = INT32_MIN, rtc_varst = 0;
  uint32_t livstecken = 0;  // minuter som styrlogiken har gått
  Orsak omstartsorsak = O_OKAND;

  static std::string klockslag(int m) {
    char b[8];
    snprintf(b, sizeof(b), "%02d:%02d", (m / 60) % 24, m % 60);
    return b;
  }

  uint32_t senaste_start = 0;
  uint32_t senast_foder = 0, pafylld = 0;
  float pafyll_grans_h = 0;  // 0 = ingen påminnelse
  std::string handelse;
  bool service = false;      // påfyllningsläge
  bool ha_ansluten = false;
  bool nattdampning = true;
  int natt_fran = 22 * 60, natt_till = 6 * 60;

 protected:
  static constexpr int PROV = 180;
  float prov_[PROV] = {};
  int temp_antal_ = 0, temp_plats_ = 0, minut_ = -1;
  uint32_t prov_ms_ = 0, service_ms_ = 0, start_ms_ = 0, ha_ms_ = 0, ms_ = 0;
  bool service_nyss_ = false;
  bool fri_nu_ = false, fri_vantar_ = false;
  uint64_t oppet_ms_ = 0;  // summan av båda luckorna
  uint32_t service_start_ms_ = 0;
  bool service_forra_ = false, var_oppen_ = false, omstart_kollad_ = false, schema_finns_ = true;
  int uteblev_[2] = {-1, -1};

  void rakna_oppet_(uint32_t dt, uint32_t epoch) {
    bool oppen = false;
    for (auto &l : lucka)
      if (l.in.oppen && !l.in.stangd) {
        oppet_ms_ += dt;
        oppen = true;
      }
    // Sparas när en lucka öppnas och stängs, och en gång i timmen däremellan, för att skona flashminnet.
    if (epoch && (oppen != var_oppen_ || (oppen && epoch - senast_foder >= 3600)))
      senast_foder = epoch;
    if (epoch)
      var_oppen_ = oppen;
  }

  void kolla_uteblivna_(const Schema *s, uint32_t ms, uint32_t epoch, int minut) {
    schema_finns_ = s != nullptr;
    for (int i = 0; i < 2; i++) {
      // Hann aldrig öppnas, till exempel för att påfyllningsläget var på för länge.
      if (lucka[i].ta_missad() && deltar[i] && senaste_start_minut_ >= 0)
        uteblir_(i, senaste_start_minut_);
      if (lucka[i].in.oppen || !schema_pa || testlage || !deltar[i])
        uteblev_[i] = -1;
    }
    // Var automaten utan ström vid den senaste utfodringstiden? Vänta på klocka och temperatur först.
    if (omstart_kollad_ || minut < 0 || epoch == 0 || (std::isnan(temp_) && ms - start_ms_ < 180000))
      return;
    omstart_kollad_ = true;
    if (!schema_pa || fri_alla || !s || s->fri || s->tider.empty() || senast_foder == 0)
      return;
    int t = s->tider.back() - 1440;
    for (int x : s->tider)
      if (x <= minut)
        t = x;
    uint32_t da = epoch - (minut - t) * 60;
    if (senast_foder + 60 >= da || da - senast_foder < (c.mellanrum_min - s->attid_min) * 60)
      return;
    for (int i = 0; i < 2; i++)
      if (deltar[i] && lucka[i].in.stangd && lucka[i].fas == VILANDE)
        uteblir_(i, (t + 1440) % 1440);
  }
  int senaste_start_minut_ = -1;

  // En utfodring som uteblir för båda luckorna räknas och loggas en gång.
  void uteblir_(int i, int minut) {
    if (uteblev_[i] == minut)
      return;
    uteblev_[i] = minut;
    if (uteblev_[1 - i] == minut)
      return;
    h.uteblivna++;
    logga(L_UTEBLEV, deltar[1 - i] ? 0 : i + 1, minut);
  }

  // Klockan ----------------------------------------------------------------------------------
  static constexpr uint32_t TID_OKAND = 1000000000;
  uint32_t klock_epoch_ = 0, klock_ms_ = 0, klock_start_ = 0, hopp_ms_ = 0;
  int32_t hopp_s_ = 0;
  int zon_ = 9999;

  void skot_klockan_(uint32_t ms, uint32_t epoch, int minut) {
    if (epoch == 0 || minut < 0)
      return;
    if (klock_epoch_ == 0) {
      klock_start_ = epoch;
      for (auto &x : h.logg)
        if (x.kod != L_TOM && x.tid > 0 && x.tid < TID_OKAND)
          x.tid = epoch - (ms - start_ms_) / 1000 + x.tid;
      if (ms - start_ms_ > 2000)
        logga_(L_KLOCKA_STALLD, 0, 0, epoch);
    } else {
      int32_t hopp = static_cast<int32_t>(epoch - klock_epoch_) - static_cast<int32_t>((ms - klock_ms_) / 1000);
      if (std::abs(hopp) >= static_cast<int32_t>(c.klockhopp_s)) {
        // Flytta med tiderna som sattes med den felaktiga klockan, så att ättid och mellanrum stämmer.
        for (uint32_t *t : {&senaste_start, &senast_foder, &pafylld, &h.utfodring})
          if (*t >= klock_start_ && *t <= klock_epoch_)
            *t += hopp;
        for (auto &l : lucka)
          l.klockan_flyttad(hopp);
        klock_start_ = epoch;
        hopp_s_ = hopp;
        hopp_ms_ = ms;
        logga_(hopp > 0 ? L_KLOCKA_FRAM : L_KLOCKA_BAK, 0, std::min<int32_t>(65535, (std::abs(hopp) + 30) / 60), epoch);
        if (hopp > 65 * 60)
          omstart_kollad_ = false;  // kan ha hoppat förbi en utfodring
      }
    }
    klock_epoch_ = epoch;
    klock_ms_ = ms;
    // Skillnaden mot UTC, avrundad till kvartar, visar om det är sommar- eller vintertid.
    int zon = ((minut - static_cast<int>(epoch / 60 % 1440) + 1440 + 720 + 7) % 1440) / 15 * 15 - 720;
    if (zon_ != 9999 && std::abs(zon - zon_) == 60)
      logga_(zon > zon_ ? L_SOMMARTID : L_VINTERTID, 0, 0, epoch);
    zon_ = zon;
    uint32_t dag = (epoch / 60 + zon) / 1440;
    if (dag != h.dag) {
      h.dag = dag;
      h.idag = 0;
    }
  }

  // Händelser ---------------------------------------------------------------------------------
  bool raknad_ = true, fore_ha_ = true, fore_service_ = false, fore_temp_ = false, fore_skap_ = false, skap_varm_ = false, skap_kall_ = false;
  float skap_ = NAN;
  uint32_t skap_ms_ = 0;
  Larm fore_larm_[2] = {INGET, INGET};
  uint32_t fore_oppnad_[2] = {}, fore_stangd_[2] = {}, fore_klamd_[2] = {};
  bool fore_trog_[2] = {};
  uint32_t hel_ms_[2] = {};  // när luckan senast inte stod halvöppen
  int temp_hopp_ = 0;

  void fore_fran_nu_() {
    for (int i = 0; i < 2; i++) {
      fore_larm_[i] = lucka[i].larm;
      fore_oppnad_[i] = lucka[i].oppningar;
      fore_stangd_[i] = lucka[i].stangningar;
      fore_klamd_[i] = lucka[i].klamda;
      fore_trog_[i] = lucka[i].trog(c);
    }
  }
  void observera_(uint32_t ms, uint32_t epoch) {
    for (int i = 0; i < 2; i++) {
      Lucka &l = lucka[i];
      if (l.klamda != fore_klamd_[i])
        logga(L_KLAMD, i + 1, l.klamningar() ? l.klamningar() : c.klam_max);
      if (l.larm != fore_larm_[i] && l.larm != INGET && !(i == 1 && l.larm == lucka[0].larm && (l.larm == NODSTOPP || l.larm == UTGANGSFEL)))
        logga(L_LARM, l.larm == NODSTOPP || l.larm == UTGANGSFEL ? 0 : i + 1, l.larm);
      if (l.oppningar != fore_oppnad_[i])
        logga(L_OPPNAD, i + 1, l.in.oppen && !std::isnan(l.tid_oppna) ? static_cast<uint16_t>(std::lround(l.tid_oppna)) : 0);
      if (l.stangningar != fore_stangd_[i])
        logga(L_STANGD, i + 1, !std::isnan(l.tid_stang) ? static_cast<uint16_t>(std::lround(l.tid_stang)) : 0);
      if (!l.halvoppen())
        hel_ms_[i] = ms;
      bool trog = l.trog(c);
      if (trog && !fore_trog_[i])
        logga(L_TROG, i + 1);
      if (!raknad_ && l.fas == OPPEN && !l.fri()) {
        raknad_ = true;
        h.idag++;
        h.utfodring = epoch;
      }
      h.klamningar[i] = l.klamda;
      h.kor[i][0] = l.kor[0];
      h.kor[i][1] = l.kor[1];
    }
    fore_fran_nu_();
    if (service != fore_service_)
      logga(service ? L_PAFYLLNING : L_PAFYLLNING_AV);
    fore_service_ = service;
    bool ha_borta = !ha_ansluten && ms - ha_ms_ > 5 * 60000;
    if (ha_borta == fore_ha_ && (ha_borta || ha_ansluten))
      logga(ha_borta ? L_HA_BORTA : L_HA_TILLBAKA);
    if (ha_borta || ha_ansluten)
      fore_ha_ = !ha_borta;
    if (!skap_fel(ms)) {
      bool varm = skap_ > skap_max || (skap_varm_ && skap_ > skap_max - 2), kall = skap_ < skap_min || (skap_kall_ && skap_ < skap_min + 2);
      if (varm && !skap_varm_)
        logga(L_SKAP_VARMT, 0, static_cast<int>(std::lround(skap_)));
      if (kall && !skap_kall_)
        logga(L_SKAP_KALLT, 0, static_cast<int>(std::lround(-skap_)));
      if ((skap_varm_ && !varm) || (skap_kall_ && !kall))
        logga(L_SKAP_OK, 0, static_cast<int>(std::lround(std::fabs(skap_))));
      skap_varm_ = varm;
      skap_kall_ = kall;
    }
    bool sf = ms - start_ms_ > 120000 && skap_fel(ms);
    if (sf != fore_skap_)
      logga(sf ? L_SKAPGIVARE_BORTA : L_SKAPGIVARE_TILLBAKA);
    fore_skap_ = sf;
    bool tf = ms - start_ms_ > 120000 && temp_fel(ms);
    if (tf != fore_temp_)
      logga(tf ? L_TEMP_BORTA : L_TEMP_TILLBAKA);
    fore_temp_ = tf;
  }
  void logga_(Kod kod, int lucka_nr, int v, uint32_t tid) {
    Logg x = {tid, static_cast<uint8_t>(kod), static_cast<uint8_t>(lucka_nr), static_cast<uint16_t>(v)};
    h.logg[h.plats] = x;
    h.plats = (h.plats + 1) % Historik::N;
    handelse = loggtext(x);
  }

  int test_utgang_ = -1;
  uint32_t test_start_ = 0, testlage_start_ = 0;
  bool test_aktiv_(uint32_t ms) const { return test_utgang_ >= 0 && ms - test_start_ < 5000; }
  bool fri_galler_(const Schema *s) const { return fri_alla || (schema_pa && s && s->fri); }

  // Öppnar vid fri tillgång och stänger när den är slut, men aldrig under natten eller utan klocka.
  void skot_fri_(const Schema *s, uint32_t ms, int minut) {
    fri_vantar_ = false;
    // Direkt efter en omstart är temperaturen okänd. Låt luckorna stå som de står tills den har lästs av.
    if (!fri_alla && std::isnan(temp_) && ms - start_ms_ < 180000)
      return;
    fri_nu_ = fri_galler_(s);
    if (paus() || testlage)  // luckorna står kvar som de står
      return;
    for (int i = 0; i < 2; i++) {
      Lucka &l = lucka[i];
      if (fri_nu_ && deltar[i]) {
        if (nodstopp_ok && utgangar_ok && l.fri_start(ms, c))
          logga(L_FRI, i + 1);
        continue;
      }
      if (l.larm == INGET)
        l.fri_aterstall();
      if (!l.fri())
        continue;
      if (minut < 0 || nattetid_(minut)) {
        fri_vantar_ = true;
      } else {
        l.fri_slut(ms);
        logga(L_FRI_SLUT, i + 1);
      }
    }
  }
  bool nattetid_(int m) const { return natt_fran <= natt_till ? m >= natt_fran && m < natt_till : m >= natt_fran || m < natt_till; }

  bool hindrad_(int i) {
    if (paus())
      lucka[i].meddelande = "Påfyllningsläge";
    return paus();
  }
  float temp_ = NAN;
  uint32_t temp_ms_ = 0, pip_ms_ = 0;
  int vald_ = 0, senaste_minut_ = -1;
  bool har_vald_ = false, rorde_ = false;

  void kontrollera_(Schema &s) {
    s.fel.clear();
    if (!tolka_tider(s.text, s.tider)) {
      s.fel = "ogiltig tid, skriv till exempel 07:00, 12:00";
      s.tider.clear();
      return;
    }
    // En hel omgång tar ättid + vila + två körningar (räkna med fem minuter).
    uint32_t minst = std::max(c.mellanrum_min, s.attid_min + c.vila_s / 60 + 5);
    for (size_t i = 0; s.tider.size() > 1 && i < s.tider.size(); i++) {
      uint32_t nasta = i + 1 < s.tider.size() ? s.tider[i + 1] : s.tider[0] + 1440;
      if (nasta - s.tider[i] < minst) {
        s.fel = "minst " + std::to_string(minst) + " min krävs mellan tiderna";
        return;
      }
    }
  }
};

inline Styrning &styrning() {
  static Styrning s;
  return s;
}

}  // namespace foder
