"use strict";
// The list on show with its keys, and the bar for what is playing right now

const lists = new StationLists();
let player = {}; // what the radio is playing, from /api/state
let busy = false; // a save is on its way: nothing can be changed meanwhile

function say(text, kind) {
  $("msg").textContent = text;
  $("msg").className = "msg" + (kind ? " " + kind : "");
}

/* ----- parts the lists below use as well ----- */

function toolButton(symbol, label, onClick) {
  const button = el("button", null, symbol);
  button.type = "button";
  button.title = label;
  button.setAttribute("aria-label", label);
  button.addEventListener("click", onClick);
  return button;
}

function fillSlots(select) {
  select.append(...Array.from({ length: SLOTS }, (_, i) => option(String(i), String(i + 1))));
}

// Puts an entry on a key of the list on show. what: its name for the message
function assign(slot, row, what) {
  if (busy || !lists.rows[slot]) return;
  lists.rows[slot] = row;
  say(`${what ? what + " auf" : "Auf"} Taste ${slot + 1} gelegt – noch nicht gespeichert.`);
  draw();
}

const STATE_AFTER_PLAY_MS = 600;

async function tryOut(fields, message) {
  try {
    await radio.playStation(fields);
    say(message);
    setTimeout(pollState, STATE_AFTER_PLAY_MS);
  } catch {
    say("Das Radio hat nicht geantwortet.", "bad");
  }
}

// A list of found stations, each with a key to listen and one to put it on a
// station key. The select box chooses which one that is.
class HitList {
  #list;
  #slot;

  constructor(listId, slotId) {
    this.#list = $(listId);
    this.#slot = $(slotId);
    fillSlots(this.#slot);
    this.#slot.addEventListener("change", () => {
      for (const button of this.#list.querySelectorAll(".put")) button.textContent = this.#slotLabel();
    });
  }

  // hits: [{title, meta, playLabel, playable, onPlay, onPut(slot)}], title is a text or an array of nodes
  draw(hits) {
    this.#list.replaceChildren(...hits.map((hit) => this.#item(hit)));
  }

