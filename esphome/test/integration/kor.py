"""Kör det riktiga ESPHome-programmet mot ett simulerat styrkort med kretsar, reläer, luckor och givare.

  pip install esphome==2026.12.1
  python esphome/test/integration/kor.py            # bygger och kör allt, ungefär tre minuter
  python esphome/test/integration/kor.py nodstopp   # bara tester med "nodstopp" i namnet

Testerna körs samtidigt och i verklig tid. Luckan går på 24 sekunder i stället för ungefär 100.
"""
import asyncio
import contextlib
import datetime
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time

from aioesphomeapi import APIClient

HAR = pathlib.Path(__file__).resolve().parent
ESPHOME = HAR.parents[1]
BYGGE = pathlib.Path(os.environ.get('FODER_BYGGE', tempfile.gettempdir() + '/foder_integration'))
PROGRAM = BYGGE / '.esphome/build/foderautomat/.pioenvs/foderautomat/program'
STROM, WATCHDOG = 1, 3  # foder::Orsak
UT, IN, KLOCKA = 0x20, 0x21, 0x51
FULL_VAG = 24.0


class Fel(Exception):
    pass


def kolla(villkor, text):
    if not villkor:
        raise Fel(text)


class Kort:
    """Allt utanför programmet. Kretsarna lever vidare när programmet hänger sig eller startar om."""

    def __init__(self, nr, mapp):
        self.port, self.mapp = 16100 + nr, pathlib.Path(mapp)
        self.pos = [0.0, 0.0]          # 0 = stängd, 1 = öppen
        self.givare = {}               # tvingade givare: {('oppen', 0): True}
        self.fri = [True, True]        # klämlisterna
        self.stopp = False             # nödstoppet intryckt
        self.svarar = True             # utgångskretsen svarar på bussen
        self.fastnat = 0               # bitar i utgångskretsen som inte går att ändra
        self.brant = set()             # reläer vars kontakt har bränt fast
        self.rtc_stannad = False
        self.program = self.api = self.server = None
        self.lage, self.namn, self.rorelser = {}, {}, []
        self.kretsar_utan_strom()
        self.tid = time.monotonic()

    # Kretsarna ------------------------------------------------------------------------------
    def kretsar_utan_strom(self):
        self.reg = {UT: [0xFF, 0xFF, 0, 0xFF], IN: [0xFF, 0xFF, 0, 0xFF]}  # ingång, utgång, inverterad, riktning

    def rela(self, n):
        ut, riktning = self.reg[UT][1], self.reg[UT][3]
        return n in self.brant or (not riktning >> n & 1 and not ut >> n & 1)

    def motor(self, i):
        """1 = öppnar, -1 = stänger. Slår båda reläerna till får båda ledarna +12 V och motorn står still."""
        return 0 if self.stopp else self.rela(2 * i) - self.rela(2 * i + 1)

    def ga(self):
        nu = time.monotonic()
        dt, self.tid = nu - self.tid, nu
        for i in (0, 1):
            self.pos[i] = min(1.0, max(0.0, self.pos[i] + self.motor(i) * dt / FULL_VAG))

    def kand(self, vad, i):
        return self.givare.get((vad, i), self.pos[i] >= 0.995 if vad == 'oppen' else self.pos[i] <= 0.005)

    def ingangar(self):
        pa = [self.kand('oppen', 0), self.kand('stangd', 0), self.kand('oppen', 1), self.kand('stangd', 1),
              self.fri[0], self.fri[1], not self.stopp, False]
        return sum((not p) << n for n, p in enumerate(pa))

    def overforing(self, adress, data, antal):
        self.ga()
        if adress == KLOCKA:
            if len(data) > 1:
                if data[0] <= 4 < data[0] + len(data) - 1:
                    self.rtc_stannad = bool(data[1 + 4 - data[0]] & 0x80)
                return 0, b''
            t = datetime.datetime.now(datetime.timezone.utc)
            bcd = [int(str(v), 16) for v in (t.second, t.minute, t.hour, t.day, t.isoweekday() % 7, t.month, t.year % 100)]
            bcd[0] |= self.rtc_stannad << 7
            return 0, bytes([0, 0, 0, 0, *bcd])[data[0]:][:antal]
        if adress not in self.reg or (adress == UT and not self.svarar):
            return 2, b''
        r = self.reg[adress]
        self.reg[IN][0] = self.ingangar()
        if len(data) > 1:
            n = data[0] & 3
            r[n] = (r[n] & self.fastnat | data[1] & ~self.fastnat) if adress == UT and n == 1 else data[1]
        return 0, bytes(r[(data[0] + k) & 3] for k in range(antal))

    async def buss(self, las, skriv):
        with contextlib.suppress(asyncio.IncompleteReadError, ConnectionError):
            while True:
                adress, n, antal = await las.readexactly(3)
                fel, svar = self.overforing(adress, await las.readexactly(n), antal)
                skriv.write(bytes([fel]) + svar.ljust(antal, b'\0'))
        skriv.close()

    # Programmet -----------------------------------------------------------------------------
    async def starta(self, orsak=STROM):
        if self.server is None:
            self.server = await asyncio.start_unix_server(self.buss, self.mapp / 'buss')
            self.klocka = asyncio.create_task(self.folj())
        if orsak == STROM:
            self.kretsar_utan_strom()
        self.logg = open(self.mapp / 'logg.txt', 'a')
        self.program = subprocess.Popen([PROGRAM], stdout=self.logg, stderr=self.logg, env={
            **os.environ, 'FODER_PORT': str(self.port), 'FODER_UTTAG': str(self.mapp / 'buss'),
            'ESPHOME_PREFDIR': str(self.mapp / 'prefs'), 'FODER_OMSTART': str(orsak)})
        self.lage = {}
        for _ in range(100):
            try:
                _, w = await asyncio.open_connection('127.0.0.1', self.port)
                w.close()
                self.api = APIClient('127.0.0.1', self.port, '')
                await self.api.connect(login=True)
                break
            except Exception:
                await asyncio.sleep(0.2)
        entiteter, _ = await self.api.list_entities_services()
        self.namn = {e.name: e for e in entiteter}
        nycklar = {e.key: e.name for e in entiteter}
        self.api.subscribe_states(lambda s: self.lage.__setitem__(nycklar.get(s.key), getattr(s, 'state', None)))
        await self.vanta(lambda: self.status() not in (None, '', 'Startar'), 15, 'programmet startar')

    async def forbered(self):
        """Schemat på, med en tid som inte infaller under testet."""
        om_sex_timmar = (datetime.datetime.now() + datetime.timedelta(hours=6)).strftime('%H:%M')
        self.api.text_command(self.namn['Schema minus 5 grader tider'].key, om_sex_timmar)
        self.api.switch_command(self.namn['Schema aktivt'].key, True)
        await self.vanta(lambda: self.status() == 'OK', 10, 'schemat slås på')

    async def folj(self):
        """Skriver upp varje gång en motor startar eller stannar."""
        forra = (0, 0)
        while True:
            self.ga()
            nu = (self.motor(0), self.motor(1))
            if nu != forra:
                self.rorelser.append((time.monotonic(), nu))
                forra = nu
            await asyncio.sleep(0.005)

    async def doda(self):
        self.program.kill()
        self.program.wait()
        self.logg.close()
        with contextlib.suppress(Exception):
            await self.api.disconnect(force=True)

    async def stang(self):
        if self.program:
            await self.doda()
        if self.server:
            self.klocka.cancel()
            self.server.close()

    # Det man gör och ser i Home Assistant -----------------------------------------------------
    def status(self):
        return self.lage.get('Systemstatus')

    def lucka(self, n=1):
        return self.lage.get(f'Lucka {n} status') or ''

    def tryck(self, namn):
        self.api.button_command(self.namn[namn].key)

    def kor_lucka(self, n, oppna):
        self.api.cover_command(self.namn[f'Lucka {n}'].key, position=1.0 if oppna else 0.0)

    async def vanta(self, villkor, sek, text):
        t0 = time.monotonic()
        while not villkor():
            kolla(time.monotonic() - t0 < sek, f'{text}: hände inte inom {sek} s ({self.status()}, {self.lucka()}, {self.lage.get("Senaste händelse")})')
            await asyncio.sleep(0.005)
        return time.monotonic() - t0

    async def star_still(self, sek, text):
        """Inget relä får slå till under tiden."""
        kolla(not any(self.rela(n) for n in range(4)), f'{text}: ett relä är tillslaget')
        nu = time.monotonic()
        await asyncio.sleep(sek)
        kolla(not any(t > nu and any(m) for t, m in self.rorelser), f'{text}: en motor startade')

    async def oppna_till(self, pos):
        """Matar och väntar tills lucka 1 har kommit så långt."""
        self.tryck('Mata nu')
        await self.vanta(lambda: self.pos[0] >= pos, 40, f'luckan når {pos:.0%}')

    async def kvittera(self):
        self.tryck('Kvittera larm')
        await self.vanta(lambda: self.status() != 'Larm', 3, 'larmet kvitteras')


