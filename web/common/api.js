"use strict";
// Talking to the radio, see include/webui.hpp for the routes.
// The demo radio of each page (demo.js) offers the same methods.

const RADIO_TIMEOUT_MS = 5000;

class HttpError extends Error {
  constructor(status) {
    super("HTTP " + status);
    this.status = status;
  }
}

async function request(url, options, timeoutMs = RADIO_TIMEOUT_MS) {
  const response = await fetch(url, { signal: AbortSignal.timeout(timeoutMs), ...options });
  if (!response.ok) throw new HttpError(response.status);
  return response;
}

async function getJson(url, options, timeoutMs) {
  const response = await request(url, options, timeoutMs);
  return response.json();
}

function post(path, fields) {
  return request(path, { method: "POST", body: new URLSearchParams(fields) });
}

class HttpRadio {
  getState() {
    return getJson("/api/state", { cache: "no-store" });
  }

  getStations() {
    return getJson("/api/stations", { cache: "no-store" });
  }

  // {c: <command character>} or {a: <action>, v: <value>}
  command(fields) {
    return post("/api/cmd", fields);
  }

  // The radio stores the list in its main loop, a moment after it has answered
  saveStations(list, data) {
    return post("/api/stations-save", { list, data });
  }

  // {list, value, name}; only internet stations have a name
  playStation(fields) {
    return post("/api/stations-play", fields);
  }

  startScan(band) {
    return post("/api/stations-scan", { list: band });
  }

  stopScan() {
    return post("/api/stations-scan", { stop: "1" });
  }
}

// Opened from the disk, or with ?demo behind the address
const DEMO = !/^https?:$/.test(location.protocol) || /[?&]demo/.test(location.search);
