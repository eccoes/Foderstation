// Schemakort för foderautomaten. Läggs i /config/www och läses in som JavaScript-modul, se esphome/README.md.
// Kortet läser och ändrar bara foderautomatens egna inställningar. Schemat körs i styrkortet.
const GRADER = [-25, -20, -15, -10, -5, 0, 5, 10, 15, 20];
const MAX_TIDER = 11; // textfältet i styrkortet rymmer 80 tecken

const STIL = `
:host { --fs-fri: #1b5e20; --fs-blå: var(--fs-farg, #01579b); display: block; }
ha-card { padding: 16px; display: flex; flex-direction: column; gap: 14px; color: var(--primary-text-color); }
h2 { margin: 0; line-height: 1.3; font-size: 18px; font-weight: 600; }
.rad { display: flex; align-items: center; justify-content: space-between; gap: 12px; }
.text { font-size: 14px; line-height: 1.4; color: var(--secondary-text-color); }
.alla { border: 1px solid var(--divider-color); border-radius: 12px; padding: 12px 14px; }
.alla.pa { border-color: var(--fs-fri); background: color-mix(in srgb, var(--fs-fri) 14%, transparent); }
.alla > div { display: flex; flex-direction: column; gap: 3px; }
button { font: inherit; color: inherit; background: transparent; border: 1px solid var(--divider-color); border-radius: 10px; min-width: 44px; height: 44px; padding: 0 12px; cursor: pointer; }
button:focus-visible, input:focus-visible { outline: 3px solid var(--primary-color); outline-offset: 2px; }
button:disabled, input:disabled { opacity: .5; cursor: default; }
.alla > button { min-width: 64px; flex: none; }
.pa > button { background: var(--fs-fri); border-color: var(--fs-fri); color: #fff; font-weight: 600; }
.linje { display: flex; flex-direction: column; gap: 2px; }
.skala, .niva { display: flex; align-items: center; gap: 10px; padding: 0 8px; }
.skala { font-size: 12px; color: var(--secondary-text-color); }
.skala > span:nth-child(2) { flex: 1; display: flex; justify-content: space-between; }
.niva { width: 100%; box-sizing: border-box; border: 2px solid transparent; text-align: left; }
.niva[aria-pressed=true] { border-color: var(--fs-blå); background: color-mix(in srgb, var(--fs-blå) 12%, transparent); }
.namn { width: 58px; flex: none; font-weight: 600; white-space: nowrap; }
.nu .namn::after { content: "●"; color: #2e7d32; font-size: 11px; margin-left: 4px; vertical-align: 2px; }
.min { width: 54px; flex: none; text-align: right; font-size: 14px; color: var(--secondary-text-color); }
.stapel { flex: 1; position: relative; height: 18px; border-radius: 5px; overflow: hidden; background: var(--divider-color); font-size: 12px; line-height: 18px; }
.stapel i { position: absolute; top: 0; bottom: 0; border-radius: 3px; background: var(--fs-blå); }
.stapel span { position: absolute; left: 8px; color: var(--primary-text-color); }
.stapel.fri { background: var(--fs-fri); color: #fff; text-align: center; }
.pausad .linje { opacity: .55; }
.ruta { border-top: 1px solid var(--divider-color); padding-top: 14px; display: flex; flex-direction: column; gap: 12px; }
.bricka { background: #c8e6c9; color: #12401a; border-radius: 99px; padding: 4px 12px; font-size: 14px; }
.val { display: flex; gap: 8px; }
.val button { flex: 1; border-width: 2px; }
.val button[aria-pressed=true] { border-color: var(--fs-blå); background: color-mix(in srgb, var(--fs-blå) 12%, transparent); font-weight: 600; }
.val button.f[aria-pressed=true] { border-color: var(--fs-fri); background: color-mix(in srgb, var(--fs-fri) 14%, transparent); }
.tider { display: flex; flex-wrap: wrap; gap: 10px; }
.tid { display: flex; gap: 4px; }
.tid button { padding: 0; font-size: 20px; }
input { font: inherit; font-weight: 500; height: 44px; box-sizing: border-box; padding: 0 8px; width: 76px; text-align: center; color: inherit; background: transparent; border: 1px solid var(--divider-color); border-radius: 10px; }
.ny { border-style: dashed; border-color: var(--fs-blå); }
.steg { display: flex; align-items: center; gap: 8px; }
.steg b { min-width: 70px; text-align: center; }
.steg button { font-size: 20px; padding: 0; }
.fel { color: var(--error-color, #b71c1c); font-weight: 500; }
`;

