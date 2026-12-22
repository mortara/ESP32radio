"use strict";
// Station search: the browser asks the free catalogue radio-browser.info itself

// prettier-ignore
const COUNTRIES = [
  ["", "Alle Länder"], ["DE", "Deutschland"], ["AT", "Österreich"], ["CH", "Schweiz"], ["FR", "Frankreich"],
  ["IT", "Italien"], ["ES", "Spanien"], ["NL", "Niederlande"], ["BE", "Belgien"], ["DK", "Dänemark"],
  ["SE", "Schweden"], ["NO", "Norwegen"], ["PL", "Polen"], ["CZ", "Tschechien"], ["GB", "Großbritannien"],
  ["IE", "Irland"], ["US", "USA"], ["CA", "Kanada"], ["AU", "Australien"],
];
// prettier-ignore
const GENRES = [
  ["", "Alle Genres"], ["pop", "Pop"], ["rock", "Rock"], ["news", "Nachrichten"], ["talk", "Wort"],
  ["culture", "Kultur"], ["classical", "Klassik"], ["jazz", "Jazz"], ["oldies", "Oldies"], ["80s", "80er"],
  ["90s", "90er"], ["schlager", "Schlager"], ["electronic", "Elektronisch"], ["dance", "Dance"],
  ["hiphop", "Hip-Hop"], ["metal", "Metal"], ["country", "Country"], ["chillout", "Chillout"], ["children", "Kinder"],
];

/* ----- the catalogue ----- */

const CATALOG_HOSTS = ["de1", "de2", "fi1"];
const CATALOG_TIMEOUT_MS = 15000;
let catalogHost = 0; // the one that has answered last

// Asks one server after the other until one answers
async function askCatalog(query) {
  let lastError;
  for (let i = 0; i < CATALOG_HOSTS.length; i++) {
    const host = (catalogHost + i) % CATALOG_HOSTS.length;
    const url = `https://${CATALOG_HOSTS[host]}.api.radio-browser.info/json/stations/search?${query}`;
    try {
      const stations = await getJson(url, {}, CATALOG_TIMEOUT_MS);
      if (!Array.isArray(stations)) throw new Error("not a list");
      catalogHost = host;
      return stations;
    } catch (error) {
      lastError = error;
    }
  }
  throw lastError;
}

function describeStation({ countrycode, bitrate, tags }, codec) {
  const firstTags = String(tags || "")
    .split(",")
    .map((tag) => tag.trim())
    .filter(Boolean)
    .slice(0, 3);
  return [
    String(countrycode || "").toUpperCase(),
    codec + (bitrate > 0 ? ` ${bitrate} kbit/s` : ""),
    firstTags.join(", "),
  ]
    .filter(Boolean)
    .join(" · ");
}

// Only what the radio can play and the page would accept, null for anything else
function playableStation(station) {
  const url = String(station.url_resolved || station.url || "").trim();
  const name = cleanName(station.name);
  const codec = String(station.codec || "").toUpperCase();
  const isPlaylist = /\.(m3u8?|pls|asx)([?#]|$)/i.test(url);

  if (station.hls || !["MP3", "AAC", "AAC+"].includes(codec) || isPlaylist) return null;
  if (nameError(name) || urlError(url)) return null;
  return { name, url, meta: describeStation(station, codec) };
}

/* ----- the search ----- */

class StationSearch {
  static PAGE_SIZE = 40;
  static MAX_EMPTY_PAGES = 3;

  hits = [];
  state = "idle"; // idle, loading, done, failed
  atEnd = true;
  #query = "";
  #offset = 0;
  #serial = 0; // a newer search makes the answer to an older one worthless
  #onChange;

  constructor(onChange) {
    this.#onChange = onChange;
  }

  start({ name, country, genre }) {
    const query = new URLSearchParams({
      limit: String(StationSearch.PAGE_SIZE),
      hidebroken: "true",
      order: "clickcount",
      reverse: "true",
    });
    if (name) query.set("name", name);
    if (country) query.set("countrycode", country);
    if (genre) query.set("tag", genre);

    this.#query = query.toString();
    this.#offset = 0;
    this.hits = [];
    this.atEnd = false;
    return this.more();
  }

  async more() {
    const serial = ++this.#serial;
    this.#change("loading");
    try {
      if (await this.#loadHits(serial)) this.#change("done");
    } catch {
      if (serial === this.#serial) this.#change("failed");
    }
  }

  #change(state) {
    this.state = state;
    this.#onChange();
  }

  // A page may have nothing playable: looks a little further before giving up.
  // False if a newer search has taken over.
  async #loadHits(serial) {
    const before = this.hits.length;
    for (let page = 0; page <= StationSearch.MAX_EMPTY_PAGES; page++) {
      const stations = await askCatalog(`${this.#query}&offset=${this.#offset}`);
      if (serial !== this.#serial) return false;
      this.#offset += StationSearch.PAGE_SIZE;
      this.atEnd = stations.length < StationSearch.PAGE_SIZE;
      this.#add(stations);
      if (this.hits.length > before || this.atEnd) break;
    }
    return true;
  }

  #add(stations) {
    const known = new Set(this.hits.map((hit) => hit.url));
    for (const hit of stations.map(playableStation)) {
      if (!hit || known.has(hit.url)) continue;
      known.add(hit.url);
      this.hits.push(hit);
    }
  }
}

/* ----- drawing ----- */

let search;
let searchHits;

function searchNote({ state, hits, atEnd }) {
  if (state === "loading") return "Sucht …";
  if (state === "failed")
    return "Der Senderkatalog ist nicht erreichbar. Die Suche braucht Internetzugang in diesem Browser.";
  if (state === "idle")
    return (
      "Ohne Suchwort erscheinen die beliebtesten Sender. " +
      "Die Suche fragt den freien Katalog radio-browser.info direkt aus diesem Browser ab."
    );
  if (!hits.length) return "Keine spielbaren Sender gefunden.";
  return `${hits.length} Sender, die beliebtesten zuerst.` + (atEnd ? "" : " Es gibt weitere.");
}

function searchHit({ name, url, meta }) {
  return {
    title: name,
    meta,
    playLabel: name + " probehören",
    onPlay: () => tryOut({ list: INTERNET, name, value: url }, `Spielt „${name}“ zur Probe.`),
    onPut: (slot) => assign(slot, { name, url }, `„${name}“`),
  };
}

function drawSearch() {
  const { hits, state, atEnd } = search;
  searchHits.draw(hits.map(searchHit));
  $("findslotbox").hidden = !hits.length;
  $("findmore").hidden = !hits.length || atEnd || state === "failed";
  $("findmore").disabled = $("findstart").disabled = state === "loading";
  $("findnote").textContent = searchNote(search);
}

function buildFinder() {
  search = new StationSearch(drawSearch);
  searchHits = new HitList("hits", "findslot");
  $("findcountry").append(...COUNTRIES.map(([code, name]) => option(code, name)));
  $("findcountry").value = "DE";
  $("findgenre").append(...GENRES.map(([tag, name]) => option(tag, name)));

  $("findform").addEventListener("submit", (event) => {
    event.preventDefault();
    search.start({ name: $("findname").value.trim(), country: $("findcountry").value, genre: $("findgenre").value });
  });
  $("findmore").addEventListener("click", () => search.more());
  drawSearch();
}
