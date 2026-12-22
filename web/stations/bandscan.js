"use strict";
// What a scan of the whole band has found, and the scan itself

const SCAN_START_MS = 500; // until then the radio's answer still knows nothing of the scan

let scanHits;
let drawnScan = "";

// Strength as five little bars, 12 dBµV each
function strengthBars(rssi) {
  const full = clamp(Math.ceil(rssi / 12), 1, 5);
  return "▮".repeat(full) + "▯".repeat(5 - full);
}

// How far the scan has come, "" while the radio's state does not show it yet
function scanProgress() {
  const { scan, band, frequency, min, max } = player;
  if (!scan || band !== lists.current || max <= min) return "";
  return ` – ${clamp(Math.round((100 * (frequency - min)) / (max - min)), 0, 100)} %`;
}

function lastScanNote(time, count) {
  if (time) {
    const date = new Date(time * 1000).toLocaleString("de-DE", { dateStyle: "short", timeStyle: "short" });
    return `Zuletzt abgesucht am ${date}, ${count} Sender.`;
  }
  if (count) return `${count} Sender vom letzten Suchlauf.`;
  return "Noch nicht abgesucht. Der Suchlauf geht einmal durch das ganze Band und unterbricht, was gerade läuft.";
}

// The note while no scan is running. result: how the last one of this band
// has ended, "" if it was another band
function finishedNote(result, time, count) {
  const older = count ? "Die Liste ist die vom Lauf davor." : "";
  if (result === "cancelled") return "Der letzte Suchlauf wurde abgebrochen. " + older;
  if (result === "failed") return "Der letzte Suchlauf ist fehlgeschlagen. " + older;
  const unsaved = " Sie konnte nicht gespeichert werden und gilt nur bis zum Neustart.";
  return lastScanNote(time, count) + (result === "nosave" ? unsaved : "");
}

function scanNote({ here, elsewhere, result, time, count }) {
  if (here) return `Suchlauf läuft${scanProgress()}, ${count} Sender gefunden. Das Radio springt dabei durch das Band.`;
  if (elsewhere) return `Gerade wird ${tabName(lists.scan.band)} abgesucht.`;
  return finishedNote(result, time, count);
}

// entry: [frequency, rssi, snr, name]
function scanHit([frequency, rssi, snr, name], band, playable) {
  const text = frequencyWithUnit(frequency, band);
  return {
    title: [el("i", null, text), name || (band.fm ? "ohne Namen" : "")],
    meta: `${strengthBars(rssi)}  Pegel ${rssi} dBµV · Rauschabstand ${snr} dB`,
    playLabel: text + " einstellen",
    playable,
    onPlay: () => tryOut({ list: band.id, value: String(frequency) }, `Stellt ${text} ein.`),
    onPut: (slot) => assign(slot, { text: formatFrequency(frequency, band) }, text),
  };
}

// The scan as seen from the band on show
function scanView(band) {
  const { scan } = lists;
  const running = scan.state === "running";
  const mine = scan.band === band.id;
  const here = running && mine;
  const { time = 0, stations = [] } = band.catalog || {};
  const entries = (here ? scan.stations : stations) || [];
  return { here, elsewhere: running && !mine, result: mine ? scan.state : "", time, entries, count: entries.length };
}

function drawBandScan() {
  const { band } = lists;
  $("catalog").hidden = !band;
  if (!band) return;

  const view = scanView(band);
  $("scanbutton").textContent = view.here ? "Abbrechen" : "Band absuchen";
  $("scanbutton").disabled = busy || view.elsewhere;
  $("scannote").textContent = scanNote(view);
  $("scanslotbox").hidden = !view.count;

  // The list is only rebuilt when it has changed
  const key = JSON.stringify([band.id, view.here, view.entries]);
  if (key === drawnScan) return;
  drawnScan = key;
  // Tuning would end a running scan
  scanHits.draw(view.entries.map((entry) => scanHit(entry, band, !view.here)));
}

async function toggleScan() {
  const { band } = lists;
  if (!band || busy) return;
  $("scanbutton").disabled = true;
  try {
    await (scanView(band).here ? radio.stopScan() : radio.startScan(band.id));
    say("");
    setTimeout(refresh, SCAN_START_MS);
  } catch (error) {
    $("scanbutton").disabled = false;
    say(sendError(error, "Das Radio hat den Suchlauf abgelehnt."), "bad");
  }
}

function buildBandScan() {
  scanHits = new HitList("scanhits", "scanslot");
  $("scanbutton").addEventListener("click", toggleScan);
}