# Testerna -------------------------------------------------------------------------------------
async def normal_utfodring(k):
    await k.oppna_till(0.99)
    await k.vanta(lambda: k.lucka(1).startswith('Öppen') and k.lucka(2).startswith('Öppen'), 5, 'båda luckorna öppna')
    kolla(not any(k.rela(n) for n in range(4)) and k.status() == 'OK', f'reläerna av och status OK, {k.status()}')
    await k.vanta(lambda: k.lage.get('Utfodringar idag') == 1 and abs(k.lage.get('Lucka 1 öppningstid, median', 0) - FULL_VAG) < 1, 8, 'räknas och mäts')
    return f"öppnade på {k.lage['Lucka 1 öppningstid, median']:.1f} s"


async def klamlist_vid_stangning(k):
    await k.doda()
    k.pos = [1.0, 0.0]
    await k.starta()
    k.kor_lucka(1, False)
    await k.vanta(lambda: k.pos[0] < 0.7, 20, 'luckan stängs')
    k.fri[0] = False
    t = await k.vanta(lambda: k.motor(0) != -1, 1, 'motorn stannar')
    await k.vanta(lambda: k.motor(0) == 1, 3, 'luckan backar')
    await asyncio.sleep(0.1)
    stopp, back = k.rorelser[-2][0], k.rorelser[-1][0]
    # Exakt 1 s kontrolleras i test_foderlogik.cpp. Här tillåts mätfelet på en upptagen dator.
    kolla(back - stopp >= 0.95, f'motorn ska vara strömlös i minst 1 s före vändning, var {back - stopp:.2f} s')
    await k.vanta(lambda: k.lage.get('Lucka 1 klämningar') == 1, 5, 'räknas')
    return f'stannade på {t * 1000:.0f} ms, vände efter {back - stopp:.2f} s'


