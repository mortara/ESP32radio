"use strict";
// The radio's front: draws what /api/state says and sends the keys as commands

const POLL_MS = 600;
const POLL_AFTER_COMMAND_MS = 180; // the main loop needs a moment to carry it out
const LOST_AFTER_FAILURES = 3;
const PRESET_COUNT = 8;

// Name, command, and the name as it is printed on the front of the RS 555
const INPUTS = [
  { name: "LW", command: "a", print: "lw" },
  { name: "MW", command: "b", print: "mw" },
  { name: "KW 1", command: "c", print: "sw 1" },
  { name: "KW 2", command: "d", print: "sw 2" },
  { name: "KW 3", command: "e", print: "sw 3" },
  { name: "UKW", command: "f", print: "fm" },
  { name: "AUX", command: "g", print: "aux" },
  { name: "NET", command: "h", print: "net" },
];

const FLAGS = [
  { id: "fm", name: "UKW" },
  { id: "am", name: "AM" },
  { id: "net", name: "NET" },
  { id: "aux", name: "AUX" },
  { id: "seek", name: "SUCHE" },
  { id: "rds", name: "RDS" },
  { id: "stereo", name: "STEREO" },
  { id: "wifi", name: "WLAN" },
  { id: "mqtt", name: "MQTT" },
  { id: "mute", name: "STUMM", className: "red" },
];

// The keys below the scale do something else while a stream is on
const TUNING_CAPTIONS = {
  tuner: { tunelegend: "Abstimmung", capseek: "Suchlauf", capfine: "Fein", capcoarse: "Grob", capstop: "Stopp" },
  inet: { tunelegend: "Sendersuche", capseek: "Sender", capfine: "Genre", capcoarse: "Land", capstop: "Suche" },
};

const radio = DEMO ? new DemoRadio() : new HttpRadio();
const matrix = new DotMatrix($("matrix"));
const scale = new TuningScale((frequency) => send({ a: "tune", v: String(frequency) }));

let fanRuns = false;

/* ----- design: the radio stores it, so every browser shows the same one ----- */

const THEME_STORE_MS = 3000; // until then the radio's state may still name the old one
let themeChosenAt = 0;

function applyTheme(name) {
  if (!Theme.apply(name)) return;
  if (document.activeElement !== $("theme")) $("theme").value = name;
  matrix.draw();
}

function followTheme(name) {
  if (name && name !== Theme.current() && Date.now() - themeChosenAt > THEME_STORE_MS) applyTheme(name);
}

function chooseTheme(name) {
  themeChosenAt = Date.now();
  applyTheme(name);
  send({ a: "theme", v: name });
}

/* ----- drawing ----- */

function lightKeys(id, className, litIndex) {
  [...$(id).children].forEach((key, i) => key.classList.toggle(className, i === litIndex));
}

function renderTitle(state) {
  const { player } = state;
  if (state.model) setText("model", state.model.replace(/^([A-Za-z]+)(\d)/, "$1 $2"));

  const playing = player.type === "inet" ? player.station : player.type === "tuner" ? state.freq : "";
  document.title = (state.model || "Radio") + (playing ? " – " + playing : "");
}

let drawnDigits = "";
function renderDisplay(state) {
  const text = state.freq.trim();
  const numeric = /^[0-9. -]+$/.test(text);
  const unit = !numeric ? "" : state.player.type === "tuner" && state.player.fm ? "MHz" : "kHz";

  $("vfd").classList.toggle("text", !numeric);
  if (numeric) {
    const html = `${digitsSvg(text)}<em>${unit}</em>`;
    if (html !== drawnDigits) $("digits").innerHTML = drawnDigits = html;
  }

  // The classic design shows the words only when there are no digits
  setText("words", text);
  $("words").dataset.unit = unit;
  matrix.show(text);
  setText("line1", state.line1 || "");
  setText("line2", state.line2 || "");
}

function isSearching(player) {
  return player.type === "tuner" ? player.seek !== 0 : player.search.on;
}

function renderFlags({ player, net, spk }) {
  const tuner = player.type === "tuner";
  const on = {
    fm: tuner && player.fm,
    am: tuner && !player.fm,
    net: player.type === "inet",
    aux: player.type === "aux",
    seek: isSearching(player),
    rds: tuner && (player.rds || player.station),
    stereo: tuner && player.stereo,
    wifi: net.ssid,
    mqtt: net.mqtt,
    mute: !spk,
  };
  for (const { id } of FLAGS) $("flag-" + id).classList.toggle("on", Boolean(on[id]));
}

