"use strict";
// The type plate: all measurements as text, in groups of [title, [[name, value], ...]]

const NONE = "–";

const STREAM_STATES = { playing: "spielt", connecting: "verbindet", failed: "kein Stream", idle: "aus" };

function formatBytes(bytes) {
  if (bytes == null) return NONE;
  if (bytes > 1048576) return (bytes / 1048576).toFixed(1) + " MB";
  if (bytes > 1024) return (bytes / 1024).toFixed(0) + " kB";
  return bytes + " B";
}

function formatNumber(value, digits, unit) {
  return Number.isFinite(value) ? decimal(value, digits) + " " + unit : NONE;
}

function fmRows(player) {
  return [
    ["Ton", player.stereo ? `Stereo (${player.blend || 0} %)` : "Mono"],
    ["Mehrwegeempfang", (player.multipath || 0) + " %"],
    ["Frequenzablage", (player.offset || 0) + " kHz"],
    ["RDS-Sender", player.station],
    ["Programmart", player.pty],
    ["RDS-Kennung", player.pi],
    ["RDS-Zeit", player.rdsTime],
    ["RDS-Text", player.rds],
  ];
}

// The antenna capacitor of the chip has 1 to 6143 steps
function antennaLimit(steps) {
  if (steps <= 1) return " (unterer Anschlag)";
  if (steps >= 6143) return " (oberer Anschlag)";
  return "";
}

function amRows(player) {
  return [
    ["Abstimmkondensator", decimal(player.antcapPf || 0, 1) + " pF" + antennaLimit(player.antcap)],
    ["Antennenspule", player.antL ? `ca. ${player.antL} µH` : NONE],
  ];
}

function seekText(direction) {
  if (!direction) return "aus";
  return direction > 0 ? "aufwärts" : "abwärts";
}

function tunerGroup(player, frequency) {
  // prettier-ignore
  return ["Tuner", [
    ["Band", player.band],
    ["Frequenz", frequency + (player.fm ? " MHz" : " kHz")],
    ["Signal", (player.rssi || 0) + " dBµV"],
    ["Rauschabstand", (player.snr || 0) + " dB"],
    ...(player.fm ? fmRows(player) : amRows(player)),
    ["Suchlauf", seekText(player.seek)],
    ["Chip", player.chip],
  ]];
}

function streamGroup(player) {
  // prettier-ignore
  return ["Internetradio", [
    ["Sender", player.station],
    ["Titel", player.title],
    ["Zustand", STREAM_STATES[player.state] || player.state],
    ["Empfangen", formatBytes(player.bytes)],
    ["Adresse", player.url],
  ]];
}

function deviceGroup(state) {
  // prettier-ignore
  return ["Gerät", [
    ["Uhrzeit", state.time],
    ["Laufzeit", state.uptime],
    ["Lautsprecher", state.spk ? "ein" : "aus"],
    ["Lüfter", state.fan ? "läuft" : "aus"],
    ["Stromsparstufe", state.psave],
    ["Schleifenzeit", formatNumber(state.loop, 2, "ms")],
  ]];
}

function sensorGroup(power, climate) {
  const measured = (sensor, value, digits, unit, otherwise = NONE) =>
    sensor.ok ? formatNumber(value, digits, unit) : otherwise;
  // prettier-ignore
  return ["Netzteil und Klima", [
    ["Leistung", measured(power, power.power, 2, "W", "kein Sensor")],
    ["Strom", measured(power, power.current, 0, "mA")],
    ["Spannung", measured(power, power.load, 2, "V")],
    ["Temperatur", measured(climate, climate.temp, 1, "°C", "kein Sensor")],
    ["Luftdruck", measured(climate, climate.press / 100, 0, "hPa")],
    ["Höhe", measured(climate, climate.alt, 0, "m")],
  ]];
}

function networkGroup(net) {
  // prettier-ignore
  return ["Netzwerk", [
    ["WLAN", net.ssid],
    ["Empfang", net.rssi ? net.rssi + " dBm" : NONE],
    ["Adresse", net.ip],
    ["MQTT", net.mqtt ? "verbunden" : "nicht verbunden"],
  ]];
}

function processorGroup(sys) {
  // prettier-ignore
  return ["Prozessor", [
    ["Typ", sys.chip],
    ["Kerne / Takt", `${sys.cores || NONE} / ${sys.mhz || NONE} MHz`],
    ["Freier Speicher", formatBytes(sys.heap)],
    ["Freier PSRAM", formatBytes(sys.psram)],
    ["Flash", formatBytes(sys.flash)],
    ["Platz für Updates", formatBytes(sys.sketch)],
  ]];
}

function plateGroups(state) {
  const { player, net, env, pwr, sys } = state;
  const groups = [deviceGroup(state), sensorGroup(pwr, env), networkGroup(net), processorGroup(sys)];
  if (player.type === "tuner") groups.unshift(tunerGroup(player, state.freq));
  if (player.type === "inet") groups.unshift(streamGroup(player));
  return groups;
}

function plateBox([title, rows]) {
  const list = el("dl");
  for (const [name, value] of rows)
    list.append(el("dt", null, name), el("dd", null, value == null || value === "" ? NONE : String(value)));
  const box = el("div");
  box.append(el("h3", null, title), list);
  return box;
}

let drawnPlate = "";
function renderPlate(state) {
  const groups = plateGroups(state);
  const key = JSON.stringify(groups);
  if (key === drawnPlate) return;
  drawnPlate = key;
  $("plate").replaceChildren(...groups.map(plateBox));
}