const minuter = (t) => { const m = /^([01]?\d|2[0-3])(?:[:.]([0-5]\d))?$/.exec(t); return m ? m[1] * 60 + Number(m[2] || 0) : null; };
// Det man skriver: 7, 730, 0730, 7:30 eller 7.30.
const inmatad = (t) => { const x = t.trim(); const m = /^(\d{1,2})(\d{2})$/.exec(x); return minuter(m ? `${m[1]}:${m[2]}` : x); };
const klocka = (m) => `${String(Math.floor(m / 60) % 24).padStart(2, '0')}:${String(m % 60).padStart(2, '0')}`;
const grad = (g) => `${g < 0 ? '−' + -g : g}°`;

function el(tagg, egenskaper = {}, ...barn) {
  const e = document.createElement(tagg);
  for (const [k, v] of Object.entries(egenskaper)) {
    if (k === 'klass') e.className = v;
    else if (k.startsWith('aria-')) e.setAttribute(k, v);
    else if (k === 'style') Object.assign(e.style, v);
    else e[k] = v;
  }
  e.append(...barn.filter((b) => b !== null && b !== undefined));
  return e;
}

class FoderschemaCard extends HTMLElement {
  setConfig(config) {
    this._p = config.prefix || 'foderautomat';
    this._vald = null;
    this._nyckel = null;
  }
  getCardSize() { return 12; }
  getGridOptions() { return { columns: 'full', min_columns: 6 }; }
  static getStubConfig() { return {}; }

  _id(doman, g, slut) { return `${doman}.${this._p}_schema_${g < 0 ? 'minus_' + -g : g}_grader_${slut}`; }
  _s(id) { return this._hass.states[id]?.state; }
  _entiteter() {
    return [`switch.${this._p}_fri_tillgang`, `switch.${this._p}_schema_aktivt`, `sensor.${this._p}_aktivt_schema`, `sensor.${this._p}_schemakontroll`,
      ...GRADER.flatMap((g) => [this._id('text', g, 'tider'), this._id('number', g, 'attid'), this._id('switch', g, 'fri_tillgang')])];
  }

  set hass(hass) {
    this._hass = hass;
    const nyckel = JSON.stringify(this._entiteter().map((id) => this._s(id)));
    if (nyckel === this._nyckel) return;
    this._nyckel = nyckel;
    this._rita();
  }

  _niva(g) {
    const text = this._s(this._id('text', g, 'tider'));
    const ok = text !== undefined && text !== 'unavailable';
    const delar = ok && text !== 'unknown' ? text.split(/[,; ]+/).filter(Boolean) : [];
    const tider = delar.map(minuter);
    const ogiltig = tider.includes(null);
    return { g, ok, ogiltig, tider: ogiltig ? [] : [...new Set(tider)].sort((a, b) => a - b), attid: Number(this._s(this._id('number', g, 'attid'))) || 20, fri: this._s(this._id('switch', g, 'fri_tillgang')) === 'on' };
  }

  async _kalla(doman, tjanst, data) {
    this._fel = null;
    try {
      await this._hass.callService(doman, tjanst, data);
    } catch (e) {
      this._fel = `Det gick inte att spara: ${e.message || e}`;
    }
    this._rita(); // visar sparade värden igen om något nekades
  }
  _spara(g, tider) { return this._kalla('text', 'set_value', { entity_id: this._id('text', g, 'tider'), value: [...new Set(tider)].sort((a, b) => a - b).map(klocka).join(', ') }); }

  // Ny tid hamnar mitt i den längsta luckan mellan två utfodringar.
  _forslag(t) {
    if (!t.length) return 420;
    let bast = [0, 0];
    t.forEach((x, i) => { const langd = (i + 1 < t.length ? t[i + 1] : t[0] + 1440) - x; if (langd > bast[0]) bast = [langd, x]; });
    return (Math.round((bast[1] + bast[0] / 2) / 30) * 30) % 1440;
  }