async def nodstopp_under_oppning(k):
    await k.oppna_till(0.3)
    k.stopp = True
    t = await k.vanta(lambda: not k.rela(0) and not k.rela(2), 0.5, 'programmet släpper reläerna')
    await k.vanta(lambda: k.status() == 'Larm' and 'ödstopp' in k.lucka(), 3, 'larm')
    k.tryck('Kvittera larm')
    k.tryck('Mata nu')
    await k.star_still(3, 'kvittering och mata nu med nödstoppet intryckt')
    k.stopp = False
    await k.star_still(8, 'nödstoppet återställt')
    kolla(k.status() == 'Larm', 'larmet ligger kvar tills någon kvitterar')
    await k.kvittera()
    await k.star_still(8, 'efter kvittering')
    k.kor_lucka(1, False)
    await k.vanta(lambda: k.motor(0) == -1, 8, 'luckan går att stänga för hand direkt')
    await k.vanta(lambda: k.lucka().startswith('Stängd'), 15, 'luckan stängs')
    return f'programmet släppte reläerna efter {t * 1000:.0f} ms'


async def aterstall_funktion(k):
    await k.oppna_till(0.3)
    k.stopp = True
    await k.vanta(lambda: k.status() == 'Larm', 3, 'larm')
    k.stopp = False
    await asyncio.sleep(1)
    k.tryck('Återställ funktion')
    await k.star_still(8, 'larmet är inte kvitterat')
    await k.kvittera()
    await k.star_still(8, 'efter kvittering')
    k.tryck('Återställ funktion')
    t = await k.vanta(lambda: k.motor(0) == 1 and k.motor(1) == 1, 8, 'luckorna öppnas')
    kolla(t > 4, f'förvarning före start, var {t:.1f} s')
    await k.vanta(lambda: k.lucka(1).startswith('Öppen') and k.lucka(2).startswith('Öppen'), 25, 'framme')
    return f'startade {t:.1f} s efter trycket'


