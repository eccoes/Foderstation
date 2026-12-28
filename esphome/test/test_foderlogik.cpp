// Kör: g++ -std=c++17 -Wall -Wextra -o /tmp/t esphome/test/test_foderlogik.cpp && /tmp/t
#include "../foderlogik.h"
#include <cstdio>
#include <cstring>
#include <functional>
using namespace foder;
static int fel = 0, antal = 0, vandningar = 0;
static uint32_t kortast = 0xffffffff;
#define KOLLA(x) do { antal++; if (!(x)) { fel++; printf("  FEL rad %d: %s\n", __LINE__, #x); } } while (0)

// Simulerar två ställdon (130 s full väg), givare, klämlist och nödstopp i steg om 50 ms.
struct Sim {
  Styrning s;
  double pos[2] = {0, 0};
  uint32_t ms = 4000000000u;  // nära 32-bitars omslag, så att det också testas
  double epoch = 1800000000;
  double klocka = 6 * 3600 + 3590;
  bool tid_ok = true, stopp_ok = true, fri[2] = {true, true}, fast[2] = {false, false};
  int starter[2] = {0, 0};
  bool var_pa[2] = {false, false};
  // Vändpaus: tid sedan motorn senast gick, och åt vilket håll
  int senast_hall[2] = {0, 0};
  uint32_t senast_ms[2] = {0, 0};
  int tvinga[2][2] = {{-1, -1}, {-1, -1}};  // [lucka][öppen, stängd]: -1 = riktig givare, 0/1 = tvingad
  Sparat flash{};
  Historik hist{};
  Orsak orsak = O_STROM;
  Sim() {
    s.schema_pa = s.ha_ansluten = true;
    s.satt_attid(-5, 20);
    s.satt_tider(-5, "07:00, 12:00, 17:00, 22:00");
    s.satt_temperatur(-5, ms);
    las();
    s.ladda(flash, ms);
    s.ladda_historik(hist, orsak);
  }
  void las() {
    s.nodstopp_ok = stopp_ok;
    for (int i = 0; i < 2; i++)
    {
      s.lucka[i].in = {pos[i] >= 0.999, pos[i] <= 0.001, fri[i]};
      if (tvinga[i][0] >= 0) s.lucka[i].in.oppen = tvinga[i][0];
      if (tvinga[i][1] >= 0) s.lucka[i].in.stangd = tvinga[i][1];
    }
  }
  uint32_t ep() { return tid_ok ? (uint32_t) epoch : 0; }
  void steg() {
    ms += 50; epoch += .05; klocka += .05;
    if (klocka >= 86400) klocka -= 86400;
    las();
    s.tick(ms, ep(), tid_ok ? (int) (klocka / 60) : -1);
    s.spara(flash, ms);
    hist = s.h;
    for (int i = 0; i < 2; i++) {
      auto &l = s.lucka[i];
      KOLLA_TYST(!(l.ut_oppna() && l.ut_stang()));
      KOLLA_TYST(stopp_ok || (!l.ut_oppna() && !l.ut_stang()));
      bool pa = l.ut_oppna() || l.ut_stang();
      if (pa) {
        int hall = l.ut_oppna() ? 1 : -1;
        if (senast_hall[i] && senast_hall[i] != hall) {
          vandningar++;
          kortast = std::min(kortast, ms - senast_ms[i]);
          KOLLA_TYST(ms - senast_ms[i] >= 1000);
        }
        senast_hall[i] = hall;
        senast_ms[i] = ms;
      }
      if (pa && !var_pa[i]) starter[i]++;
      var_pa[i] = pa;
      if (!fast[i]) pos[i] = std::min(1.0, std::max(0.0, pos[i] + (l.ut_oppna() - l.ut_stang()) * .05 / 130));
    }
  }
  void KOLLA_TYST(bool b) { if (!b) { fel++; printf("  FEL: otillåten utgång\n"); } }
  void kor(double sek) { for (int i = 0; i < sek * 20; i++) { steg(); if (i % 1200 == 0) { if (!std::isnan(temp)) s.satt_temperatur(temp, ms); s.satt_skapstemperatur(skap, ms); } } }
  float temp = -5;
  float skap = 5;
  void fram(int h) { epoch += h * 3600; ms += h * 3600000u; s.satt_temperatur(temp, ms); s.satt_skapstemperatur(skap, ms); }  // tiden går utan att något simuleras
  void omstart(double avbrott) {
    for (bool &v : var_pa) v = false;
    senast_hall[0] = senast_hall[1] = 0;  // omstarten tar minst fem sekunder
    epoch += avbrott; klocka = std::fmod(klocka + avbrott, 86400);
    Styrning ny; ny.schema_pa = s.schema_pa; ny.ha_ansluten = s.ha_ansluten; ny.scheman = s.scheman; ny.fri_alla = s.fri_alla; ny.reservtemperatur = s.reservtemperatur; ny.skap_max = s.skap_max; s = ny;
    ms = 3000; s.satt_temperatur(temp, ms); s.satt_skapstemperatur(skap, ms); las(); s.ladda(flash, ms); s.ladda_historik(hist, orsak);
  }
  // Finns texten i händelseloggen? nr = hur många av de senaste som söks.
  bool logg(const char *t, int nr = Historik::N) { for (int i = 0; i < nr; i++) if (Styrning::loggtext(s.logg(i)).find(t) != std::string::npos) return true; return false; }
  int antal_logg(const char *t) { int n = 0; for (int i = 0; i < Historik::N; i++) n += Styrning::loggtext(s.logg(i)).find(t) != std::string::npos; return n; }
};
static void test(const char *n, std::function<void()> f) { int a = fel; f(); printf("%s %s\n", a == fel ? "ok " : "FEL", n); }