  _rita() {
    if (!this._hass) return;
    if (!this.shadowRoot) {
      this.attachShadow({ mode: 'open' });
      this.shadowRoot.addEventListener('pointerdown', () => { this._nere = true; });
      for (const h of ['pointerup', 'pointercancel']) window.addEventListener(h, () => { if (this._nere) setTimeout(() => { this._nere = false; this._rita(); }, 0); });
    }
    const rot = this.shadowRoot;
    // Rita inte om medan någon skriver en tid eller håller på att trycka på en knapp.
    if (this._nere || rot.activeElement?.tagName === 'INPUT') return;
    const fokus = rot.activeElement?.dataset?.f;
    const N = GRADER.map((g) => this._niva(g));
    const kontroll = this._s(`sensor.${this._p}_schemakontroll`) || '';
    const felFor = (g) => kontroll.split('; ').find((d) => d.startsWith(`${g} °C: `))?.slice(`${g} °C: `.length);
    const anvands = N.filter((n) => n.fri || (n.tider.length && !felFor(n.g)));
    const alla = this._s(`switch.${this._p}_fri_tillgang`) === 'on';
    const schemaPa = this._s(`switch.${this._p}_schema_aktivt`) === 'on';
    const m = /^(-?\d+) °C/.exec(this._s(`sensor.${this._p}_aktivt_schema`) || '');
    const nu = m && !alla ? Number(m[1]) : null;
    if (this._vald === null) this._vald = nu ?? -5;
    const v = N.find((n) => n.g === this._vald);
    const kort = el('ha-card', { klass: alla ? 'pausad' : '' });

    if (N.every((n) => !n.ok)) {
      kort.append(el('h2', { textContent: 'Schema' }), el('div', { klass: 'text', textContent: 'Ingen kontakt med foderautomaten. Schemat fortsätter i styrkortet.' }));
    } else {
      kort.append(el('div', { klass: `rad alla${alla ? ' pa' : ''}` },
        el('div', {}, el('h2', { textContent: 'Fri tillgång vid alla temperaturer' }),
          el('span', { klass: 'text', textContent: alla ? 'Luckorna står öppna dygnet runt. Schemat nedan är pausat.' : 'Slå på för att pausa schemat och ha öppet dygnet runt.' })),
        this._knapp('alla', alla ? 'På' : 'Av', () => {
          const fraga = alla ? 'Stäng av fri tillgång? Luckorna följer schemat igen och kan stängas strax.' : 'Slå på fri tillgång? Luckorna öppnas strax och står öppna tills du stänger av det.';
          if (confirm(fraga)) this._kalla('switch', alla ? 'turn_off' : 'turn_on', { entity_id: `switch.${this._p}_fri_tillgang` });
        }, { 'aria-pressed': alla, 'aria-label': 'Fri tillgång vid alla temperaturer' })));
      if (!schemaPa && !alla) kort.append(el('div', { klass: 'fel', textContent: 'Schemat är avstängt. Inget händer förrän Schema aktivt är på.' }));

      const linje = el('div', { klass: 'linje' }, el('div', { klass: 'skala', 'aria-hidden': true }, el('span', { klass: 'namn', textContent: 'Ute' }),
        el('span', {}, ...['00', '06', '12', '18', '24'].map((x) => el('span', { textContent: x }))), el('span', { klass: 'min', textContent: 'Ättid' })));
      for (const n of N) {
        const granne = [...anvands].sort((a, b) => Math.abs(a.g - n.g) - Math.abs(b.g - n.g) || a.g - b.g)[0];
        const fel = !n.fri && (felFor(n.g) || (n.ogiltig ? 'ogiltig tid' : null));
        const stapel = el('span', { klass: `stapel${n.fri ? ' fri' : ''}` });
        if (n.fri) stapel.textContent = 'Fri tillgång';
        else if (fel) stapel.append(el('span', { klass: 'fel', textContent: 'Fel i tiderna, används inte' }));
        else if (!n.tider.length) stapel.append(el('span', { textContent: granne ? `Som ${grad(granne.g)}` : 'Inga tider' }));
        else n.tider.forEach((t) => stapel.append(el('i', { style: { left: `${t / 14.4}%`, width: `${Math.max(n.attid / 14.4, 1.6)}%` } })));
        const rad = this._knapp(`n${n.g}`, '', () => { this._vald = n.g; this._fel = null; this._rita(); }, { 'aria-pressed': n.g === this._vald });
        rad.className = `niva${n.g === nu ? ' nu' : ''}`;
        rad.setAttribute('aria-label', `${grad(n.g)}${n.g === nu ? ', gäller nu' : ''}: ${n.fri ? 'fri tillgång' : fel ? 'fel i tiderna' : n.tider.length ? `${n.tider.map(klocka).join(', ')}, ${n.attid} minuter` : granne ? `som ${grad(granne.g)}` : 'inga tider'}`);
        rad.append(el('span', { klass: 'namn', textContent: (n.g === -25 ? '≤ ' : n.g === 20 ? '≥ ' : '') + grad(n.g) }), stapel,
          el('span', { klass: 'min', textContent: n.fri ? 'Dygnet' : n.tider.length ? `${n.attid} min` : '–' }));
        linje.append(rad);
      }
      kort.append(linje, this._redigera(v, nu, !v.fri && (felFor(v.g) || (v.ogiltig ? 'ogiltig tid' : null)), anvands));
    }
    rot.replaceChildren(el('style', { textContent: STIL }), kort);
    if (fokus) rot.querySelector(`[data-f="${CSS.escape(fokus)}"]`)?.focus();
  }