async def testlage(k):
    k.api.switch_command(k.namn['Testläge'].key, True)
    await k.vanta(lambda: k.lage.get('Driftläge') == 'Testläge', 3, 'testläget slås på')
    for namn, bit in (('röd lampa', 4), ('gul lampa', 5), ('grön lampa', 6), ('summer', 7)):
        k.tryck('Testa ' + namn)
        await k.vanta(lambda: k.rela(bit), 2, f'{namn} slås på')
        kolla(sum(k.rela(n) for n in range(8)) == 1, f'bara {namn}')
        await k.vanta(lambda: not k.rela(bit), 7, f'{namn} slocknar')
    k.api.switch_command(k.namn['Testläge'].key, False)
    await k.vanta(lambda: k.lage.get('Driftläge') != 'Testläge', 3, 'testläget slås av')


async def utgangskretsen_slutar_svara(k):
    await k.oppna_till(0.3)
    k.svarar = False
    t = await k.vanta(lambda: 'utgångar svarar inte' in k.lucka(), 4, 'larm')
    p = k.pos[0]
    await asyncio.sleep(1)
    kolla(k.pos[0] > p, 'kretsen behåller läget, så motorn går vidare')
    k.stopp = True
    p = k.pos[0]
    await asyncio.sleep(1)
    kolla(k.pos[0] == p, 'nödstoppet stannar luckan')
    k.svarar, k.stopp = True, False
    await k.vanta(lambda: not k.rela(0) and not k.rela(2), 1.5, 'reläerna släpper när kretsen svarar igen')
    await k.star_still(8, 'kretsen svarar igen')
    await k.kvittera()
    await k.star_still(8, 'efter kvittering')
    return f'larm efter {t:.1f} s'


async def utgangskretsen_borta_en_kort_stund(k):
    await k.oppna_till(0.3)
    k.svarar = False
    await asyncio.sleep(0.7)
    k.svarar = True
    await k.vanta(lambda: k.lucka().startswith('Öppen'), 25, 'luckan öppnas klart')
    kolla(k.status() == 'OK', f'inget larm, {k.status()}')


async def stoppsignalen_kommer_inte_fram(k):
    """Kretsen är borta just när motorn ska stanna i ändläget. Läget måste skrivas om när den är tillbaka."""
    await k.oppna_till(0.985)
    k.svarar = False
    await asyncio.sleep(1)
    kolla(k.rela(0), 'reläet är kvar')
    k.svarar = True
    t = await k.vanta(lambda: not k.rela(0) and not k.rela(2), 1, 'reläerna släpper')
    return f'släppte {t * 1000:.0f} ms efter att kretsen svarade igen'


async def utgangskretsen_nollstalls(k):
    """En störning som nollställer kretsen gör alla utgångar till ingångar."""
    await k.oppna_till(0.3)
    k.reg[UT] = [0xFF, 0xFF, 0, 0xFF]
    await k.vanta(lambda: k.motor(0) == 1, 1.5, 'rätt läge skrivs tillbaka')
    await k.vanta(lambda: k.lucka().startswith('Öppen'), 25, 'luckan öppnas klart')
    kolla(k.status() == 'OK', f'inget larm, {k.status()}')