int main() {
  test("tider tolkas", [] {
    std::vector<uint16_t> t;
    KOLLA(tolka_tider("7, 12.30;17:00 22:05", t) && t == std::vector<uint16_t>({420, 750, 1020, 1325}));
    KOLLA(tolka_tider("", t) && t.empty());
    for (auto x : {"25:00", "12:60", "7:0", "abc", "12:00:00", ":30", "-5"}) KOLLA(!tolka_tider(x, t));
  });
  test("närmaste ifyllda schema", [] {
    Styrning s;
    for (int n : {-10, -5, 0, 5}) s.satt_tider(n, "07:00");
    s.satt_tider(10, "");
    uint32_t ms = 0;
    auto v = [&](float t) { ms += 7 * 3600000; s.satt_temperatur(t, ms); s.valj(ms); return s.vald_niva(); };
    KOLLA(v(-30) == -10); KOLLA(v(-7.6f) == -10); KOLLA(v(-5) == -5); KOLLA(v(-1.9f) == 0);
    KOLLA(v(-2.6f) == 0);   // hysteres
    KOLLA(v(-2.9f) == 0); KOLLA(v(-3.1f) == -5); KOLLA(v(25) == 5);
    s.satt_tider(-5, "fel"); KOLLA(v(-6) == -10);
    Styrning t; t.satt_tider(-5, "07:00"); t.satt_tider(0, "08:00");
    t.satt_temperatur(-2.5f, 1); t.valj(1); KOLLA(t.vald_niva() == -5);
  });
  test("schemakontroll", [] {
    Styrning s; s.satt_tider(0, "07:00, 08:00"); KOLLA(s.schemafel() != "OK");
    s.satt_tider(0, "23:30, 00:30"); KOLLA(s.schemafel() != "OK");
    s.satt_tider(0, "07:00, 09:00"); KOLLA(s.schemafel() == "OK");
    s.satt_attid(0, 120); KOLLA(s.schemafel() != "OK");
  });
  test("hel dag vid -5 grader: fyra utfodringar, 20 min öppet", [] {
    Sim m; double oppen = 0;
    m.kor(30); KOLLA(m.s.lucka[0].ut_oppna() && m.s.lucka[1].ut_oppna() && (m.s.ljus().gul != Styrning::AV));
    for (int i = 0; i < 24 * 60 * 60 * 20 - 600; i++) { m.steg(); if (i % 1200 == 0) m.s.satt_temperatur(-5, m.ms); if (m.pos[0] >= .999) oppen += .05; }
    KOLLA(m.starter[0] == 8 && m.starter[1] == 8 && m.pos[0] <= .001 && !m.s.larm());
    KOLLA(oppen > 4 * 1200 && oppen < 4 * 1215);
    KOLLA(m.s.lucka[0].tid_oppna > 128 && m.s.lucka[0].tid_oppna < 132 && m.s.lucka[0].tid_stang > 128);
  });
  const double STANGER = 10 + 5 + 130 + 1200 + 5 + 60;  // lucka halvvägs stängd
  test("en klämning: stannar direkt, stängs själv när det är fritt", [&] {
    Sim m; m.kor(STANGER); KOLLA(m.s.lucka[0].ut_stang() && (m.s.ljus().gul != Styrning::AV) && !(m.s.ljus().gron != Styrning::AV));
    m.fri[0] = false; m.steg(); KOLLA(!m.s.lucka[0].ut_stang() && !(m.s.ljus().rod != Styrning::AV));
    KOLLA(m.s.lucka[1].ut_stang());
    double p = m.pos[0]; m.kor(.5); KOLLA(m.pos[0] == p && !m.s.lucka[0].ut_oppna());  // vändpaus
    m.kor(2); KOLLA(m.s.lucka[0].ut_oppna() && m.s.lucka[0].backar()); m.kor(20);
    KOLLA(!m.s.lucka[0].i_rorelse() && m.pos[0] - p > 9.8 / 130 && m.pos[0] - p < 10.2 / 130);
    p = m.pos[0]; m.kor(100); KOLLA(m.pos[0] == p && (m.s.ljus().gul != Styrning::AV) && !(m.s.ljus().gron != Styrning::AV));
    KOLLA(m.s.lucka[1].in.stangd);
    m.fri[0] = true; m.kor(4); KOLLA(!m.s.lucka[0].i_rorelse()); m.kor(8); KOLLA(m.s.lucka[0].ut_stang());
    m.kor(80); KOLLA(m.pos[0] < .001 && (m.s.ljus().gron != Styrning::AV) && !(m.s.ljus().gul != Styrning::AV) && m.s.lucka[0].klamningar() == 0);
  });
  test("två klämningar: väntar en minut; tre: rött larm", [&] {
    Sim m; m.kor(STANGER); m.fri[0] = false; m.steg(); m.fri[0] = true; m.kor(19); KOLLA(m.s.lucka[0].ut_stang());
    m.fri[0] = false; m.kor(1); m.fri[0] = true; m.kor(57); KOLLA(!m.s.lucka[0].i_rorelse() && !(m.s.ljus().rod != Styrning::AV));
    m.kor(10); KOLLA(m.s.lucka[0].ut_stang());
    Sim n = m; n.kor(110); KOLLA(n.pos[0] < .001 && !(n.s.ljus().rod != Styrning::AV));  // tredje försöket lyckas
    m.fri[0] = false; m.steg(); KOLLA(m.s.lucka[0].larm == KLAMNING && (m.s.ljus().rod != Styrning::AV) && !(m.s.ljus().gron != Styrning::AV));
    double q = m.pos[0]; m.kor(15); KOLLA(m.pos[0] - q > 9.8 / 130 && !m.s.lucka[0].i_rorelse());
    m.fri[0] = true; int k = m.starter[0]; m.kor(3600); KOLLA(m.starter[0] == k);
    KOLLA(m.s.kvittera()); m.s.lucka[0].manuell_stang(m.ms, m.ep(), m.s.c, true); m.kor(140); KOLLA(m.pos[0] < .001);
  });
  test("efter larm går det att öppna direkt, sedan gäller vilan", [&] {
    Sim m; m.kor(STANGER); for (int i = 0; i < 3; i++) { m.fri[0] = false; m.steg(); m.fri[0] = i == 2 ? false : true; m.kor(i == 2 ? 1 : 70); if (i < 2) KOLLA(m.s.lucka[0].ut_stang()); }
    KOLLA((m.s.ljus().rod != Styrning::AV)); m.s.lucka[0].manuell_oppna(m.ms, m.ep(), m.s.c, true); m.kor(2); KOLLA(m.s.lucka[0].ut_oppna());
    m.kor(130); KOLLA(m.pos[0] > .999 && m.s.kvittera()); m.fri[0] = true; m.kor(1);
    m.s.lucka[0].manuell_stang(m.ms, m.ep(), m.s.c, true); KOLLA(!m.s.lucka[0].i_rorelse());
    m.kor(1200); m.s.lucka[0].manuell_stang(m.ms, m.ep(), m.s.c, true); m.kor(140); KOLLA(m.pos[0] < .001);
  });
  test("handstängning försöker också igen, stopp avbryter försöken", [] {
    Sim m; m.s.schema_pa = false; m.kor(1); m.s.lucka[0].manuell_oppna(m.ms, m.ep(), m.s.c, true); m.kor(1400);
    m.s.lucka[0].manuell_stang(m.ms, m.ep(), m.s.c, true); m.kor(30); m.fri[0] = false; m.kor(1); m.fri[0] = true;
    Sim n = m; n.kor(150); KOLLA(n.pos[0] < .001);
    m.s.lucka[0].stopp(m.ms, m.ep(), m.s.c); m.kor(600); KOLLA(m.pos[0] > .1 && m.s.ljus().gul == Styrning::FAST);
  });
  test("backning: nödstopp och stopp bryter, öppna fortsätter hela vägen, stannar vid öppen", [&] {
    Sim m; m.kor(STANGER); m.fri[0] = false; m.kor(4); KOLLA(m.s.lucka[0].backar());
    Sim a = m; a.stopp_ok = false; a.steg(); a.kor(60); KOLLA(!a.s.lucka[0].i_rorelse() && a.s.lucka[0].larm == NODSTOPP);
    Sim b = m; b.s.lucka[0].stopp(b.ms, b.ep(), b.s.c); double p = b.pos[0]; b.kor(60); KOLLA(b.pos[0] == p);
    Sim d = m; d.s.lucka[0].manuell_oppna(d.ms, d.ep(), d.s.c, true); d.kor(100); KOLLA(d.pos[0] > .999 && !d.s.i_rorelse());
    Sim e; e.kor(10 + 5 + 130 + 1200 + 5 + 3); KOLLA(e.s.lucka[0].ut_stang()); e.fri[0] = false; e.kor(6);
    KOLLA(e.pos[0] > .999 && !e.s.lucka[0].i_rorelse()); e.fri[0] = true; e.kor(160); KOLLA(e.pos[0] < .001);
  });
  test("sitter något kvar i fem minuter blir det larm", [&] {
    Sim m; m.kor(STANGER); m.fri[0] = false; m.kor(290); KOLLA(!(m.s.ljus().rod != Styrning::AV)); m.kor(15); KOLLA((m.s.ljus().rod != Styrning::AV));
  });
  test("klämlist påverkad före stängning: väntar, larmar efter fem minuter", [] {
    Sim m; m.kor(1300); m.fri[0] = false; m.kor(200); KOLLA(!m.s.larm() && m.pos[0] > .999);
    m.fri[0] = true; m.kor(150); KOLLA(m.pos[0] < .001);
    Sim n; n.kor(1300); n.fri[0] = false; n.kor(500); KOLLA(n.s.lucka[0].larm == KLAMNING && n.pos[0] > .999);
  });
  test("klämlist mot karmen i stängt läge larmar inte", [] {
    Sim m; m.kor(1500); KOLLA(m.pos[0] < .001); m.fri[0] = false; m.kor(1000); KOLLA(!m.s.larm());
  });
  test("nödstopp: stopp direkt, ingen egen återstart, kräver kvittering", [] {
    Sim m; m.kor(60); m.stopp_ok = false; m.steg(); KOLLA(!m.s.i_rorelse() && (m.s.ljus().rod != Styrning::AV) && !(m.s.ljus().gron != Styrning::AV));
    KOLLA(!m.s.kvittera()); m.kor(10); m.stopp_ok = true; int n = m.starter[0];
    m.kor(6 * 3600); KOLLA(m.starter[0] == n && m.s.larm());
    m.omstart(10); m.kor(60); KOLLA(m.s.larm() && m.starter[0] == n);
    KOLLA(m.s.kvittera()); m.kor(3600); KOLLA(m.starter[0] == n);
  });
  test("maxtid", [] {
    Sim m; m.kor(60); m.fast[0] = true; m.kor(10 + 5 + 118); KOLLA(!m.s.larm()); m.kor(5);
    KOLLA(m.s.lucka[0].larm == MAXTID_OPPNA && !m.s.lucka[0].i_rorelse() && m.s.lucka[1].larm == INGET);
  });
  test("vilotid vid handkörning, även efter omstart", [] {
    Sim m; m.s.schema_pa = false; m.kor(1);
    m.s.lucka[0].manuell_oppna(m.ms, m.ep(), m.s.c, true); m.kor(140); KOLLA(m.pos[0] > .999);
    m.s.lucka[0].manuell_stang(m.ms, m.ep(), m.s.c, true); KOLLA(!m.s.lucka[0].i_rorelse());
    m.omstart(5); m.kor(1100); m.s.lucka[0].manuell_stang(m.ms, m.ep(), m.s.c, true); KOLLA(!m.s.lucka[0].i_rorelse());
    m.kor(120); m.s.lucka[0].manuell_stang(m.ms, m.ep(), m.s.c, true); KOLLA(m.s.lucka[0].i_rorelse());
  });
  test("strömavbrott mitt i en rörelse: återupptas aldrig, larmar, kvittering startar inget", [&] {
    auto prova = [](Sim m, double avbrott, bool stopp_forst) {
      double p = m.pos[0]; KOLLA(p > .001 && p < .999);
      if (stopp_forst) { m.stopp_ok = false; m.kor(1); m.stopp_ok = true; }
      m.omstart(avbrott); int n0 = m.starter[0], n1 = m.starter[1];
      m.kor(1); KOLLA(m.s.lucka[0].larm == AVBRUTEN && m.s.ljus().rod == Styrning::FAST);
      m.kor(3600); KOLLA(m.starter[0] == n0 && m.pos[0] == p);
      KOLLA(m.s.kvittera()); m.kor(1800); KOLLA(m.starter[0] == n0 && m.starter[1] == n1 && m.pos[0] == p);
      m.s.stang(0, m.ms, m.ep()); m.kor(160); KOLLA(m.pos[0] < .001);  // går att stänga för hand efteråt
    };
    for (bool f : {false, true}) for (double t : {2.0, 120.0, 4 * 3600.0}) {
      Sim o; o.kor(80); prova(o, t, f);                                   // under öppning
      Sim c; c.kor(STANGER); prova(c, t, f);                              // under stängning
      Sim k; k.kor(STANGER); k.fri[0] = k.fri[1] = false; k.kor(5); k.fri[0] = k.fri[1] = true; prova(k, t, f);  // under backning
      Sim h; h.s.schema_pa = false; h.kor(1); for (int i : {0, 1}) h.s.oppna(i, h.ms, h.ep()); h.kor(60); prova(h, t, f);  // handkörd
    }
  });
  test("strömavbrott i förvarningen: öppningen hoppas över", [] {
    Sim m; m.kor(12); KOLLA(m.pos[0] < .001 && m.s.lucka[0].fas == SKA_OPPNA); m.omstart(5); m.kor(1800);
    KOLLA(m.starter[0] == 0 && !m.s.larm());
  });
  test("strömavbrott med öppen lucka: stängs när ättiden är slut", [] {
    Sim m; m.kor(600); KOLLA(m.pos[0] > .999); m.stopp_ok = false; m.kor(1); m.stopp_ok = true;
    m.omstart(120); KOLLA(!m.s.larm()); m.kor(900); KOLLA(m.pos[0] < .001 && !m.s.larm());
    Sim o; o.kor(600); o.tid_ok = false; o.omstart(60); o.kor(1200 + 1200 + 200); KOLLA(o.pos[0] < .001);  // klockan borta
  });
  test("rimlighet 1: båda givarna på samtidigt", [] {
    Sim m; m.klocka = 8 * 3600; m.kor(5); m.tvinga[0][0] = 1; m.kor(.9); KOLLA(!m.s.larm()); m.kor(.3);
    KOLLA(m.s.lucka[0].larm == GIVARFEL && m.s.ljus().rod == Styrning::BLINK);
    Sim g; g.kor(60); g.tvinga[0][0] = g.tvinga[0][1] = 1; g.kor(1.2); KOLLA(g.s.lucka[0].larm != INGET && !g.s.lucka[0].i_rorelse() && g.s.lucka[1].ut_oppna());
  });
  test("rimlighet 2: känt ändläge försvinner när luckan ska stå still", [] {
    Sim m; m.klocka = 8 * 3600; m.kor(5); m.tvinga[0][1] = 0; m.kor(55); KOLLA(!m.s.larm()); m.kor(8);
    KOLLA(m.s.lucka[0].larm == GIVARE_TAPPAD && m.s.status(0) == "Larm: givaren för stängd (DI2) har tappat signalen");
    KOLLA(m.s.kvittera()); m.kor(600); KOLLA(!m.s.larm() && m.s.ljus().gul == Styrning::FAST && m.starter[0] == 0);
    Sim b; b.klocka = 8 * 3600; b.kor(5); b.tvinga[0][1] = 0; b.kor(30); b.tvinga[0][1] = -1; b.kor(40); b.tvinga[0][1] = 0; b.kor(50); KOLLA(!b.s.larm());  // kort bortfall
    // Öppen givare försvinner under utfodring: varning, luckan stängs ändå, sedan larm.
    Sim u; u.kor(400); u.tvinga[0][0] = 0; u.kor(70); KOLLA(!u.s.larm() && u.s.varning() == "givaren för öppen (DI1) har tappat signalen" && u.s.ljus().gul == Styrning::BLINK);
    u.kor(1100); KOLLA(u.pos[0] < .001 && u.s.lucka[0].larm == GIVARE_TAPPAD && u.s.lucka[1].larm == INGET);
    // Stoppad för hand halvvägs och påfyllningsläge är inte givarfel.
    Sim h; h.s.schema_pa = false; h.kor(1); h.s.oppna(0, h.ms, h.ep()); h.kor(40); h.s.lucka[0].stopp(h.ms, h.ep(), h.s.c); h.kor(600); KOLLA(!h.s.larm());
    Sim p; p.klocka = 8 * 3600; p.kor(5); p.s.service = true; p.tvinga[0][1] = 0; p.kor(600); KOLLA(!p.s.larm());
  });
  test("rimlighet 3: givare som aldrig ändras under en förflyttning", [] {
    Sim m; m.tvinga[0][0] = 0; m.kor(400); KOLLA(m.s.lucka[0].larm == MAXTID_OPPNA && m.s.status(0) == "Larm: öppnades inte i tid, givaren för öppen (DI1) slog inte till");
    Sim n; n.tvinga[0][1] = 1; n.kor(200); KOLLA(n.s.lucka[0].larm == SITTER_FAST && n.starter[0] == 2);
  });
  test("rimlighet 4: fel ordning", [] {
    Sim m; m.kor(22); KOLLA(m.s.lucka[0].ut_oppna()); m.tvinga[0][0] = 1; m.steg(); KOLLA(m.s.lucka[0].larm == FEL_ORDNING && !m.s.lucka[0].i_rorelse());  // öppen för tidigt
    Sim n; n.s.lucka[0].normal_oppna = 130; n.kor(15 + 50); n.tvinga[0][0] = 1; n.steg(); KOLLA(n.s.lucka[0].larm == FEL_ORDNING);  // under halva normaltiden
    Sim o; o.kor(60); o.tvinga[0][1] = 1; o.kor(.5); KOLLA(!o.s.larm()); o.kor(.8); KOLLA(o.s.lucka[0].larm == FEL_ORDNING);  // startgivaren kom tillbaka
    Sim h; h.klocka = 8 * 3600; h.kor(5); h.tvinga[0][1] = 0; h.tvinga[0][0] = 1; h.kor(1.3); KOLLA(h.s.lucka[0].larm == FEL_ORDNING && h.starter[0] == 0);  // hopp i vila
    // Omkastad polaritet från halvöppet läge: stängd slår till när luckan ska öppnas.
    Sim v; v.klocka = 8 * 3600; v.pos[0] = .5; v.kor(2); v.s.oppna(0, v.ms, v.ep()); v.kor(8); KOLLA(v.s.lucka[0].ut_oppna()); v.tvinga[0][1] = 1; v.kor(1.2); KOLLA(v.s.lucka[0].larm == FEL_ORDNING);
  });
  test("strömavbrott när stängningen börjat men givaren för öppen fortfarande är på", [] {
    auto star_still = [](Sim m, Sparat flash) {
      KOLLA(m.pos[0] > .999 && m.pos[1] > .999); m.flash = flash; m.omstart(30); int n = m.starter[0];
      m.kor(2 * 3600); KOLLA(m.s.lucka[0].larm == AVBRUTEN && m.starter[0] == n && m.pos[0] > .999);
      KOLLA(m.s.kvittera()); m.kor(1800); KOLLA(m.starter[0] == n && m.pos[0] > .999);
      m.s.stang(0, m.ms, m.ep()); m.kor(160); KOLLA(m.pos[0] < .001);
    };
    Sim m; m.fast[0] = m.fast[1] = false; m.kor(200); m.fast[0] = m.fast[1] = true;
    while (m.s.lucka[0].fas != SKA_STANGA || !m.s.lucka[0].i_rorelse()) m.kor(.05);
    m.kor(2.3); Sparat tidig = m.flash;             // det som hunnit skrivas till flash under förvarningen
    while (!m.s.lucka[0].ut_stang()) m.kor(.05);
    m.kor(1); Sim a = m; a.fast[0] = a.fast[1] = false;
    star_still(a, m.flash); star_still(a, tidig);   // även om bara den tidiga skrivningen hann med
    m.kor(14); Sim b = m; KOLLA(b.s.lucka[0].vantar_fastfrusen()); b.fast[0] = b.fast[1] = false; star_still(b, b.flash);
    // Handstängning går samma väg.
    Sim h; h.s.schema_pa = false; h.pos[0] = h.pos[1] = 1; h.kor(1); h.s.stang(0, h.ms, h.ep()); h.s.stang(1, h.ms, h.ep()); h.fast[0] = h.fast[1] = true; h.kor(8);
    KOLLA(h.s.lucka[0].ut_stang()); h.fast[0] = h.fast[1] = false; star_still(h, h.flash);
  });
  test("strömavbrott under sista sekunden: färdig rörelse ger inget larm", [] {
    Sim m; m.kor(100); Sparat f = m.flash; m.kor(60); KOLLA(m.pos[0] > .999); m.flash = f; m.omstart(5); m.kor(5); KOLLA(!m.s.larm());
    m.kor(1400); KOLLA(m.pos[0] < .001);
    Sim n; n.kor(1400); f = n.flash; KOLLA(n.s.lucka[0].ut_stang()); n.kor(120); KOLLA(n.pos[0] < .001); n.flash = f; n.omstart(5); n.kor(60); KOLLA(!n.s.larm());
  });
  test("12 V blinkar till men kortet lever: nödstoppslarm, ingen rörelse", [] {
    Sim m; m.kor(60); m.stopp_ok = false; m.steg(); m.stopp_ok = true; double p = m.pos[0]; m.kor(3600);
    KOLLA(m.s.lucka[0].larm == NODSTOPP && std::fabs(m.pos[0] - p) < 1e-3);
  });
  test("kvittering startar aldrig en rörelse, oavsett larm och läge", [] {
    for (int l = NODSTOPP; l <= FEL_ORDNING; l++) for (double p : {0.0, .4, 1.0}) {
      Sim m; m.klocka = 8 * 3600; m.pos[0] = m.pos[1] = p; m.kor(2);
      for (auto &x : m.s.lucka) x.satt_larm((Larm) l, m.ms, m.ep(), m.s.c);
      m.kor(1300); KOLLA(m.s.kvittera()); m.kor(3 * 3600); KOLLA(m.starter[0] == 0 && m.starter[1] == 0 && !m.s.larm());
    }
  });
  test("omstart i viloläge startar ingen motor", [] {
    Sim m; m.kor(3600); int n = m.starter[0]; m.omstart(5); m.kor(600); KOLLA(m.starter[0] == n);
  });
  test("byte av schema ger inte dubbel utfodring", [] {
    Sim m; m.s.satt_tider(0, "08:00, 14:00"); m.kor(1800); m.temp = 0; m.kor(4 * 3600);
    KOLLA(m.s.vald_niva() == 0 && m.starter[0] == 2); m.kor(3600 * 3); KOLLA(m.starter[0] == 4);
  });
  test("temperaturgivare trasig: senaste värde, sedan reserv", [] {
    Styrning s; s.reservtemperatur = -10; KOLLA(s.styrtemperatur(0) == -10); s.satt_temperatur(3, 1000);
    s.satt_temperatur(NAN, 2000); s.satt_temperatur(85, 2000); KOLLA(s.styrtemperatur(3600000) == 3 && s.temp_fel(3600000));
    KOLLA(s.styrtemperatur(7 * 3600000) == -10);
  });
  test("givarbortfall: tretimmarsmedel gäller i sex timmar, inte sista värdet", [] {
    Styrning s; s.reservtemperatur = -20; uint32_t ms = 1000; for (int i = 0; i < 180; i++, ms += 60000) s.satt_temperatur(i < 90 ? -10 : 0, ms);
    ms -= 60000; KOLLA(std::fabs(s.styrtemperatur(ms + 5 * 3600000u) + 5) < .1 && s.styrtemperatur(ms + 6 * 3600000u + 1000) == -20);
  });
  test("avstängt schema, avstängd lucka, givarfel", [] {
    Sim m; m.s.schema_pa = false; m.kor(100); KOLLA(m.starter[0] == 0);
    Sim n; n.s.deltar[1] = false; n.kor(100); KOLLA(n.starter[0] == 1 && n.starter[1] == 0);
    Styrning s; s.nodstopp_ok = true; s.lucka[0].in = {true, true, true}; s.lucka[1].in = {false, true, true}; s.ladda(Sparat{}, 0);
    s.tick(100, 1, 1); s.tick(1200, 1, 1); KOLLA(s.lucka[0].larm == GIVARFEL);
  });
  test("fastfrusen lucka: ett nytt försök, sedan larm", [] {
    Sim m; m.fast[0] = true; m.kor(10 + 5 + 14); KOLLA(!m.s.lucka[0].i_rorelse() && !m.s.larm() && m.s.lucka[1].ut_oppna());
    Sim n = m; n.fast[0] = false; n.kor(50); KOLLA(!n.s.lucka[0].i_rorelse()); n.kor(160); KOLLA(n.pos[0] > .999 && !n.s.larm());
    n.kor(1600); KOLLA(n.pos[0] < .001);
    m.kor(66); KOLLA(m.s.lucka[0].ut_oppna()); m.kor(16); KOLLA(m.s.lucka[0].larm == SITTER_FAST && m.starter[0] == 2 && m.s.lucka[1].larm == INGET);
    KOLLA(m.s.kvittera()); m.fast[0] = false; m.s.oppna(0, m.ms, m.ep()); m.kor(10); KOLLA(m.s.lucka[0].ut_oppna());  // ingen vila
    Sim s; s.kor(1300); s.fast[0] = true; s.kor(150); KOLLA(s.s.lucka[0].larm == SITTER_FAST && s.pos[0] > .999);
  });
  test("fastfrusen, rensad, kvitterad: handkörning fungerar och larmet kommer inte tillbaka", [] {
    Sim m; m.fast[0] = true; m.kor(110); KOLLA(m.s.lucka[0].larm == SITTER_FAST);
    m.fast[0] = false; m.s.oppna(0, m.ms, m.ep()); m.kor(10); KOLLA(!m.s.lucka[0].i_rorelse() && m.s.lucka[0].meddelande.empty() == false);  // kräver kvittering
    m.s.kvittera(); m.kor(60); KOLLA(!m.s.lucka[0].i_rorelse()); m.s.oppna(0, m.ms, m.ep()); m.kor(200); KOLLA(m.pos[0] > .999 && !m.s.larm());
    m.kor(1300); m.s.stang(0, m.ms, m.ep()); m.kor(200); KOLLA(m.pos[0] < .001 && !m.s.larm());
    Sim k; k.kor(1300); k.fast[0] = true; k.kor(150); KOLLA(k.s.lucka[0].larm == SITTER_FAST && k.pos[0] > .999);  // fast i öppet läge
    k.fast[0] = false; k.s.kvittera(); k.s.stang(0, k.ms, k.ep()); k.kor(200); KOLLA(k.pos[0] < .001 && !k.s.larm());
    Sim f; f.fast[0] = true; f.kor(110); f.s.kvittera(); f.s.oppna(0, f.ms, f.ep()); f.kor(19); KOLLA(f.s.lucka[0].larm == SITTER_FAST);  // fortfarande fast
  });
  test("påfyllningsläge: allt stannar, fortsätter 30 s efter", [] {
    Sim m; m.kor(60); m.s.service = true; m.steg(); double p = m.pos[0]; KOLLA(!m.s.i_rorelse());
    m.kor(600); KOLLA(m.pos[0] == p && m.s.ljus().gul == Styrning::FAST && m.s.ljus().gron == Styrning::AV);
    m.s.oppna(0, m.ms, m.ep()); m.s.mata_nu(m.ms, m.ep()); m.kor(10); KOLLA(m.pos[0] == p);
    m.s.service = false; m.kor(28); KOLLA(m.pos[0] == p); m.kor(10); KOLLA(m.s.lucka[0].ut_oppna()); m.kor(120); KOLLA(m.pos[0] > .999);
    Sim n; n.kor(1300); n.s.service = true; n.kor(3600); KOLLA(n.pos[0] > .999 && !n.s.larm()); n.s.service = false; n.kor(200); KOLLA(n.pos[0] < .001);
    Sim o; o.s.service = true; o.kor(600); KOLLA(o.pos[0] < .001); o.s.service = false; o.kor(200); KOLLA(o.pos[0] > .999);  // missad tid tas igen
    Sim q; q.s.service = true; q.kor(7200); q.s.service = false; q.kor(300); KOLLA(q.starter[0] == 0 && q.pos[0] < .001);  // för sent
    Sim k; k.kor(60); k.s.service = true; k.kor(5); k.stopp_ok = false; k.steg(); KOLLA(k.s.lucka[0].larm == NODSTOPP);
  });
  test("lamptabellen", [] {
    using S = Styrning;
    auto ar = [](const S &s, S::Lampa gron, S::Lampa gul, S::Lampa rod) { auto l = s.ljus(); return l.gron == gron && l.gul == gul && l.rod == rod; };
    Sim m; m.s.ha_ansluten = true; m.klocka = 8 * 3600; m.kor(5); KOLLA(ar(m.s, S::FAST, S::AV, S::AV));
    Sim u; u.s.ha_ansluten = true; u.kor(60); KOLLA(ar(u.s, S::AV, S::BLINK, S::AV)); u.kor(200); KOLLA(ar(u.s, S::BLINK, S::AV, S::AV));
    Sim n = m; n.s.service = true; n.steg(); KOLLA(ar(n.s, S::AV, S::FAST, S::AV));
    n = m; n.s.ha_ansluten = false; n.kor(280); KOLLA(ar(n.s, S::FAST, S::AV, S::AV)); n.kor(30); KOLLA(ar(n.s, S::FAST, S::BLINK, S::AV) && n.s.varning() == "Home Assistant är borta");
    n = m; n.temp = NAN; n.kor(1000); KOLLA(ar(n.s, S::FAST, S::BLINK, S::AV));
    n = m; n.stopp_ok = false; n.steg(); KOLLA(ar(n.s, S::AV, S::AV, S::FAST));
    n = m; n.s.schema_pa = false; n.steg(); KOLLA(ar(n.s, S::AV, S::FAST, S::AV));
    n = m; n.pos[0] = .5; n.steg(); KOLLA(ar(n.s, S::AV, S::FAST, S::AV) && n.s.lucka[0].halvoppen());
    n = m; n.klocka = 23 * 3600; n.kor(2); KOLLA(ar(n.s, S::AV, S::AV, S::AV)); n.klocka = 6 * 3600; n.kor(1); KOLLA(ar(n.s, S::FAST, S::AV, S::AV));
    n.klocka = 2 * 3600; n.kor(1); n.s.nattdampning = false; KOLLA(ar(n.s, S::FAST, S::AV, S::AV));
    S g; g.schema_pa = g.nodstopp_ok = true; g.lucka[0].in = {true, true, true}; g.lucka[1].in = {false, true, true}; g.ladda(Sparat{}, 0);
    g.tick(100, 1, 1); g.tick(1200, 1, 1); KOLLA(ar(g, S::AV, S::AV, S::BLINK));
    KOLLA(S::lyser(S::BLINK, 1000) && !S::lyser(S::BLINK, 1500) && S::lyser(S::FAST, 1500) && !S::lyser(S::AV, 0));
  });
  test("summer: förvarning tyst på natten, larm hörs alltid", [] {
    auto hors = [](Sim &m, double s) { bool h = false; for (int i = 0; i < s * 20; i++) { m.steg(); h |= m.s.summer(m.ms); } return h; };
    Sim d; KOLLA(hors(d, 12)); Sim n; n.klocka = 22 * 3600 - 10; KOLLA(!hors(n, 60) && n.s.lucka[0].ut_oppna());
    n.stopp_ok = false; KOLLA(hors(n, 11));
  });
  test("medeltemperatur över tre timmar", [] {
    Styrning s; uint32_t ms = 1000; for (int i = 0; i < 180; i++, ms += 60000) s.satt_temperatur(-10, ms);
    KOLLA(std::fabs(s.medeltemperatur() + 10) < .01); for (int i = 0; i < 90; i++, ms += 60000) s.satt_temperatur(0, ms);
    KOLLA(std::fabs(s.medeltemperatur() + 5) < .1); for (int i = 0; i < 90; i++, ms += 60000) s.satt_temperatur(0, ms);
    KOLLA(std::fabs(s.medeltemperatur()) < .01);
  });
  test("körtidsvarning och räknare", [] {
    Sim m; m.kor(1600); auto &l = m.s.lucka[0]; KOLLA(l.oppningar == 1 && l.stangningar == 1 && !l.trog(m.s.c));
    l.normal_oppna = 125; KOLLA(!l.trog(m.s.c)); l.normal_oppna = 115; KOLLA(l.trog(m.s.c));
    m.omstart(5); m.kor(1); KOLLA(m.s.lucka[0].oppningar == 1);
  });
  test("fri tillgång: öppnar, står öppen, stänger när den är slut", [] {
    Sim m; m.klocka = 10 * 3600; m.s.satt_tider(-25, "skräp"); m.s.satt_fri(-25, true); m.kor(60); KOLLA(m.starter[0] == 0 && m.s.schemafel() == "OK");
    m.temp = -40; for (int i = 0; i < 200; i++) m.s.satt_temperatur(-40, m.ms += 60000);
    m.s.ha_ansluten = true; m.kor(200); KOLLA(m.s.vald_niva() == -25);  // gäller även när det är kallare än -25
    KOLLA(m.pos[0] > .999 && m.pos[1] > .999 && m.s.lucka[0].fri() && m.s.nasta(m.ms, 700) == "Fri tillgång" && m.s.status(0) == "Öppen, fri tillgång");
    m.kor(26 * 3600); KOLLA(m.starter[0] == 1 && m.pos[0] > .999 && !m.s.larm() && std::string(m.s.ljus().lage) == "Fri tillgång");  // över 7, 12, 17 och 22
    m.temp = -5; for (int i = 0; i < 200; i++) m.s.satt_temperatur(-5, m.ms += 60000);
    m.klocka = 10 * 3600; m.kor(200); KOLLA(m.pos[0] < .001 && m.pos[1] < .001 && !m.s.lucka[0].fri());
  });
  test("fri tillgång: stänger inte på natten eller utan klocka", [] {
    Sim m; m.klocka = 20 * 3600; m.s.fri_alla = true; m.s.schema_pa = false; m.kor(3600); KOLLA(m.pos[0] > .999);
    m.klocka = 22 * 3600 + 5; m.s.fri_alla = false; m.s.schema_pa = true; m.kor(7 * 3600); KOLLA(m.pos[0] > .999 && m.starter[0] == 1);
    KOLLA(m.s.status(0) == "Öppen, stängs när natten är slut"); m.kor(3600 + 200); KOLLA(m.pos[0] < .001);  // strax efter 06
    m.kor(3600); KOLLA(m.starter[0] == 3 && m.pos[0] > .999);  // utfodringen kl. 07 går som vanligt
    Sim n; n.klocka = 10 * 3600; n.s.fri_alla = true; n.kor(1500); n.tid_ok = false; n.s.fri_alla = false; n.kor(3600); KOLLA(n.pos[0] > .999);
    n.tid_ok = true; n.kor(200); KOLLA(n.pos[0] < .001);
  });
  test("fri tillgång: kvittering, stopp och handkörd stängning startar inget", [] {
    Sim m; m.klocka = 10 * 3600; m.s.fri_alla = true; m.kor(1500); int n = m.starter[0];
    m.stopp_ok = false; m.kor(10); m.stopp_ok = true; m.kor(5); KOLLA(m.s.kvittera()); m.kor(7200); KOLLA(m.starter[0] == n && m.s.varning().find("pausad för lucka 1") != std::string::npos);
    m.s.mata_nu(m.ms, m.ep()); m.kor(5); KOLLA(m.s.lucka[0].fri() && m.starter[0] == n && m.s.varning().empty());  // redan öppen, ingen rörelse
    m.s.stang(0, m.ms, m.ep()); m.kor(7200); KOLLA(m.pos[0] < .001 && m.pos[1] > .999 && !m.s.lucka[0].fri());
    m.omstart(60); m.kor(1800); KOLLA(m.pos[0] < .001);  // pausen överlever strömavbrott
    m.s.mata_nu(m.ms, m.ep()); m.kor(200); KOLLA(m.pos[0] > .999 && m.s.lucka[0].fri());
    Sim k; k.klocka = 10 * 3600; k.s.fri_alla = true; k.kor(60); k.stopp_ok = false; k.kor(10); k.stopp_ok = true; k.kor(2); k.s.mata_nu(k.ms, k.ep()); k.kor(5); KOLLA(k.s.handelse == "Kvittera larmet först" && k.s.larm());
    k.s.kvittera(); k.kor(3600); KOLLA(k.starter[0] == 1); k.s.oppna(0, k.ms, k.ep()); k.kor(200); KOLLA(k.pos[0] > .999 && k.s.lucka[0].fri());
    Sim o; o.klocka = 10 * 3600; o.s.fri_alla = true; o.kor(1500); o.s.stoppa_allt(o.ms, o.ep()); o.s.fri_alla = false; o.kor(60); KOLLA(o.pos[0] > .999 && !o.s.i_rorelse());
  });
  test("fri tillgång: strömavbrott", [] {
    Sim m; m.klocka = 10 * 3600; m.s.satt_fri(-5, true); m.kor(1500); m.temp = NAN; m.omstart(7200);
    m.kor(60); KOLLA(m.pos[0] > .999 && m.starter[0] == 1 && m.s.lucka[0].fri() && !m.s.larm());  // står kvar öppen
    Sim n; n.klocka = 10 * 3600; n.s.fri_alla = true; n.kor(60); n.omstart(5); n.kor(60); KOLLA(n.s.lucka[0].larm == AVBRUTEN && n.starter[0] == 1);  // mitt i en rörelse
    n.s.kvittera(); n.kor(3600); KOLLA(n.starter[0] == 1);
    // Temperaturen är okänd efter omstart och reservtemperaturen pekar på ett annat schema: stäng inte.
    Sim k; k.klocka = 10 * 3600; k.s.satt_fri(-20, true); k.temp = -20; k.s.satt_tider(0, "07:00"); for (int i = 0; i < 200; i++) k.s.satt_temperatur(-20, k.ms += 60000);
    k.kor(1500); KOLLA(k.s.lucka[0].fri()); Styrning ny; ny.schema_pa = ny.ha_ansluten = true; ny.scheman = k.s.scheman; k.s = ny; k.ms = 3000; k.temp = NAN; k.las(); k.s.ladda(k.flash, k.ms);
    k.kor(60); KOLLA(k.s.lucka[0].fri() && !k.s.i_rorelse()); k.temp = -20; k.s.satt_temperatur(-20, k.ms); k.kor(600); KOLLA(k.s.lucka[0].fri() && k.starter[0] == 1);
    // Stängd lucka, fri tillgång på: öppnar efter avbrottet.
    Sim q; q.klocka = 10 * 3600; q.s.service = true; q.s.fri_alla = true; q.kor(60); q.omstart(60); q.kor(200); KOLLA(q.pos[0] > .999);
  });
  test("fri tillgång: påfyllning, klämning, avstängd lucka, pågående utfodring", [] {
    Sim m; m.klocka = 10 * 3600; m.s.fri_alla = true; m.kor(1500); m.s.service = true; m.kor(3600); m.s.service = false; m.kor(600); KOLLA(m.starter[0] == 1 && m.s.lucka[0].fri());
    m.s.fri_alla = false; m.kor(60); m.fri[0] = false; m.kor(8); KOLLA(m.s.lucka[0].backar()); m.s.fri_alla = true; m.fri[0] = true; m.kor(3600); KOLLA(m.pos[0] > .999 && m.s.lucka[0].fri() && !m.s.larm());
    Sim d; d.klocka = 10 * 3600; d.s.deltar[1] = false; d.s.fri_alla = true; d.kor(1500); KOLLA(d.pos[0] > .999 && d.pos[1] < .001);
    Sim u; u.kor(400); KOLLA(u.pos[0] > .999); u.s.fri_alla = true; u.kor(7200); KOLLA(u.starter[0] == 1 && u.pos[0] > .999);  // utfodringen övergår i fri tillgång
    Sim s; s.kor(1420); KOLLA(s.s.lucka[0].ut_stang()); s.s.fri_alla = true; s.kor(60); KOLLA(!s.s.lucka[0].ut_oppna()); s.kor(1600); KOLLA(s.pos[0] > .999 && s.starter[0] == 3);  // stänger klart, vilar, öppnar
    Sim b; b.klocka = 10 * 3600; b.s.fri_alla = true; b.kor(60); b.s.fri_alla = false; b.kor(3000); KOLLA(b.pos[0] < .001 && b.starter[0] == 2 && !b.s.larm());  // ångrad mitt i öppningen
    Sim h; h.klocka = 10 * 3600; h.s.schema_pa = false; h.s.satt_fri(-5, true); h.kor(600); KOLLA(h.starter[0] == 0);
  });
  test("slumpad fri tillgång: kvittering startar aldrig en stillastående lucka", [] {
    unsigned x = 777; auto slump = [&](unsigned n) { x = x * 1103515245u + 12345u; return (x >> 16) % n; };
    for (int k = 0; k < 400; k++) {
      Sim m; m.klocka = 10 * 3600; m.s.fri_alla = true; m.s.c.vila_s = 1; m.kor(slump(200)); int i = slump(2);
      switch (slump(4)) { case 0: m.stopp_ok = false; break; case 1: m.tvinga[i][0] = m.tvinga[i][1] = 1; break; case 2: m.s.lucka[i].stopp(m.ms, m.ep(), m.s.c); break; default: m.omstart(3); }
      m.kor(5); m.stopp_ok = true; m.tvinga[i][0] = m.tvinga[i][1] = -1; m.kor(1); bool larm = m.s.lucka[i].larm != INGET; int n = m.starter[i];
      m.s.kvittera(); m.kor(60); if (larm) KOLLA(m.starter[i] == n && !m.s.lucka[i].fri());
    }
  });
  test("utebliven utfodring: larm, lång påfyllning och strömavbrott", [] {
    Sim m; m.kor(1800); KOLLA(m.s.uteblivna().empty());  // vanlig utfodring
    m.stopp_ok = false; m.klocka = 12 * 3600 - 20; m.fram(4); m.kor(30); KOLLA(m.s.uteblivna() == "kl. 12:00" && m.s.varning().find("uteblev kl. 12:00") != std::string::npos);
    m.stopp_ok = true; m.kor(1); m.s.kvittera(); KOLLA(m.s.uteblivna().empty());
    Sim e; e.fast[0] = true; e.kor(200); KOLLA(e.s.lucka[0].larm == SITTER_FAST); e.kor(1800); e.klocka = 12 * 3600 - 20; e.fram(4); e.kor(60);
    KOLLA(e.s.uteblivna() == "kl. 12:00 för lucka 1"); e.kor(1800); e.klocka = 17 * 3600 - 20; e.fram(4); e.kor(60); KOLLA(e.s.uteblivna() == "kl. 17:00 för lucka 1");
    e.fast[0] = false; e.s.kvittera(); e.s.oppna(0, e.ms, e.ep()); e.kor(200); KOLLA(e.s.uteblivna().empty());
    Sim p; p.s.service = true; p.kor(7200); p.s.service = false; p.kor(60); KOLLA(p.s.uteblivna() == "kl. 07:00" && p.starter[0] == 0);
    Sim q; q.s.service = true; q.kor(600); q.s.service = false; q.kor(300); KOLLA(q.s.uteblivna().empty() && q.pos[0] > .999);  // togs igen
    p.klocka = 12 * 3600 - 20; p.fram(3); p.kor(200); KOLLA(p.s.uteblivna().empty());  // nästa gick bra
    // Strömavbrott över kl. 12. Efter kl. 12 utan att ha missat något ska inget synas.
    Sim s; s.kor(1800); s.omstart(6 * 3600); KOLLA(s.s.uteblivna().empty()); s.kor(5); KOLLA(s.s.uteblivna() == "kl. 12:00");
    s.s.mata_nu(s.ms, s.ep()); s.kor(200); KOLLA(s.s.uteblivna().empty());
    Sim t; t.kor(1800); t.omstart(3600); t.kor(60); KOLLA(t.s.uteblivna().empty());
    Sim n; n.klocka = 22 * 3600 - 10; n.kor(1800); n.omstart(9.5 * 3600); n.kor(5); KOLLA(n.s.uteblivna() == "kl. 07:00");  // över midnatt
    Sim f; f.kor(5); f.omstart(5); KOLLA(f.pos[0] < .001); f.kor(60); KOLLA(f.s.uteblivna().empty());  // klockan är 06:59
    Sim g; g.kor(12); g.omstart(3); g.kor(60); KOLLA(g.starter[0] == 0 && g.s.uteblivna().empty());  // aldrig utfodrat, okänt
    Sim h; h.kor(1800); h.klocka = 12 * 3600 - 10; h.fram(4); h.kor(12); KOLLA(!h.s.lucka[0].ut_oppna()); h.omstart(3); h.kor(60); KOLLA(h.s.uteblivna() == "kl. 12:00" && !h.s.larm());  // avbrott i förvarningen
    Sim o; o.kor(1300); o.omstart(1800); o.kor(5); KOLLA(o.s.uteblivna().empty());  // strömavbrott med öppen lucka
    Sim u; u.kor(1800); u.temp = NAN; u.omstart(6 * 3600); u.kor(60); KOLLA(u.s.uteblivna().empty()); u.kor(150); KOLLA(u.s.uteblivna() == "kl. 12:00");  // väntar på temperaturen
    Sim v; v.kor(1800); v.s.schema_pa = false; v.omstart(6 * 3600); v.kor(60); KOLLA(v.s.uteblivna().empty());
    Sim w; w.klocka = 10 * 3600; w.s.fri_alla = true; w.kor(5 * 86400); w.s.fri_alla = false; w.klocka = 13 * 3600; w.kor(1800); KOLLA(w.pos[0] < .001); w.omstart(60); w.kor(60); KOLLA(w.s.uteblivna().empty());  // fri tillgång räknas som mat
    Sim x; x.s.satt_tider(-5, ""); x.kor(200); KOLLA(x.s.varning() == "inget giltigt schema finns"); x.s.fri_alla = true; x.kor(200); KOLLA(x.s.varning().empty());
  });
  test("påminnelse om påfyllning", [] {
    Sim m; m.kor(2000); KOLLA(m.s.oppet_h() > .33 && m.s.oppet_h() < .36 && !m.s.dags_att_fylla()); m.s.pafyll_grans_h = .3f; KOLLA(m.s.dags_att_fylla());
    float fore = m.s.oppet_h(); m.omstart(60); KOLLA(m.s.oppet_h() > .3f && m.s.oppet_h() <= fore); m.s.pafyll_grans_h = .3f;
    m.s.service = true; m.kor(60); m.s.service = false; m.kor(5); KOLLA(m.s.dags_att_fylla());  // för kort för att vara en påfyllning
    m.s.service = true; m.kor(180); KOLLA(m.s.dags_att_fylla()); m.s.service = false; m.kor(5); KOLLA(!m.s.dags_att_fylla() && m.s.oppet_h() == 0 && m.s.pafylld + 10 > m.ep());
    uint32_t p = m.s.pafylld; m.kor(10); m.omstart(60); KOLLA(m.s.pafylld == p);
    Sim e; e.klocka = 10 * 3600; e.s.deltar[1] = false; e.s.fri_alla = true; e.kor(7200 + 136); KOLLA(std::fabs(e.s.oppet_h() - 1) < .01);  // en av två luckor
    e.s.fylld(e.ep()); KOLLA(e.s.oppet_h() == 0);
    int skriv = 0; Sparat a = e.flash; for (int i = 0; i < 24 * 60; i++) { e.kor(60); if (memcmp(&a, &e.flash, sizeof(a))) { skriv++; a = e.flash; } } KOLLA(skriv < 110);  // skona flashminnet
  });
  test("händelselogg: ordning, tid, överlever omstart, högst 50", [] {
    Sim m; m.kor(1800); KOLLA(m.logg("Utfodring startad") && m.logg("Lucka 1 öppnades på 130 s") && m.logg("Lucka 2 stängdes på 130 s") && m.logg("Styrkortet startade: Strömmen slogs på"));
    for (int i = 0; i < 49; i++) { auto a = m.s.logg(i), b = m.s.logg(i + 1); if (b.kod) KOLLA(a.tid >= b.tid && Styrning::loggtid(a) > 1700000000); }
    m.orsak = O_WATCHDOG; m.omstart(60); m.kor(2); KOLLA(m.logg("Watchdog", 2) && m.logg("Lucka 1 öppnades på 130 s") && m.s.h.ovantade == 1 && m.s.h.omstarter == 2);
    for (int i = 0; i < 80; i++) m.s.fylld(m.ep());
    KOLLA(m.antal_logg("påfyllt") == 50);
    Sim k; k.kor(1380); k.fri[0] = false; k.kor(1); KOLLA(k.logg("Lucka 1 klämning 1") && k.s.h.klamningar[0] == 1); k.fri[0] = true; k.kor(300);
    k.stopp_ok = false; k.kor(1); KOLLA(k.logg("Larm: nödstopp", 1) && k.antal_logg("nödstopp") == 1); k.stopp_ok = true; k.kor(1); k.s.kvittera(); KOLLA(k.logg("Larm kvitterat", 1));
    k.s.oppna(0, k.ms, k.ep()); k.s.service = true; k.kor(1); k.s.service = false; k.kor(1); KOLLA(k.logg("Påfyllningsläge på") && k.logg("Påfyllningsläge av", 1));
    for (int i = 0; i < 256; i++) for (int l = 0; l < 3; l++) Styrning::loggtext({1, (uint8_t) i, (uint8_t) l, 65535});  // trasigt minne får inte krascha
    Historik t; memset(&t, 0xff, sizeof(t)); Styrning x; x.ladda(Sparat{}, 0); x.ladda_historik(t, O_OKAND); KOLLA(x.h.omstarter == 1 && x.logg(0).kod == L_OMSTART);
  });
  test("klockan ställs sent: händelser från starten får rätt tid", [] {
    Sim m; m.tid_ok = false; m.kor(600); KOLLA(m.s.klockstatus().find("Inte ställd") == 0 && Styrning::loggtid(m.s.logg(0)) == 0 && m.starter[0] == 0);
    uint32_t start = m.epoch - 600; m.tid_ok = true; m.kor(1); KOLLA(m.logg("Klockan ställdes", 1)); bool ok = false;
    for (int i = 0; i < 50; i++) if (m.s.logg(i).kod == L_OMSTART) ok = std::abs((int) (m.s.logg(i).tid - start)) <= 2;
    KOLLA(ok);
  });
  test("klockan hoppar: mellanrum och ättid stämmer, ingen dubbel utfodring", [] {
    Sim m; m.kor(400); KOLLA(m.s.lucka[0].fas == OPPEN); m.epoch += 3600; m.klocka += 3600; m.kor(600); KOLLA(m.s.lucka[0].fas == OPPEN);  // fram: stänger inte i förtid
    KOLLA(m.logg("Klockan hoppade fram 60 min") && m.s.klockstatus().find("Hoppade fram 60 min") == 0); m.kor(800); KOLLA(m.pos[0] < .001 && m.starter[0] == 2);
    Sim b; b.kor(1800); b.epoch -= 1800 + 60; b.klocka -= 1800 + 60; b.kor(1800); KOLLA(b.starter[0] == 2 && b.logg("hoppade bakåt 31 min") && b.logg("för nära den förra"));  // kl. 07 en gång till
    Sim o; o.kor(400); o.epoch -= 7200; o.klocka -= 7200; o.kor(1100); KOLLA(o.pos[0] < .001);  // bakåt: ättiden blir inte längre
    Sim f; f.kor(1800); f.fram(2); f.klocka += 7200; f.kor(600); f.epoch += 9000; f.klocka += 9000; f.kor(5); KOLLA(f.s.uteblivna() == "kl. 12:00");  // hoppade förbi kl. 12
    Sim l; l.klocka = 6 * 3600 + 3540 - 600; l.kor(5); l.epoch += 660; l.klocka += 660; l.kor(10); KOLLA(l.s.lucka[0].ut_oppna());  // litet hopp över kl. 07 tas igen
    Sim s; s.kor(60); s.epoch += 5; s.klocka += 5; s.kor(5); KOLLA(!s.logg("hoppade") && s.s.klockstatus() == "OK");  // vanlig justering
    for (int k = -40; k <= 40; k++) { Sim x; x.kor(400); x.epoch += k * 700; x.klocka = std::fmod(x.klocka + k * 700 + 86400, 86400); x.kor(1400); KOLLA(x.pos[0] < .001 && !x.s.larm() && x.starter[0] <= 3); }
  });
  test("sommar- och vintertid", [] {
    // epoch 1806195600 = 2027-03-28 01:00 UTC, då 02:00 blir 03:00
    Sim m; m.epoch = 1806195600 - 1800; m.klocka = 1.5 * 3600; m.s.satt_tider(-5, "02:30, 12:00"); m.kor(1000); KOLLA(m.s.klockstatus() == "OK, vintertid");
    m.kor(800); m.klocka += 3600; m.kor(20); KOLLA(m.logg("Sommartiden började") && m.s.klockstatus() == "OK, sommartid" && !m.logg("hoppade") && m.s.lucka[0].ut_oppna());  // 02:30 finns inte den natten, körs kl. 03
    m.kor(1600); KOLLA(m.pos[0] < .001 && m.starter[0] == 2 && m.s.uteblivna().empty());
    // epoch 1824944400 = 2027-10-31 01:00 UTC, då 03:00 blir 02:00
    Sim v; v.epoch = 1824944400 - 3600; v.klocka = 2 * 3600; v.s.satt_tider(-5, "02:30, 12:00"); v.kor(3599); KOLLA(v.starter[0] == 2); v.klocka -= 3600; v.kor(3700);
    KOLLA(v.logg("Vintertiden började") && v.starter[0] == 2 && v.logg("02:30 hoppades över") && v.s.uteblivna().empty() && v.s.klockstatus() == "OK, vintertid");  // 02:30 kommer två gånger, matar en
    v.klocka = 12 * 3600 - 10; v.fram(9); v.kor(30); KOLLA(v.s.lucka[0].ut_oppna());
  });
  test("RTC: avkodning, tappad tid och skillnad mot Home Assistant", [] {
    uint8_t r[7] = {0x56, 0x34, 0x12, 0x18, 5, 0x12, 0x26};  // 2026-12-18 12:34:56 UTC
    KOLLA(rtc_tid(r) == 1797597296); r[0] |= 0x80; KOLLA(rtc_tid(r) == 0); uint8_t n[7] = {}; KOLLA(rtc_tid(n) == 0); uint8_t f[7]; memset(f, 0xff, 7); KOLLA(rtc_tid(f) == 0);
    uint8_t skott[7] = {0, 0, 0, 0x29, 0, 0x02, 0x28}; KOLLA(rtc_tid(skott) == 1835395200);
    Sim m; m.kor(5); KOLLA(m.s.rtcstatus() == "Inte jämförd än"); m.s.jamfor_rtc(1797597296, 1797597297); KOLLA(m.s.rtcstatus() == "OK");
    m.s.jamfor_rtc(1797597296, 1797597376); m.s.jamfor_rtc(1797597296, 1797597296); KOLLA(m.s.rtcstatus() == "Gick 80 s fel, rättad" && m.logg("Klockkretsen gick 80 s fel"));
    m.s.jamfor_rtc(0, 1797597296); m.s.jamfor_rtc(0, 1797597296); KOLLA(m.s.rtcstatus().find("batteriet") != std::string::npos && m.antal_logg("hade tappat tiden") == 1);
    m.kor(130); KOLLA(m.s.varning().find("klockkretsen hade tappat tiden") == 0); m.s.kvittera(); KOLLA(m.s.varning().empty() && m.s.rtcstatus().find("batteriet") != std::string::npos);
    // RTC tappar tiden under strömavbrott: inget händer förrän klockan är ställd, sedan meddelas det som uteblev.
    Sim t; t.kor(1800); t.omstart(6 * 3600); t.tid_ok = false; t.kor(7200); KOLLA(t.starter[0] == 0 + 2 && t.s.varning().find("klockan är inte ställd") != std::string::npos);
    t.tid_ok = true; t.kor(5); KOLLA(t.s.uteblivna() == "kl. 12:00"); t.klocka = 17 * 3600 - 5; t.kor(30); KOLLA(t.s.lucka[0].ut_oppna());
  });
  test("omstart under förvarning och runt ändlägena, varje halv sekund", [] {
    for (double t = 10; t < 17; t += .5) { Sim m; m.kor(t); m.omstart(3); m.kor(120); int n = m.starter[0]; bool mitt = m.pos[0] > .001 && m.pos[0] < .999; KOLLA(!mitt || (m.s.lucka[0].larm == AVBRUTEN && !m.s.lucka[0].i_rorelse())); m.s.kvittera(); m.kor(60); KOLLA(m.starter[0] == n); }
    for (double t = 142; t < 148; t += .5) { Sim m; m.kor(t); bool framme = m.pos[0] >= .999; m.omstart(3); m.kor(60); KOLLA(framme ? m.s.lucka[0].larm == INGET && m.s.lucka[0].fas == OPPEN : m.s.lucka[0].larm == AVBRUTEN); KOLLA(m.starter[0] == 1); m.kor(1500); KOLLA(!framme || m.pos[0] < .001); }
    for (double t = 1340; t < 1500; t += .5) { Sim m; m.kor(t); double p = m.pos[0]; m.omstart(3); m.kor(60); bool mitt = p > .001 && p < .999; KOLLA(!mitt || (m.s.lucka[0].larm == AVBRUTEN && m.pos[0] == p)); if (p <= .001) KOLLA(!m.s.larm() && m.s.uteblivna().empty()); }
  });
  test("temperaturgivare med orimliga värden", [] {
    Styrning s; uint32_t ms = 1000; for (int i = 0; i < 60; i++, ms += 60000) s.satt_temperatur(-8, ms);
    for (float x : {-127.0f, 85.0f, 999.0f, -60.0f, 61.0f, NAN, INFINITY, -INFINITY}) s.satt_temperatur(x, ms += 60000);
    KOLLA(std::fabs(s.medeltemperatur() + 8) < .01);
    s.satt_temperatur(30, ms += 60000); s.satt_temperatur(-8, ms += 60000); s.satt_temperatur(30, ms += 60000); s.satt_temperatur(-8, ms += 60000); KOLLA(std::fabs(s.medeltemperatur() + 8) < .01);  // enstaka toppar
    for (int i = 0; i < 3; i++) s.satt_temperatur(12, ms += 60000);
    KOLLA(s.medeltemperatur() > -8);  // tre i rad är sant
    Sim m; m.klocka = 8 * 3600; m.kor(600); for (int i = 0; i < 20; i++) { m.temp = NAN; m.s.satt_temperatur(i % 2 ? 85 : -127, m.ms); m.kor(60); } KOLLA(m.s.temp_fel(m.ms) && m.logg("Temperaturgivaren svarar inte") && m.s.vald_niva() == -5);
    m.temp = -5; m.kor(120); KOLLA(m.logg("Temperaturgivaren svarar igen", 1));
  });
  test("två veckor utan nätverk: schemat går som vanligt", [] {
    Sim m; m.s.ha_ansluten = false; m.kor(14 * 86400 - 3600 * 8); KOLLA(m.starter[0] == 14 * 4 * 2 && m.s.lucka[0].oppningar == 56 && !m.s.larm() && m.s.uteblivna().empty());
    KOLLA(m.s.varning() == "Home Assistant är borta" && m.s.h.idag == 4 && m.s.h.uteblivna == 0); m.s.ha_ansluten = true; m.kor(5); KOLLA(m.logg("Home Assistant är tillbaka", 1) && m.s.varning().empty());
  });
  test("upprepade omstarter: ingen motor, inget tappat larm, räknas", [] {
    Sim m; m.kor(60); m.orsak = O_WATCHDOG; for (int i = 0; i < 30; i++) { m.omstart(7); m.kor(1 + i % 4); } KOLLA(m.starter[0] == 1 && m.s.lucka[0].larm == AVBRUTEN && m.s.h.ovantade == 30 && m.s.h.omstarter == 31);
    m.kor(130); KOLLA(m.s.varning() == "styrkortet startade om oväntat (watchdog, styrkortet hade hängt sig)"); m.s.kvittera(); KOLLA(m.s.varning().empty());
    Sim o; o.kor(400); for (int i = 0; i < 30; i++) { o.omstart(20); o.kor(5); } KOLLA(!o.s.larm() && o.starter[0] <= 2); o.kor(1500); KOLLA(o.pos[0] < .001 && !o.s.larm());  // ättiden räcker över omstarterna
    Sim s; s.klocka = 10 * 3600; for (int i = 0; i < 40; i++) { s.omstart(5); s.kor(2); } KOLLA(s.starter[0] == 0 && !s.s.larm());
  });
  test("körtider: median, gradvis trögare, plötsligt trögare", [] {
    Installning c; Lucka l; l.in = {false, true, true}; uint32_t ms = 0; uint32_t ep = 1800000000;
    auto kor = [&](float t) { l.in = {false, true, true}; l.ladda(SparadLucka{}, ms); l.manuell_oppna(ms, ep, c, true); for (int i = 0; i < 200 && !l.ut_oppna(); i++) l.tick(ms += 50, ep, c); l.in.stangd = false;
      uint32_t s = ms; while (ms - s < t * 1000) l.tick(ms += 50, ep, c); l.in.oppen = true; l.tick(ms += 50, ep, c); ms += 1300000; ep += 1300; };
    for (int i = 0; i < 10; i++) kor(100 + i % 3);
    KOLLA(l.kor[0].antal == 10 && std::fabs(l.median(0) - 101) < .3 && l.kor[0].normal > 1000 && !l.trog(c));
    kor(130); KOLLA(l.trog(c) && l.trog_text(c).find("senaste öppningen tog ovanligt lång tid") == 0 && std::fabs(l.median(0) - 101) < 1.1); kor(101); KOLLA(!l.trog(c));  // plötsligt, sedan bra
    for (int i = 0; i < 16; i++) kor(102 + i);
    KOLLA(l.trog(c)); printf("     %s\n", l.trog_text(c).c_str()); KOLLA(l.trog_text(c).find("% långsammare") != std::string::npos);  // gradvis
    l.normal_oppna = 112; KOLLA(!l.trog(c));  // ny normaltid sparad efter service
    Sim m; m.kor(1800); m.omstart(60); KOLLA(m.s.lucka[0].kor[0].antal == 1 && std::fabs(m.s.lucka[0].median(0) - 130) < .2);
  });
  test("utgångarna svarar inte: allt stoppas, larm, kvittering först när de svarar", [] {
    Sim m; m.kor(60); m.s.utgangar_ok = false; m.kor(1); KOLLA(m.s.lucka[0].larm == UTGANGSFEL && !m.s.i_rorelse() && !m.s.kvittera() && m.logg("utgångarna svarar inte", 1));
    m.s.utgangar_ok = true; m.kor(1); KOLLA(m.s.status(0) == "Utgångarna svarar igen, kvittera"); KOLLA(m.s.kvittera()); m.kor(600); KOLLA(m.starter[0] == 1);
    m.s.utgangar_ok = false; m.stopp_ok = false; m.kor(1); KOLLA(m.s.lucka[0].larm == NODSTOPP);
  });
  test("livstecken räknar bara när styrlogiken går", [] {
    Sim m; m.kor(300); KOLLA(m.s.livstecken == 5 || m.s.livstecken == 4); Styrning s; s.tick(600000, 1, 1); KOLLA(s.livstecken == 0);
  });
  test("systemstatus: startar, OK, varning, larm", [] {
    auto ar = [](const Sim &m, const char *t) { return std::string(m.s.systemstatus()) == t; };
    Styrning ny; KOLLA(std::string(ny.systemstatus()) == "Startar");
    Sim m; m.kor(5); KOLLA(ar(m, "OK")); m.kor(60); KOLLA(ar(m, "OK") && m.s.i_rorelse()); m.kor(1700); KOLLA(ar(m, "OK"));  // en vanlig utfodring är ingen varning
    m.s.service = true; m.kor(1); KOLLA(ar(m, "Varning")); m.s.service = false; m.kor(1); KOLLA(ar(m, "OK"));
    m.s.schema_pa = false; KOLLA(ar(m, "Varning")); m.s.fri_alla = true; KOLLA(ar(m, "OK")); m.s.fri_alla = false; m.s.schema_pa = true;
    m.fri[1] = false; m.kor(1); KOLLA(ar(m, "Varning")); m.fri[1] = true; m.kor(1); KOLLA(ar(m, "OK"));
    m.s.satt_tider(0, "fel"); KOLLA(ar(m, "Varning")); m.s.satt_tider(0, ""); KOLLA(ar(m, "OK"));
    m.s.ha_ansluten = false; m.kor(310); KOLLA(ar(m, "Varning")); m.stopp_ok = false; m.kor(1); KOLLA(ar(m, "Larm"));  // larm går före varning
    Sim h; h.kor(60); h.s.lucka[0].stopp(h.ms, h.ep(), h.s.c); h.s.kvittera(); h.kor(30); KOLLA(ar(h, "OK")); h.kor(40); KOLLA(ar(h, "Varning"));  // halvöppen i en minut
  });
  test("avbruten på vägen: går att köra för hand direkt, vila efter hel körning", [] {
    for (int stopp = 0; stopp < 2; stopp++) for (int hall = 0; hall < 2; hall++) {
      Sim m; m.kor(60); KOLLA(m.s.i_rorelse());
      if (stopp) m.s.stoppa_allt(m.ms, m.ep()); else { m.stopp_ok = false; m.kor(1); m.stopp_ok = true; m.kor(1); }
      if (!stopp) { m.s.oppna(0, m.ms, m.ep()); m.kor(10); KOLLA(!m.s.i_rorelse()); m.s.kvittera(); m.kor(30); KOLLA(!m.s.i_rorelse()); }  // kvittering startar inget
      if (hall) m.s.oppna(0, m.ms, m.ep()); else m.s.stang(0, m.ms, m.ep());
      m.kor(4); KOLLA(!m.s.lucka[0].ut_oppna() && !m.s.lucka[0].ut_stang()); m.kor(3); KOLLA(hall ? m.s.lucka[0].ut_oppna() : m.s.lucka[0].ut_stang());  // förvarning först
      m.kor(200); KOLLA(hall ? m.pos[0] > .99 : m.pos[0] < .01); KOLLA(!m.s.larm() && !m.s.lucka[1].i_rorelse());
      int n = m.starter[0]; if (hall) m.s.stang(0, m.ms, m.ep()); else m.s.oppna(0, m.ms, m.ep()); m.kor(30); KOLLA(m.starter[0] == n && m.s.status(0).find("vilar") != std::string::npos);  // framme: vilar
    }
  });
  test("återställ funktion: kör luckan till planerat läge efter kvittering", [] {
    auto tryck = [](Sim &m) { m.s.aterstall(m.ms, m.ep()); };
    // Nödstopp under öppningen, återställs under ättiden: öppnas klart och stängs sedan av sig själv.
    Sim a; a.kor(60); a.stopp_ok = false; a.kor(1); a.stopp_ok = true; a.kor(1); tryck(a); a.kor(10); KOLLA(!a.s.i_rorelse() && a.s.handelse.find("kvittera larmet först") != std::string::npos);
    a.s.kvittera(); a.kor(60); KOLLA(!a.s.i_rorelse()); tryck(a); KOLLA(a.logg("Lucka 1 återställs, ska vara öppen", 2)); a.kor(4); KOLLA(!a.s.lucka[0].ut_oppna()); a.kor(150); KOLLA(a.pos[0] > .999 && a.pos[1] > .999 && a.s.lucka[0].fas == OPPEN);
    a.kor(1700); KOLLA(a.pos[0] < .001 && a.pos[1] < .001 && !a.s.larm() && a.s.h.idag == 1);
    // Samma sak men ättiden har gått ut: stängs.
    Sim b; b.kor(60); b.s.stoppa_allt(b.ms, b.ep()); b.kor(1800); tryck(b); KOLLA(b.logg("Lucka 1 återställs, ska vara stängd", 2)); b.kor(100); KOLLA(b.pos[0] < .001 && !b.s.larm());
    tryck(b); KOLLA(b.s.handelse.find("står redan rätt") != std::string::npos); b.kor(20); KOLLA(!b.s.i_rorelse());
    // Fastfrusen vid stängning: öppen lucka med larm, isen tas bort, stängs.
    Sim f; f.kor(400); f.fast[0] = true; f.kor(1100); KOLLA(f.s.lucka[0].larm == SITTER_FAST && f.pos[0] > .999); f.fast[0] = false; f.s.kvittera(); f.kor(30); KOLLA(!f.s.i_rorelse()); tryck(f); f.kor(150); KOLLA(f.pos[0] < .001 && !f.s.larm());
    // Fastfrusen vid öppning, hästarna har inte fått mat: öppnas och räknas en gång.
    Sim o; o.fast[0] = o.fast[1] = true; o.kor(120); KOLLA(o.s.lucka[0].larm == SITTER_FAST && o.s.lucka[1].larm == SITTER_FAST); o.fast[0] = o.fast[1] = false; o.s.kvittera(); tryck(o); o.kor(150); KOLLA(o.pos[0] > .999 && o.s.h.idag == 1);
    // Larmet låg kvar sedan före utfodringstiden: utfodringen startar, och nästa hålls på avstånd.
    Sim l; l.stopp_ok = false; l.kor(200); l.stopp_ok = true; l.kor(1); l.s.kvittera(); tryck(l); l.kor(150); KOLLA(l.pos[0] > .999 && l.s.senaste_start > l.epoch - 200 && l.s.h.idag == 1);
    // Övertryckt under en vanlig utfodring, en lucka utanför schemat, påfyllningsläge, utan klocka.
    Sim v; v.kor(60); int n = v.starter[0]; tryck(v); v.kor(1800); KOLLA(v.starter[0] == n + 1 && v.pos[0] < .001);
    Sim d; d.kor(60); d.s.stoppa_allt(d.ms, d.ep()); d.s.deltar[1] = false; d.kor(1); tryck(d); d.kor(10); KOLLA(d.s.lucka[0].ut_oppna() && !d.s.lucka[1].i_rorelse());
    Sim p; p.kor(60); p.s.stoppa_allt(p.ms, p.ep()); p.s.service = true; p.kor(1); tryck(p); p.s.service = false; p.kor(60); KOLLA(!p.s.i_rorelse());
    Sim u; u.tid_ok = false; u.kor(5); u.s.oppna(0, u.ms, 0); u.kor(60); u.s.stoppa_allt(u.ms, 0); tryck(u); u.kor(20); KOLLA(!u.s.i_rorelse() && u.s.handelse.find("klockan är inte ställd") != std::string::npos);
    // Fri tillgång: halvöppen lucka öppnas direkt, utan vila.
    Sim r; r.klocka = 10 * 3600; r.s.fri_alla = true; r.kor(60); r.s.stoppa_allt(r.ms, r.ep()); r.kor(60); KOLLA(!r.s.i_rorelse()); tryck(r); r.kor(10); KOLLA(r.s.lucka[0].ut_oppna()); r.kor(150); KOLLA(r.pos[0] > .999);
    // Klämskyddet gäller, och ett strömavbrott direkt efter trycket startar inget av sig självt.
    Sim k; k.kor(60); k.s.stoppa_allt(k.ms, k.ep()); k.kor(1800); k.fri[0] = false; tryck(k); k.kor(30); KOLLA(!k.s.lucka[0].ut_stang()); k.fri[0] = true; k.kor(120); KOLLA(k.pos[0] < .001);
    Sim e; e.kor(60); e.s.stoppa_allt(e.ms, e.ep()); e.kor(5); tryck(e); e.kor(2); e.omstart(10); e.kor(60); KOLLA(!e.s.i_rorelse() && e.s.lucka[0].larm == AVBRUTEN);
  });
  test("givaren i skåpet: varning, logg och reserv för utetemperaturen", [] {
    Sim m; m.kor(200); KOLLA(m.s.varning().empty() && std::string(m.s.systemstatus()) == "OK" && std::string(m.s.temperaturkalla(m.ms)) == "Givaren ute");
    m.skap = 31; m.kor(5); KOLLA(m.s.varning() == "skåpet är varmt, 31 °C" && std::string(m.s.systemstatus()) == "Varning" && m.logg("Skåpet är varmt, 31 °C", 1));
    m.skap = 29.5; m.kor(5); KOLLA(!m.s.varning().empty()); m.skap = 27.5; m.kor(5); KOLLA(m.s.varning().empty() && m.logg("normal igen", 1));  // två graders marginal
    m.skap = -21; m.kor(5); KOLLA(m.s.varning() == "skåpet är kallt, -21 °C" && m.logg("Skåpet är kallt, −21 °C", 1)); m.skap = 5; m.kor(5);
    m.skap = NAN; m.kor(16 * 60); KOLLA(m.s.varning() == "givaren i skåpet svarar inte" && m.logg("Givaren i skåpet svarar inte")); m.skap = 4; m.kor(70); KOLLA(m.s.varning().empty());
    // Givaren ute borta: först medeltemperaturen, efter sex timmar skåpet, och utan skåp reservtemperaturen.
    Sim r; r.s.reservtemperatur = 10; r.s.satt_tider(5, "10:00"); r.kor(60); r.temp = NAN; r.skap = 3; r.kor(3600); KOLLA(std::string(r.s.temperaturkalla(r.ms)) == "Senaste medeltemperatur ute" && r.s.vald_niva() == -5);
    r.kor(6 * 3600); KOLLA(std::string(r.s.temperaturkalla(r.ms)) == "Givaren i skåpet" && r.s.vald_niva() == 5); r.skap = NAN; r.kor(1000); KOLLA(std::string(r.s.temperaturkalla(r.ms)) == "Reservtemperatur");
    for (float x : {-127.0f, 85.0f, 200.0f, NAN}) { Styrning s; s.satt_skapstemperatur(x, 1000); KOLLA(s.skap_fel(1000)); }
  });
  test("testläge: schemat står still, lampor och summer provas, luckor körs för hand", [] {
    Sim m; m.klocka = 6 * 3600 + 3500; m.kor(5); m.s.satt_testlage(true); m.kor(400); KOLLA(m.starter[0] == 0 && m.s.uteblivna().empty() && m.s.nasta(m.ms, 420) == "Testläge, schemat står still");
    KOLLA(std::string(m.s.systemstatus()) == "Varning" && m.s.varning() == "testläget är på, schemat står still" && std::string(m.s.ljus().lage) == "Testläge");
    auto l = m.s.ljus(); KOLLA(l.rod == Styrning::AV && l.gul == Styrning::AV && l.gron == Styrning::AV);
    KOLLA(m.s.testa_utgang(0)); l = m.s.ljus(); KOLLA(l.rod == Styrning::FAST && l.gul == Styrning::AV && l.gron == Styrning::AV && m.logg("Test: röd lampa", 1)); m.kor(6); KOLLA(m.s.ljus().rod == Styrning::AV);
    m.s.testa_utgang(4); l = m.s.ljus(); KOLLA(l.rod == Styrning::FAST && l.gul == Styrning::FAST && l.gron == Styrning::FAST);
    m.s.testa_utgang(3); KOLLA(m.s.summer(m.ms)); m.kor(1.5); KOLLA(!m.s.summer(m.ms));
    m.s.knapp_test(); KOLLA(m.logg("Knappen på skåpet trycktes", 1));
    m.s.oppna(0, m.ms, m.ep()); m.kor(3); KOLLA(m.s.ljus().gul == Styrning::BLINK); m.kor(150); KOLLA(m.pos[0] > .999 && m.starter[1] == 0);  // för hand, med förvarning
    m.fri[0] = false; m.s.stang(0, m.ms, m.ep()); m.kor(30); KOLLA(m.pos[0] > .999); m.fri[0] = true;  // klämskyddet gäller
    m.stopp_ok = false; m.kor(1); KOLLA(m.s.larm() && m.s.ljus().rod == Styrning::FAST); m.stopp_ok = true;  // larm syns även i testläget
    m.kor(2 * 3600); KOLLA(!m.s.testlage && m.logg("Testläge av"));  // stängs av sig självt
    Styrning s; KOLLA(!s.testa_utgang(0));  // inget utanför testläget
    Sim f; f.klocka = 10 * 3600; f.s.fri_alla = true; f.kor(200); KOLLA(f.pos[0] > .999); f.s.satt_testlage(true); f.kor(300); KOLLA(f.pos[0] > .999 && f.starter[0] == 1);  // står kvar
    Sim o; o.kor(60); o.s.satt_testlage(true); o.omstart(10); KOLLA(!o.s.testlage);
  });
  test("120 000 slumpade händelser: aldrig båda reläna, alltid vändpaus", [] {
    unsigned x = 12345;
    auto slump = [&](unsigned n) { x = x * 1103515245u + 12345u; return (x >> 16) % n; };
    for (int k = 0; k < 200; k++) {
      Sim m;
      m.pos[0] = slump(11) / 10.0; m.pos[1] = slump(11) / 10.0;
      m.s.c.vila_s = slump(2) ? 1200 : 1;  // kort vila ger många fler vändningar
      for (int j = 0; j < 600; j++) {
        int i = slump(2);
        switch (slump(11)) {
          case 10: m.s.fri_alla = !m.s.fri_alla; break;
          case 0: m.s.oppna(i, m.ms, m.ep()); break;
          case 1: m.s.stang(i, m.ms, m.ep()); break;
          case 2: m.s.lucka[i].stopp(m.ms, m.ep(), m.s.c); break;
          case 3: m.fri[i] = !m.fri[i]; break;
          case 4: m.stopp_ok = slump(4) != 0; break;
          case 5: m.s.kvittera(); break;
          case 6: m.s.service = slump(4) == 0; break;
          case 7: m.s.mata_nu(m.ms, m.ep()); break;
          case 8: m.fast[i] = slump(5) == 0; break;
          case 9: m.s.aterstall(m.ms, m.ep()); break;
          default: break;
        }
        m.kor(slump(3) ? slump(40) / 20.0 : slump(30));
      }
    }
    KOLLA(vandningar > 1000);
  });
  printf("%d vändningar, kortaste paus %u ms\n", vandningar, kortast);
  printf("%d kontroller, %d fel\n", antal, fel);
  return fel != 0;
}