  _knapp(f, text, tryck, attr = {}) {
    const b = el('button', { type: 'button', textContent: text, onclick: tryck, ...attr });
    b.dataset.f = f;
    return b;
  }

  _redigera(v, nu, fel, anvands) {
    const ruta = el('div', { klass: 'ruta' }, el('div', { klass: 'rad' },
      el('h2', { textContent: `Vid ${grad(v.g)}${v.g === -25 ? ' och kallare' : v.g === 20 ? ' och varmare' : ''}` }), v.g === nu ? el('span', { klass: 'bricka', textContent: 'Gäller nu' }) : null));
    const satt = (pa) => { if (pa !== v.fri) this._kalla('switch', pa ? 'turn_on' : 'turn_off', { entity_id: this._id('switch', v.g, 'fri_tillgang') }); };
    const fri = this._knapp('fri', 'Fri tillgång', () => satt(true), { 'aria-pressed': v.fri });
    fri.className = 'f';
    ruta.append(el('div', { klass: 'val' }, this._knapp('tider', 'Bestämda tider', () => satt(false), { 'aria-pressed': !v.fri }), fri));
    if (v.fri) {
      ruta.append(el('div', { klass: 'text', textContent: 'Luckorna står öppna dygnet runt, så hästarna äter när de vill. De stängs när temperaturen når ett schema med bestämda tider, men aldrig på natten.' }));
    } else {
      const tider = el('div', { klass: 'tider' });
      v.tider.forEach((t, i) => {
        const falt = el('input', { type: 'text', inputMode: 'numeric', maxLength: 5, autocomplete: 'off', value: klocka(t), 'aria-label': `Utfodring ${i + 1}` });
        falt.onfocus = () => falt.select();
        falt.onkeydown = (e) => { if (e.key === 'Enter') falt.blur(); };
        falt.onblur = () => {
          const ny = inmatad(falt.value);
          if (ny !== null && ny !== t) this._spara(v.g, this._niva(v.g).tider.map((x) => (x === t ? ny : x)));
          else setTimeout(() => this._rita(), 0);
        };
        tider.append(el('span', { klass: 'tid' }, falt, this._knapp(`x${i}`, '×', () => this._spara(v.g, this._niva(v.g).tider.filter((x) => x !== t)), { 'aria-label': `Ta bort ${klocka(t)}` })));
      });
      const lagg = this._knapp('ny', '+ Lägg till tid', () => { const t = this._niva(v.g).tider; this._spara(v.g, [...t, this._forslag(t)]); }, { disabled: v.tider.length >= MAX_TIDER });
      lagg.className = 'ny';
      tider.append(lagg);
      ruta.append(tider);
      if (v.tider.length) {
        const andra = (d) => this._kalla('number', 'set_value', { entity_id: this._id('number', v.g, 'attid'), value: Math.min(240, Math.max(20, v.attid + d)) });
        ruta.append(el('div', { klass: 'rad' }, el('span', { textContent: 'Luckan är öppen' }), el('div', { klass: 'steg' },
          this._knapp('minska', '−', () => andra(-5), { disabled: v.attid <= 20, 'aria-label': 'Minska ättiden' }), el('b', { textContent: `${v.attid} min` }),
          this._knapp('oka', '+', () => andra(5), { disabled: v.attid >= 240, 'aria-label': 'Öka ättiden' }))));
      } else if (!fel) {
        const granne = [...anvands].sort((a, b) => Math.abs(a.g - v.g) - Math.abs(b.g - v.g) || a.g - b.g)[0];
        ruta.append(el('div', { klass: 'text', textContent: granne ? `Inga egna tider. Schemat för ${grad(granne.g)} används.` : 'Inga tider är inlagda.' }));
      }
      if (fel) ruta.append(el('div', { klass: 'fel', textContent: `Schemat används inte: ${fel}.` }));
    }
    if (this._fel) ruta.append(el('div', { klass: 'fel', textContent: this._fel }));
    return ruta;
  }
}

