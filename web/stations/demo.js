"use strict";
// A radio that only exists in the browser, used when the page is opened without a real one

const DEMO_INTERNET = [
  ["HR-Info", "http://dispatcher.rndfnk.com/hr/hrinfo/live/mp3/high"],
  ["Deutschlandfunk", "http://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3"],
  ["Bayern3", "http://dispatcher.rndfnk.com/br/br3/live/mp3/low"],
  ["Hessen3", "http://dispatcher.rndfnk.com/hr/hr3/live/mp3/48/stream.mp3"],
  ["Radio 1A Rock", "http://stream.1a-webradio.de/saw-rock/"],
  ["Bayern Klassik", "http://dispatcher.rndfnk.com/br/brklassik/live/mp3/low"],
  ["RBB", "http://dispatcher.rndfnk.com/rbb/rbb888/live/mp3/mid"],
  ["NRW Rockradio", "http://rnrw.cast.addradio.de/rnrw-0182/deinrock/low/stream.mp3"],
];
const DEMO_BANDS = [
  { id: "LW", fm: false, min: 153, max: 279, presets: [153, 0, 0, 0, 0, 0, 0, 0] },
  { id: "MW", fm: false, min: 522, max: 1710, presets: [783, 1422, 0, 0, 0, 0, 0, 0] },
  { id: "SW1", fm: false, min: 4000, max: 5500, presets: [4885, 0, 0, 0, 0, 0, 0, 0] },
  { id: "SW2", fm: false, min: 5500, max: 6500, presets: [6000, 0, 0, 0, 0, 0, 0, 0] },
  { id: "SW3", fm: false, min: 7200, max: 8000, presets: [7200, 0, 0, 0, 0, 0, 0, 0] },
  { id: "UKW", fm: true, min: 8790, max: 10800, presets: [8930, 10390, 9440, 8800, 10110, 9870, 0, 0] },
];

class DemoRadio {
  static SCAN_STEPS = 6;
  static SCAN_STEP_MS = 1000;

  #lists = {
    inet: DEMO_INTERNET.map(([name, url]) => ({ name, url })),
    bands: structuredClone(DEMO_BANDS),
    scan: { band: "", state: "idle", stations: [] },
  };
  #player = { type: "inet", station: DEMO_INTERNET[0][0], url: DEMO_INTERNET[0][1] };
  #scanTimer = null;

  async getState() {
    return { player: { ...this.#player } };
  }

  async getStations() {
    return structuredClone(this.#lists);
  }

  async saveStations(list, data) {
    if (list === INTERNET) this.#lists.inet = JSON.parse(data);
    else this.#band(list).presets = JSON.parse(data);
  }

  async playStation({ list, name, value }) {
    if (list === INTERNET) this.#player = { type: "inet", station: name, url: value };
    else this.#tune(this.#band(list), Number(value), false);
  }

  // Finds a station with every step but the last
  async startScan(id) {
    const band = this.#band(id);
    const stations = [];
    this.#lists.scan = { band: id, state: "running", stations };
    this.#tune(band, band.min, true);

    let step = 0;
    clearInterval(this.#scanTimer);
    this.#scanTimer = setInterval(() => {
      step++;
      const frequency = Math.round(band.min + ((band.max - band.min) * step) / DemoRadio.SCAN_STEPS);
      this.#tune(band, frequency, step < DemoRadio.SCAN_STEPS);
      if (step < DemoRadio.SCAN_STEPS)
        stations.push([frequency, 10 + step * 9, 5 + step * 4, band.fm ? "DEMO " + step : ""]);
      else this.#finishScan(band, stations);
    }, DemoRadio.SCAN_STEP_MS);
  }

  async stopScan() {
    clearInterval(this.#scanTimer);
    this.#player.scan = false;
    this.#lists.scan = { ...this.#lists.scan, state: "cancelled", stations: [] };
  }

  #band(id) {
    return this.#lists.bands.find((band) => band.id === id);
  }

  #tune({ id, min, max }, frequency, scan) {
    this.#player = { type: "tuner", band: id, frequency, min, max, scan };
  }

  #finishScan(band, stations) {
    clearInterval(this.#scanTimer);
    band.catalog = { time: Math.floor(Date.now() / 1000), stations };
    this.#lists.scan = { band: band.id, state: "done", stations: [] };
  }
}
