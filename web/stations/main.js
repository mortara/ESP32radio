"use strict";
// Keeps the stations page in step with the radio

const REFRESH_MS = 2000;
const REFRESH_WHILE_SCANNING_MS = 1000;

const radio = DEMO ? new DemoRadio() : new HttpRadio();

let connectionLost = false; // the message says so
let scanTimer = null; // the one extra refresh while a band scan runs

async function pollState() {
  let state;
  try {
    state = await radio.getState();
  } catch {
    return; // loadLists() tells about a lost connection
  }
  if (state?.theme) Theme.apply(state.theme); // may have been changed in another window
  if (!state?.player) return;
  player = state.player;
  drawNow();
  drawBandScan();
}

function showLists(stored) {
  if (lists.update(stored)) draw();
  else drawBandScan();

  if (lists.scan.state === "running" && !scanTimer)
    scanTimer = setTimeout(() => {
      scanTimer = null;
      refresh();
    }, REFRESH_WHILE_SCANNING_MS);
}

async function loadLists() {
  if (busy) return;
  let stored;
  try {
    stored = await radio.getStations();
  } catch {
    if (lists.loaded) return;
    connectionLost = true;
    say("Keine Verbindung zum Radio", "bad");
    return;
  }

  if (busy) return; // the save that has begun meanwhile asks for itself
  if (!StationLists.usable(stored)) {
    if (!lists.loaded) say("Das Radio startet noch …");
    return;
  }
  showLists(stored);
  if (connectionLost) {
    connectionLost = false;
    say("");
  }
}

function refresh() {
  if (document.hidden) return;
  pollState();
  loadLists();
}

buildEditor();
buildFinder();
buildBandScan();
draw();
pollState();
loadLists();
setInterval(refresh, REFRESH_MS);