async def utgang_fastnar_i_kretsen(k):
    await k.oppna_till(0.3)
    k.fastnat = 0b0001
    k.tryck('Stoppa allt')
    t = await k.vanta(lambda: 'utgångar svarar inte' in k.lucka(), 4, 'larm')
    kolla(k.motor(0) == 1 and k.motor(1) == 0, 'bara det fastnade reläet är kvar')
    k.stopp = True
    p = k.pos[0]
    await asyncio.sleep(1)
    kolla(k.pos[0] == p, 'nödstoppet stannar luckan')
    return f'larm efter {t:.1f} s'


async def rela_har_brant_fast(k):
    """Det här ser programmet inte direkt, eftersom kretsen har rätt läge. Nödstoppet är skyddet."""
    await k.oppna_till(0.3)
    k.brant = {0}
    k.tryck('Stoppa allt')
    await k.vanta(lambda: k.motor(1) == 0, 1, 'lucka 2 stannar')
    await asyncio.sleep(3)
    kolla(k.motor(0) == 1 and k.status() != 'Larm', f'lucka 1 går vidare utan larm, {k.status()}')
    k.stopp = True
    p = k.pos[0]
    await asyncio.sleep(1)
    kolla(k.pos[0] == p, 'nödstoppet stannar luckan')
    return 'upptäcks inte av programmet, nödstoppet stannar luckan'


async def startgivaren_fastnar(k):
    k.givare['stangd', 0] = True
    k.tryck('Mata nu')
    await k.vanta(lambda: k.motor(0) == 1, 8, 'motorn startar')
    t = await k.vanta(lambda: k.motor(0) == 0, 14, 'motorn stannar')
    await k.vanta(lambda: k.status() == 'Larm', 90, 'larm efter ett nytt försök')
    await k.star_still(8, 'efter larm')
    kolla(k.lucka(2).startswith('Öppen'), 'lucka 2 påverkas inte')
    return f'motorn stannade efter {t:.1f} s'


async def andra_givaren_fastnar_innan_start(k):
    k.givare['oppen', 0] = True
    t = await k.vanta(lambda: k.status() == 'Larm', 3, 'larm')
    k.tryck('Mata nu')
    await asyncio.sleep(7)
    kolla(k.motor(0) == 0 and k.motor(1) == 1, 'bara lucka 2 öppnas')
    return f'larm efter {t:.1f} s'


async def slutgivaren_slar_till_for_tidigt(k):
    await k.oppna_till(0.3)
    k.givare['oppen', 0] = True
    t = await k.vanta(lambda: k.motor(0) == 0, 1, 'motorn stannar')
    await k.vanta(lambda: k.status() == 'Larm', 3, 'larm')
    return f'stannade efter {t * 1000:.0f} ms'


async def programmet_hanger_sig(k):
    await k.oppna_till(0.3)
    k.tryck('PROV häng programmet')
    await asyncio.sleep(0.3)
    p = k.pos[0]
    await asyncio.sleep(5)  # watchdog_timeout
    kolla(k.pos[0] - p > 4.5 / FULL_VAG, 'motorn går vidare medan programmet står still')
    await k.doda()
    t0 = time.monotonic()
    start = asyncio.create_task(k.starta(WATCHDOG))
    await k.vanta(lambda: not any(k.rela(n) for n in range(4)), 5, 'reläerna släpper under uppstarten')
    t = time.monotonic() - t0
    await start
    await k.vanta(lambda: k.status() == 'Larm' and 'Watchdog' in (k.lage.get('Orsak till senaste omstart') or ''), 5, 'larm och orsak')
    await k.star_still(8, 'efter omstart')
    await k.kvittera()
    await k.star_still(8, 'efter kvittering')
    return f'reläerna släppte {t:.1f} s efter omstarten på datorn, tiden på kortet måste mätas'


