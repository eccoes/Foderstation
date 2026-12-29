"""Kör larm och notiser i ett riktigt Home Assistant utan styrkort.

pip install pytest-homeassistant-custom-component && pytest -o asyncio_mode=auto homeassistant/test
"""
import asyncio
import datetime
import pathlib

import yaml
from homeassistant.setup import async_setup_component
from homeassistant.util import dt as dt_util
from pytest_homeassistant_custom_component.common import async_fire_time_changed, async_mock_service

HA = pathlib.Path(__file__).parents[1]
LARM = 'binary_sensor.foderautomat_larm'
LIV = 'sensor.foderautomat_livstecken'
VARNING = 'sensor.foderautomat_varningstext'


class Rigg:
    def __init__(self, hass, freezer):
        self.hass, self.freezer = hass, freezer
        self.notiser = async_mock_service(hass, 'notify', 'mobile_app_min_telefon')

    async def starta(self, fil, **lagen):
        for e, v in lagen.items():
            self.hass.states.async_set(e.replace('__', '.'), v)
        a = yaml.safe_load((HA / fil).read_text(encoding='utf8'))
        assert await async_setup_component(self.hass, 'automation', {'automation': a})
        await self.hass.async_block_till_done()
        assert [x.state for x in self.hass.states.async_all('automation')] == ['on']

    async def snurra(self):
        for _ in range(60):
            await asyncio.sleep(0)

    async def satt(self, e, v):
        self.hass.states.async_set(e, v)
        await self.snurra()

    async def fram(self, s):
        self.freezer.tick(datetime.timedelta(seconds=s))
        async_fire_time_changed(self.hass, dt_util.utcnow())
        await self.snurra()


async def test_larm_upprepas_och_forsvinner(hass, freezer):
    r = Rigg(hass, freezer)
    n = r.notiser
    await r.starta('foderautomat_larm.yaml', **{
        'binary_sensor__foderautomat_larm': 'off', 'sensor__foderautomat_lucka_1_status': 'Larm: något är i vägen',
        'sensor__foderautomat_lucka_2_status': 'Stängd'})
    await r.satt(LARM, 'on')
    assert len(n) == 1 and n[0].data['data']['channel'] == 'alarm_stream' and 'något är i vägen' in n[0].data['message']
    await r.fram(601)
    assert len(n) == 2
    await r.satt('sensor.foderautomat_lucka_1_status', 'Öppnar')  # inget nytt larm, inget avbrott
    assert len(n) == 2
    await r.satt('sensor.foderautomat_lucka_2_status', 'Nödstopp intryckt')
    assert len(n) == 3 and 'Nödstopp intryckt' in n[-1].data['message']
    await r.fram(601)
    assert len(n) == 4
    await r.satt(LARM, 'off')
    assert n[-1].data['message'] == 'clear_notification'
    antal = len(n)
    await r.fram(1300)
    assert len(n) == antal


async def test_forlorad_kontakt(hass, freezer):
    r = Rigg(hass, freezer)
    n = r.notiser
    await r.starta('foderautomat_larm.yaml', binary_sensor__foderautomat_larm='off')
    await r.satt(LARM, 'unavailable')
    await r.fram(200)
    assert not n
    await r.fram(120)
    assert len(n) == 1 and 'svarar inte' in n[0].data['title']
    await r.satt(LARM, 'off')
    assert n[-1].data['message'] == 'clear_notification'


async def test_livstecknet_star_still(hass, freezer):
    r = Rigg(hass, freezer)
    n = r.notiser
    await r.starta('foderautomat_larm.yaml', binary_sensor__foderautomat_larm='off', binary_sensor__foderautomat_ansluten='on',
                   sensor__foderautomat_livstecken='1')
    for i in range(10):
        await r.fram(60)
        await r.satt(LIV, str(i + 2))
    assert not n
    for _ in range(4):
        await r.fram(60)
    assert not n
    for _ in range(3):
        await r.fram(60)
    assert len(n) == 1 and 'står still' in n[0].data['title']


async def test_notiser(hass, freezer):
    r = Rigg(hass, freezer)
    n = r.notiser
    pafyllning, trog = 'switch.foderautomat_pafyllningslage', 'binary_sensor.foderautomat_lucka_2_gar_trogt'
    utebliven, hoet = 'sensor.foderautomat_utebliven_utfodring', 'binary_sensor.foderautomat_dags_att_fylla_pa'
    await r.starta('foderautomat_notiser.yaml', switch__foderautomat_pafyllningslage='off', binary_sensor__foderautomat_lucka_2_gar_trogt='off',
                   sensor__foderautomat_utebliven_utfodring='unavailable', binary_sensor__foderautomat_dags_att_fylla_pa='off',
                   sensor__foderautomat_varningstext='Ingen')

    async def ny(text):
        ny.antal += 1
        assert len(n) == ny.antal and text in n[-1].data['message']
    ny.antal = 0
    await hass.services.async_call('automation', 'trigger', {'entity_id': 'automation.foderautomat_notiser_till_telefon', 'skip_condition': True}, blocking=True)
    await r.snurra()
    await ny('Provnotis')
    assert n[-1].data['data']['clickAction'] == '/dashboard-foderstation/oversikt'
    await r.satt(pafyllning, 'on')
    assert len(n) == ny.antal
    await r.fram(1801)
    await ny('Påfyllningsläget är fortfarande på')
    await r.satt(trog, 'on')
    await ny('Lucka 2 går långsammare')
    await r.satt(utebliven, 'Ingen')
    await r.satt(utebliven, 'kl. 07:00 för lucka 1')
    await ny('Utfodringen uteblev kl. 07:00 för lucka 1')
    await r.satt(utebliven, 'unavailable')
    await r.satt(utebliven, 'kl. 07:00 för lucka 1')
    assert len(n) == ny.antal
    await r.satt(utebliven, 'Ingen')
    await r.satt(hoet, 'on')
    await ny('fylla på')
    await r.satt(VARNING, 'inget giltigt schema finns')
    await r.fram(601)
    await ny('Inget giltigt schema')
    await r.satt(VARNING, 'styrkortet startade om oväntat (programfel)')
    await ny('startade om oväntat')
    await r.satt(VARNING, 'klockkretsen hade tappat tiden, kontrollera batteriet på kortet')
    await ny('Kontrollera batteriet')
    await r.satt(VARNING, 'skåpet är varmt, 31 °C')
    await ny('varmt i skåpet')
    await r.satt(VARNING, 'skåpet är kallt, -22 °C')
    await ny('kallt i skåpet')