  #slotLabel() {
    return `auf Taste ${Number(this.#slot.value) + 1}`;
  }

  #item({ title, meta, playLabel, playable = true, onPlay, onPut }) {
    const heading = el("b");
    heading.append(...[title].flat());
    const info = el("div");
    info.append(heading, el("small", null, meta));

    const play = toolButton("▶", playLabel, onPlay);
    play.disabled = !playable;
    const put = el("button", "put", this.#slotLabel());
    put.type = "button";
    put.disabled = busy;
    put.addEventListener("click", () => onPut(Number(this.#slot.value)));
    const tools = el("span", "tools");
    tools.append(play, put);

    const item = el("li");
    item.append(info, tools);
    return item;
  }
}

/* ----- the rows ----- */

function field(row, key, { className, label, maxLength, ...properties }) {
  const input = el("input", className);
  Object.assign(input, { type: "text", autocomplete: "off", spellcheck: false, maxLength, ...properties });
  input.value = row[key];
  input.setAttribute("aria-label", label);
  input.addEventListener("input", () => {
    row[key] = input.value;
    say("");
    check();
  });
  return input;
}

function rowFields(row, number) {
  if (!lists.isInternet) {
    const label = `Frequenz Taste ${number}`;
    return [
      field(row, "text", { className: "f", label, maxLength: 8, inputMode: "decimal" }),
      el("span", "unit", unitOf(lists.band)),
    ];
  }
  const url = { className: "url", label: `Adresse Taste ${number}`, maxLength: 400 };
  return [
    field(row, "name", { className: "name", label: `Name Taste ${number}`, maxLength: 60 }),
    field(row, "url", { ...url, inputMode: "url", placeholder: "http://…" }),
  ];
}

function rowItem(row, index) {
  const number = index + 1;
  const tools = el("span", "tools");
  tools.append(
    toolButton("▲", `Taste ${number} nach oben`, () => swap(index, index - 1)),
    toolButton("▼", `Taste ${number} nach unten`, () => swap(index, index + 1)),
    toolButton("▶", `Taste ${number} probehören`, () => playRow(index)),
  );
  const item = el("li");
  item.append(el("span", "num", String(number)), ...rowFields(row, number), tools, el("p", "err"));
  return item;
}

function swap(from, to) {
  const { rows } = lists;
  [rows[from], rows[to]] = [rows[to], rows[from]];
  say("");
  draw();
}

function playRow(index) {
  const row = lists.rows[index];
  if (lists.rowError(row) !== "") return;
  const entry = lists.isInternet
    ? { name: row.name.trim(), value: row.url.trim() }
    : { value: String(parseFrequency(row.text, lists.band)) };
  tryOut({ list: lists.current, ...entry }, `Spielt Taste ${index + 1} zur Probe.`);
}

function hintText() {
  if (lists.isInternet)
    return "Name und Adresse des Streams (MP3 oder AAC, kein HLS). Die Tasten 1 bis 8 am Radio rufen sie ab.";
  const { band } = lists;
  const range = `${formatFrequency(band.min, band)} bis ${frequencyWithUnit(band.max, band)}`;
  return `${tabName(lists.current)} von ${range}. Ein leeres Feld heißt: Taste nicht belegt.`;
}

function markTab() {
  for (const tab of $("tabs").children) tab.setAttribute("aria-selected", String(tab.dataset.list === lists.current));
}

function draw() {
  markTab();
  $("rows").className = "rows" + (lists.isInternet ? "" : " freq");
  $("hint").textContent = hintText();
  $("rows").replaceChildren(...lists.rows.map(rowItem));
  $("find").hidden = !lists.isInternet || !lists.loaded;
  drawBandScan();
  check();
  drawNow();
}

function checkRow(item, index) {
  const row = lists.rows[index];
  const error = lists.rowError(row);
  item.querySelector(".err").textContent = error;
  for (const input of item.querySelectorAll("input")) {
    input.classList.toggle("bad", error !== "");
    input.disabled = busy;
  }
  const [up, down, play] = item.querySelector(".tools").children;
  up.disabled = busy || index === 0;
  down.disabled = busy || index === lists.rows.length - 1;
  play.disabled = busy || error !== "" || lists.isUnused(row);
}

// Marks wrong rows and sets the buttons, without touching what is being typed
function check() {
  [...$("rows").children].forEach(checkRow);
  $("nowset").disabled = busy;
  for (const button of document.querySelectorAll(".hits .put")) button.disabled = busy;

  const dirty = lists.isDirty();
  $("discard").disabled = busy || !dirty;
  $("save").disabled = busy || !dirty || lists.hasErrors();
}

/* ----- what is playing right now ----- */

// It as {label, text, row}, or null if it does not belong into the list on show
function playingNow() {
  if (!lists.loaded) return null;
  if (lists.isInternet) {
    if (player.type !== "inet" || !player.url) return null;
    return {
      label: "Gerade läuft:",
      text: player.station || player.url,
      row: { name: (player.station || "").trim(), url: player.url },
    };
  }
  if (player.type !== "tuner" || player.band !== lists.current || !player.frequency) return null;
  return {
    label: "Gerade eingestellt:",
    text: frequencyWithUnit(player.frequency, lists.band),
    row: { text: formatFrequency(player.frequency, lists.band) },
  };
}

function drawNow() {
  const playing = playingNow();
  $("now").hidden = !playing;
  if (!playing) return;
  $("nowlabel").textContent = playing.label;
  $("nowtext").textContent = playing.text;
}

function assignPlaying() {
  const playing = playingNow();
  if (!playing) return;
  const slot = Number($("nowslot").value);
  if (playing.row.name === "") playing.row.name = `Station ${slot + 1}`;
  assign(slot, playing.row);
}

/* ----- saving ----- */

const SAVE_FIRST_CHECK_MS = 250;
const SAVE_NEXT_CHECK_MS = 400;
const SAVE_CHECKS = 5;

const pause = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

function sendError(error, refused) {
  if (!(error instanceof HttpError)) return "Keine Verbindung zum Radio.";
  return error.status === 503 ? "Das Radio ist beschäftigt, bitte noch einmal versuchen." : refused;
}

// The radio stores the list in its main loop a moment after it has answered.
// Returns what went wrong, "" for nothing.
async function confirmSaved(wanted) {
  let problem = "";
  for (let i = 0; i < SAVE_CHECKS; i++) {
    await pause(i === 0 ? SAVE_FIRST_CHECK_MS : SAVE_NEXT_CHECK_MS);
    try {
      const stored = await radio.getStations();
      if (StationLists.usable(stored)) lists.update(stored);
      if (!lists.isDirty() && lists.toJson() === wanted) return "";
      problem = "Das Radio hat die Liste nicht übernommen.";
    } catch {
      problem = "Keine Verbindung zum Radio – ob gespeichert wurde, ist unklar.";
    }
  }
  return problem;
}

async function saveAndConfirm(wanted) {
  try {
    await radio.saveStations(lists.current, wanted);
  } catch (error) {
    return sendError(error, "Das Radio hat die Liste abgelehnt.");
  }
  return confirmSaved(wanted);
}

async function save() {
  if (busy || lists.hasErrors() || !lists.isDirty()) return;
  busy = true;
  check();
  say("Speichert …");

  const problem = await saveAndConfirm(lists.toJson());
  busy = false;
  if (!problem) lists.reset();
  draw();
  say(problem || "Gespeichert.", problem ? "bad" : "good");
}

/* ----- building the page and its events ----- */

function chooseList(id) {
  if (id === lists.current || busy) return;
  const question = `Die Änderungen an „${tabName(lists.current)}“ sind nicht gespeichert. Verwerfen?`;
  if (lists.isDirty() && !confirm(question)) return;
  say("");
  lists.show(id);
  if (lists.loaded) draw();
  else markTab();
}

function tabButton({ id, name }) {
  const button = el("button", null, name);
  button.setAttribute("role", "tab");
  button.dataset.list = id;
  button.addEventListener("click", () => chooseList(id));
  return button;
}

function buildEditor() {
  $("tabs").append(...TABS.map(tabButton));
  fillSlots($("nowslot"));
  $("nowset").addEventListener("click", assignPlaying);
  $("save").addEventListener("click", save);
  $("discard").addEventListener("click", () => {
    lists.reset();
    say("");
    draw();
  });
  window.addEventListener("beforeunload", (event) => {
    if (!lists.isDirty()) return;
    event.preventDefault();
    event.returnValue = ""; // older browsers only ask because of this
  });
}