function renderMeters({ player, net, pwr }) {
  if (player.type === "tuner") {
    const rssi = player.rssi || 0;
    moveHand("signalhand", rssi / 60);
    setText("signalunit", "dBµV");
    setText("signalvalue", rssi + " dBµV");
  } else {
    moveHand("signalhand", net.rssi ? (net.rssi + 95) / 55 : 0);
    setText("signalunit", "WLAN");
    setText("signalvalue", net.rssi ? net.rssi + " dBm" : NONE);
  }
  moveHand("powerhand", pwr.ok ? pwr.power / 10 : 0);
  setText("powervalue", pwr.ok ? formatNumber(pwr.power, 1, "W") : NONE);
}

// What is stored on a station key, "" for nothing
function presetLabel(player, index) {
  const preset = player.presets?.[index];
  if (!preset) return "";
  if (player.type === "tuner") return player.fm ? decimal(preset / 100, 1) : String(preset);
  return player.type === "inet" ? preset : "";
}

function renderPresets({ player, hasPresets, preset }) {
  $("presetgroup").hidden = !hasPresets;
  lightKeys("presets", "lit", hasPresets ? preset - 1 : -1);
  [...$("presets").children].forEach((key, i) => {
    const label = presetLabel(player, i);
    const text = label || "\u00a0"; // keeps the height of the key
    if (key.lastChild.textContent !== text) key.lastChild.textContent = text;
    key.title = `Station ${i + 1}` + (label.trim() ? ": " + label : "");
  });
}

function renderSwitches(state) {
  const captions = TUNING_CAPTIONS[state.player.type === "inet" ? "inet" : "tuner"];
  for (const [id, text] of Object.entries(captions)) setText(id, text);

  fanRuns = Boolean(state.fan);
  $("stopkey").classList.toggle("lit", Boolean(isSearching(state.player)));
  $("spk").classList.toggle("lit", Boolean(state.spk));
  $("fan").classList.toggle("lit", fanRuns);
  setText("psavecap", "Anzeigen" + (state.psave ? ` (Stufe ${state.psave})` : ""));
}

function renderVolume(player) {
  const adjustable = typeof player.volume === "number" && player.volumeMax > 0;
  const fraction = adjustable ? player.volume / player.volumeMax : 0;
  $("volume").style.opacity = adjustable ? 1 : 0.45;
  $("knob").disabled = !adjustable;
  $("knob").style.setProperty("--vol", fraction);
  $("knobmark").style.transform = `rotate(${fraction * 280 - 140}deg)`;
  setText("volcap", "Lautstärke" + (adjustable ? ` ${Math.round(fraction * 100)} %` : ""));
}

/* ----- station search ----- */

const drawnOptions = {};
function renderSelect(id, values = [], chosen) {
  const select = $(id);
  const key = values.join("|");
  if (drawnOptions[id] !== key) {
    drawnOptions[id] = key;
    select.replaceChildren(...values.map((value) => option(value, value === "ALL" ? "Alle" : value)));
  }
  if (document.activeElement !== select) select.value = chosen;
}

function finderNote(search, count) {
  if (search.loading) return "Senderliste wird geladen …";
  if (count) return `Seite ${(search.page || 0) + 1} – mit den Tasten „Sender“ blättern Sie weiter.`;
  return "Noch keine Liste geladen. Land oder Genre wählen, oder die Taste „Suche“ drücken.";
}

function foundStation(name, chosen) {
  const button = el("button", chosen ? "cur" : null, name);
  button.addEventListener("click", () => send({ a: "station", v: name }));
  const item = el("li");
  item.append(button);
  return item;
}

let drawnStations = "";
function renderFinder(player) {
  $("finder").hidden = player.type !== "inet";
  if (player.type !== "inet") return;

  const { search } = player;
  const names = search.stations || [];
  renderSelect("country", search.countries, search.country);
  renderSelect("category", search.categories, search.category);
  setText("findernote", finderNote(search, names.length));

  const key = JSON.stringify([names, search.index, search.on]);
  if (key === drawnStations) return;
  drawnStations = key;
  $("stations").replaceChildren(...names.map((name, i) => foundStation(name, search.on && i === search.index)));
}