if (!customElements.get('foderschema-card')) {
  customElements.define('foderschema-card', FoderschemaCard);
  window.customCards = window.customCards || [];
  window.customCards.push({ type: 'foderschema-card', name: 'Foderschema', description: 'Scheman och fri tillgång för foderautomaten' });
}

// Händelseloggen på diagnostiksidan. Hämtas ur styrkortet, så den innehåller även det som hände utan nätverk.
const LOGGSTIL = `
:host { display: block; }
ha-card { padding: 4px 0; color: var(--primary-text-color); }
ol { list-style: none; margin: 0; padding: 0; }
li { display: flex; gap: 12px; padding: 8px 16px; font-size: 14px; line-height: 1.4; border-top: 1px solid var(--divider-color); }
li:first-child { border-top: 0; }
time { width: 92px; flex: none; color: var(--secondary-text-color); font-variant-numeric: tabular-nums; }
.larm { font-weight: 600; }
.larm::before { content: "⚠ "; }
p { margin: 0; padding: 12px 16px; font-size: 14px; color: var(--secondary-text-color); }
`;

class FoderloggCard extends HTMLElement {
  setConfig(config) { this._antal = Math.min(50, Math.max(1, Number(config.antal) || 20)); this._prefix = config.prefix || 'foderautomat'; }
  getCardSize() { return 8; }
  getGridOptions() { return { columns: 12, min_columns: 6 }; }

  set hass(hass) {
    this._hass = hass;
    // Ny hämtning när något har hänt, och varje minut tack vare livstecknet.
    const nyckel = ['sensor.X_senaste_handelse', 'sensor.X_livstecken', 'sensor.X_driftlage', 'binary_sensor.X_ansluten', 'binary_sensor.X_larm']
      .map((e) => hass.states[e.replace('X', this._prefix)]).map((s) => `${s?.state}${s?.last_changed}`).join();
    if (nyckel === this._nyckel) return;
    this._nyckel = nyckel;
    clearTimeout(this._vanta);
    this._vanta = setTimeout(() => this._hamta(), 300);
  }

  async _hamta() {
    const nr = this._nr = (this._nr || 0) + 1;
    try {
      const svar = await this._hass.callService('esphome', `${this._prefix}_handelselogg`, { antal: this._antal }, undefined, false, true);
      if (nr === this._nr) this._rita(svar.response.handelser || []);
    } catch (e) {
      if (nr === this._nr) this._rita(null);
    }
  }

  _rita(handelser) {
    const rot = this.shadowRoot || this.attachShadow({ mode: 'open' });
    const kort = document.createElement('ha-card');
    const zon = this._hass.config.time_zone;
    const dag = (d) => d.toLocaleDateString('sv-SE', { timeZone: zon });
    const tid = (t) => {
      if (!t) return 'Okänd tid';
      const d = new Date(t * 1000);
      const kl = d.toLocaleTimeString('sv-SE', { timeZone: zon, hour: '2-digit', minute: '2-digit' });
      return dag(d) === dag(new Date()) ? kl : `${d.toLocaleDateString('sv-SE', { timeZone: zon, day: 'numeric', month: 'short' })} ${kl}`;
    };
    if (handelser?.length) {
      kort.append(el('ol', {}, ...handelser.map((h) => el('li', {}, el('time', { textContent: tid(h.tid) }), el('span', { klass: h.larm ? 'larm' : '', textContent: h.text })))));
    } else {
      kort.append(el('p', { textContent: handelser ? 'Inget har hänt än.' : 'Händelseloggen kan inte hämtas just nu.' }));
    }
    rot.replaceChildren(el('style', { textContent: LOGGSTIL }), kort);
  }
}

if (!customElements.get('foderlogg-card')) {
  customElements.define('foderlogg-card', FoderloggCard);
  window.customCards = window.customCards || [];
  window.customCards.push({ type: 'foderlogg-card', name: 'Foderlogg', description: 'De senaste händelserna i foderautomaten' });
}
