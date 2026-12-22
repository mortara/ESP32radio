"use strict";
// The preset lists: what the radio has stored, and the working copy of the one on show

const SLOTS = 8;
const INTERNET = "inet";
const TABS = [
  { id: INTERNET, name: "Internet" },
  { id: "UKW", name: "UKW" },
  { id: "MW", name: "MW" },
  { id: "LW", name: "LW" },
  { id: "SW1", name: "KW 1" },
  { id: "SW2", name: "KW 2" },
  { id: "SW3", name: "KW 3" },
];

function tabName(id) {
  return TABS.find((tab) => tab.id === id).name;
}

/* ----- frequencies: the radio counts FM in 10 kHz and everything else in kHz ----- */

function formatFrequency(value, band) {
  if (!value) return "";
  return band.fm ? decimal(value / 100, 2) : String(value);
}

function unitOf(band) {
  return band.fm ? "MHz" : "kHz";
}

function frequencyWithUnit(value, band) {
  return formatFrequency(value, band) + " " + unitOf(band);
}

// 0 = not used, NaN = not a frequency
function parseFrequency(text, band) {
  const number = text.trim().replace(",", ".");
  if (number === "") return 0;
  const pattern = band.fm ? /^\d{1,3}(\.\d{1,2})?$/ : /^\d{1,5}$/;
  if (!pattern.test(number)) return NaN;
  return band.fm ? Math.round(parseFloat(number) * 100) : parseInt(number, 10);
}

/* ----- the rules, the radio checks the same ones again (radio_logic/stations.hpp) ----- */
// Each returns what is wrong, or "" if nothing is

const MAX_NAME_CHARS = 40;
const MAX_URL_BYTES = 250;

/* eslint-disable no-control-regex */
function nameError(name) {
  if (name === "") return "Name fehlt";
  if ([...name].length > MAX_NAME_CHARS) return `Name zu lang (höchstens ${MAX_NAME_CHARS} Zeichen)`;
  if (/[\u0000-\u001f\u007f]/.test(name)) return "Name enthält unzulässige Zeichen";
  return "";
}

function urlError(url) {
  if (!/^https?:\/\/./.test(url)) return "Adresse muss mit http:// oder https:// beginnen";
  if (/[\u0000-\u0020\u007f]/.test(url)) return "Adresse darf keine Leerzeichen enthalten";
  if (new TextEncoder().encode(url).length > MAX_URL_BYTES)
    return `Adresse zu lang (höchstens ${MAX_URL_BYTES} Zeichen)`;
  return "";
}

// A name the radio accepts, "" if nothing is left of it
function cleanName(text) {
  const clean = String(text || "")
    .replace(/[\u0000-\u001f\u007f]/g, " ")
    .replace(/\s+/g, " ")
    .trim();
  return [...clean].slice(0, MAX_NAME_CHARS).join("").trim();
}
/* eslint-enable no-control-regex */

function frequencyError(text, band) {
  const value = parseFrequency(text, band);
  if (isNaN(value)) return "Keine gültige Frequenz";
  if (value !== 0 && (value < band.min || value > band.max))
    return `Außerhalb des Bands (${formatFrequency(band.min, band)}–${frequencyWithUnit(band.max, band)})`;
  return "";
}

/* ----- the lists ----- */

class StationLists {
  current = INTERNET; // the list on show
  rows = []; // working copy of it: internet {name, url}, band {text}
  #stored = null; // from the radio: {inet: [{name, url}], bands: [{id, fm, min, max, presets, catalog}], scan}

  static usable(lists) {
    return (
      Array.isArray(lists?.inet) && lists.inet.length === SLOTS && Array.isArray(lists.bands) && lists.bands.length > 0
    );
  }

  get loaded() {
    return this.#stored !== null;
  }

  get isInternet() {
    return this.current === INTERNET;
  }

  // The band on show, undefined for the internet stations
  get band() {
    return this.#stored?.bands.find((band) => band.id === this.current);
  }

  get scan() {
    return this.#stored?.scan || { state: "idle", band: "", stations: [] };
  }

  show(id) {
    this.current = id;
    if (this.loaded) this.reset();
  }

  // Throws the changes away
  reset() {
    this.rows = this.isInternet
      ? this.#stored.inet.map(({ name, url }) => ({ name, url }))
      : this.band.presets.map((value) => ({ text: formatFrequency(value, this.band) }));
  }

  // Takes over what the radio has. The working copy survives while it has changes.
  // True if there is another one now.
  update(lists) {
    const keep = this.isDirty();
    const before = this.loaded ? this.#storedText() : null;
    this.#stored = lists;
    if (!this.isInternet && !this.band) this.current = INTERNET;
    if (keep || this.#storedText() === before) return false;
    this.reset();
    return true;
  }

  rowError(row) {
    if (this.isInternet) return nameError(row.name.trim()) || urlError(row.url.trim());
    return frequencyError(row.text, this.band);
  }

  isUnused(row) {
    return !this.isInternet && parseFrequency(row.text, this.band) === 0;
  }

  hasErrors() {
    return this.rows.some((row) => this.rowError(row) !== "");
  }

  // The working copy as JSON, as the radio wants to have it
  toJson() {
    return JSON.stringify(
      this.isInternet
        ? this.rows.map(StationLists.#trimmed)
        : this.rows.map((row) => parseFrequency(row.text, this.band)),
    );
  }

  // A stored entry that breaks the rules (it may come from the station search) is not a change
  isDirty() {
    return this.loaded && this.toJson() !== this.#storedText();
  }

  static #trimmed({ name, url }) {
    return { name: String(name).trim(), url: String(url).trim() };
  }

  #storedText() {
    return JSON.stringify(this.isInternet ? this.#stored.inet.map(StationLists.#trimmed) : this.band.presets);
  }
}