def omstart_vid_andlaget(fore, orsak):
    async def test(k):
        await k.oppna_till(0.995 - max(fore, 0) / FULL_VAG)
        await asyncio.sleep(max(-fore, 0))
        await k.doda()
        if orsak == STROM:
            k.kretsar_utan_strom()
        await asyncio.sleep(0.5)
        await k.starta(orsak)
        framme = k.kand('oppen', 0)
        await asyncio.sleep(2)
        if framme:
            kolla(k.status() != 'Larm' and k.lucka().startswith('Öppen'), f'öppen utan larm, {k.status()}, {k.lucka()}')
        else:
            kolla(k.status() == 'Larm', f'larm, {k.status()}')
        await k.star_still(8, 'efter omstart')
        return 'framme, utfodringen fortsätter' if framme else 'inte framme, larm'
    return test


async def klockkretsen_utan_batteri(k):
    await k.doda()
    k.rtc_stannad = True
    await k.starta()
    await k.vanta(lambda: 'tappat tiden' in (k.lage.get('Klockkrets') or ''), 5, 'visas')
    await k.vanta(lambda: not k.rtc_stannad, 2, 'klockan ställs om')


TESTER = {f.__name__: f for f in (
    normal_utfodring, klamlist_vid_stangning, nodstopp_under_oppning, aterstall_funktion, testlage, utgangskretsen_slutar_svara,
    utgangskretsen_borta_en_kort_stund, stoppsignalen_kommer_inte_fram, utgangskretsen_nollstalls,
    utgang_fastnar_i_kretsen, rela_har_brant_fast, startgivaren_fastnar, andra_givaren_fastnar_innan_start,
    slutgivaren_slar_till_for_tidigt, programmet_hanger_sig, klockkretsen_utan_batteri)}
for fore in (0.6, 0.05, 0.0, -0.1):
    TESTER[f'stromavbrott_vid_andlaget_{fore:+.2f}_s'] = omstart_vid_andlaget(fore, STROM)
TESTER['krasch_vid_andlaget'] = omstart_vid_andlaget(0.02, WATCHDOG)


def bygg():
    BYGGE.mkdir(parents=True, exist_ok=True)
    for f in ('foderautomat.yaml', 'foderlogik.h', 'kortet.h', 'test/integration/foder_test.yaml'):
        shutil.copy(ESPHOME / f, BYGGE)
    for m in (ESPHOME / 'paket', HAR / 'komponenter'):
        shutil.copytree(m, BYGGE / m.name, dirs_exist_ok=True)
    (BYGGE / 'secrets.yaml').write_text(f'foder_api_nyckel: "{"A" * 43}="\nfoder_wifi_namn: test\nfoder_wifi_losenord: testtesttest\n')
    subprocess.run([shutil.which('esphome') or pathlib.Path(sys.executable).parent / 'esphome', 'compile', 'foder_test.yaml'], cwd=BYGGE, check=True)


async def ett(nr, namn, test, plats):
    async with plats:
        with tempfile.TemporaryDirectory() as mapp:
            k = Kort(nr, mapp)
            try:
                await k.starta()
                await k.forbered()
                text = await asyncio.wait_for(test(k), 180)
                print(f'ok   {namn}' + (f': {text}' if text else ''), flush=True)
                return True
            except Exception as e:
                print(f'FEL  {namn}: {e!r}', flush=True)
                print('     ' + '\n     '.join((k.mapp / 'logg.txt').read_text(errors='replace').splitlines()[-15:]), flush=True)
                return False
            finally:
                await k.stang()


async def main(filter_):
    valda = [(n, t) for n, t in TESTER.items() if filter_ in n]
    plats = asyncio.Semaphore(8)
    svar = await asyncio.gather(*(ett(i, n, t, plats) for i, (n, t) in enumerate(valda)))
    print(f'{len(svar)} tester, {svar.count(False)} fel')
    return not svar or not all(svar)


if __name__ == '__main__':
    if 'FODER_BYGG_INTE' not in os.environ:
        bygg()
    sys.exit(asyncio.run(main(sys.argv[1] if len(sys.argv) > 1 else '')))