/* ----- the whole page ----- */

// Parts the radio may leave out are there and empty for everything below
function complete(state) {
  const { freq = "", net = {}, env = {}, pwr = {}, sys = {} } = state;
  return { ...state, freq, net, env, pwr, sys, player: { search: {}, ...state.player } };
}

function render(state) {
  $("glass").classList.remove("off");
  followTheme(state.theme);
  renderTitle(state);
  renderDisplay(state);
  renderFlags(state);
  scale.render(state.player);
  renderMeters(state);
  lightKeys("inputs", "lit", state.input - 1);
  lightKeys("lamps", "on", state.input - 1);
  renderPresets(state);
  renderSwitches(state);
  renderVolume(state.player);
  renderFinder(state.player);
  renderPlate(state);
}

/* ----- talking to the radio ----- */

let polling = false;
let failures = 0;

async function fetchState() {
  try {
    const state = await radio.getState();
    failures = 0;
    return state;
  } catch {
    if (++failures >= LOST_AFTER_FAILURES) $("glass").classList.add("off");
    return null;
  }
}

// One question at a time: a slow radio must not get more and more of them
async function poll() {
  if (polling) return;
  polling = true;
  const state = await fetchState();
  polling = false;
  if (state?.player) render(complete(state));
}

async function send(fields) {
  try {
    await radio.command(fields);
  } catch {
    // Refused or lost: the next state shows that nothing has changed
  }
  setTimeout(poll, POLL_AFTER_COMMAND_MS);
}

/* ----- building the page and its events ----- */

function inputKey({ name, command, print }) {
  const key = el("button", "key", name);
  key.dataset.command = command;
  key.dataset.print = print;
  return key;
}

function presetKey(number) {
  const key = el("button", "key");
  key.dataset.command = String(number);
  key.append(String(number), el("small", null, "\u00a0"));
  return key;
}

function flagLamp({ id, name, className }) {
  const lamp = el("span", className, name);
  lamp.id = "flag-" + id;
  return lamp;
}

function buildPage() {
  $("inputs").append(...INPUTS.map(inputKey));
  $("lamps").append(...INPUTS.map(({ print }) => el("span", null, print)));
  $("presets").append(...Array.from({ length: PRESET_COUNT }, (_, i) => presetKey(i + 1)));
  $("flags").append(...FLAGS.map(flagLamp));
  drawTicks("signalticks");
  drawTicks("powerticks");
  $("theme").value = Theme.current();
}

const KNOB_KEYS = { ArrowLeft: "-", ArrowDown: "-", "-": "-", ArrowRight: "+", ArrowUp: "+", "+": "+" };
const WHEEL_PAUSE_MS = 120;

function connectKnob() {
  const knob = $("knob");
  let turnedAt = 0;

  knob.addEventListener("click", (event) => {
    if (event.detail === 0) return; // Enter or space: there is no left or right half
    const box = knob.getBoundingClientRect();
    send({ c: event.clientX - box.left < box.width / 2 ? "-" : "+" });
  });
  knob.addEventListener("keydown", (event) => {
    const command = KNOB_KEYS[event.key];
    if (!command) return;
    event.preventDefault();
    send({ c: command });
  });
  knob.addEventListener(
    "wheel",
    (event) => {
      event.preventDefault();
      if (Date.now() - turnedAt < WHEEL_PAUSE_MS) return;
      turnedAt = Date.now();
      send({ c: event.deltaY > 0 ? "-" : "+" });
    },
    { passive: false },
  );
}

function connectControls() {
  document.addEventListener("click", (event) => {
    const key = event.target.closest("button[data-command]");
    if (key) send({ c: key.dataset.command });
  });
  $("fan").addEventListener("click", () => send({ c: fanRuns ? "X" : "x" }));
  $("restart").addEventListener("click", () => {
    if (confirm("Radio jetzt neu starten?")) send({ c: "q" });
  });
  $("theme").addEventListener("change", (event) => chooseTheme(event.target.value));
  for (const id of ["country", "category"])
    $(id).addEventListener("change", (event) => send({ a: id, v: event.target.value }));
  connectKnob();
}

buildPage();
connectControls();
poll();
setInterval(() => {
  if (!document.hidden) poll();
}, POLL_MS);
