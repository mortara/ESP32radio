"use strict";
// A radio that only exists in the browser, used when the page is opened without a real one

const DEMO_BANDS = [
  { band: "LW", min: 153, max: 279 },
  { band: "MW", min: 522, max: 1710 },
  { band: "SW1", min: 4000, max: 5500 },
  { band: "SW2", min: 5500, max: 6500 },
  { band: "SW3", min: 7200, max: 8000 },
  { band: "UKW", min: 8790, max: 10800 },
];
const DEMO_STATIONS = [
  "HR-Info",
  "Deutschlandfunk",
  "Bayern 3",
  "Hessen 3",
  "Radio 1A Rock",
  "Bayern Klassik",
  "RBB 88,8",
  "NRW Rockradio",
];

class DemoRadio {
  static INPUT_KEYS = "abcdefgh";
  static UKW = 6;
  static AUX = 7;
  static INTERNET = 8;

  #input = DemoRadio.UKW;
  #preset = 2;
  #frequency = 10390;
  #volume = 60;
  #speaker = true;
  #fan = false;
  #seek = false;
  #powerSave = 0;
  #ticks = 0;

  #commands = {
    "+": () => (this.#volume = clamp(this.#volume + 4, 0, 100)),
    "-": () => (this.#volume = clamp(this.#volume - 4, 0, 100)),
    s: () => (this.#speaker = !this.#speaker),
    x: () => (this.#fan = true),
    X: () => (this.#fan = false),
    o: () => (this.#frequency += 10),
    i: () => (this.#frequency -= 10),
    I: () => (this.#frequency += 50),
    O: () => (this.#frequency -= 50),
    t: () => (this.#seek = !this.#seek),
    p: () => (this.#powerSave = clamp(this.#powerSave + 1, 0, 2)),
    P: () => (this.#powerSave = clamp(this.#powerSave - 1, 0, 2)),
  };

  async command({ c: key, a: action, v: value }) {
    if (action === "tune") this.#frequency = Number(value);
    if (action === "theme") Theme.remember(value);
    if (!key) return;

    if (DemoRadio.INPUT_KEYS.includes(key)) this.#input = DemoRadio.INPUT_KEYS.indexOf(key) + 1;
    else if (key >= "1" && key <= "8") this.#preset = Number(key);
    else this.#commands[key]?.();
  }

  async getState() {
    this.#ticks++;
    return {
      model: "RS555",
      input: this.#input,
      preset: this.#preset,
      hasPresets: this.#input !== DemoRadio.AUX,
      ...this.#source(),
      line2: "Fr 18.12.2026 21:14",
      time: "18.12.2026 21:14:07",
      uptime: "0 days, 2 hours, 11 minutes",
      loop: 1.84,
      psave: this.#powerSave,
      fan: this.#fan,
      spk: this.#speaker,
      sys: { heap: 214000, psram: 1900000, sketch: 5098000, chip: "ESP32-S3", cores: 2, mhz: 160, flash: 16777216 },
      net: { ssid: "Wohnzimmer", rssi: -58, ip: "192.168.30.100", mqtt: true },
      env: { ok: true, temp: 38.4, press: 100720, alt: 112 },
      pwr: { ok: true, current: 640, bus: 11.9, shunt: 6.4, load: 11.9, power: 7.6 + Math.sin(this.#ticks / 2) },
    };
  }

  // What the display shows, and the player behind it
  #source() {
    if (this.#input === DemoRadio.AUX) return { freq: "AUX", line1: "Externer Eingang", player: { type: "aux" } };
    if (this.#input === DemoRadio.INTERNET) {
      const player = this.#internetPlayer();
      return { freq: player.station, line1: player.title, player };
    }
    const player = this.#tunerPlayer();
    const freq = player.fm ? (player.frequency / 100).toFixed(2) : String(player.frequency);
    return { freq, line1: "hr3  RSSI: 36", player };
  }

  #internetPlayer() {
    return {
      type: "inet",
      state: "playing",
      station: DEMO_STATIONS[this.#preset - 1],
      url: "http://example.invalid/stream.mp3",
      title: "Dire Straits - Sultans of Swing",
      bytes: this.#ticks * 16000,
      volume: this.#volume,
      volumeMax: 100,
      presets: DEMO_STATIONS,
      search: {
        on: this.#seek,
        loading: false,
        country: "DE",
        category: "rock",
        page: 0,
        index: 2,
        countries: ["ALL", "DE", "US", "FR", "GB"],
        categories: ["ALL", "pop", "rock", "news", "classical"],
        stations: this.#seek ? ["Rock Antenne", "Radio Bob", "Star FM", "Radio 21", "Rockland"] : [],
      },
    };
  }

  #tunerPlayer() {
    const band = DEMO_BANDS[this.#input - 1];
    if (this.#frequency < band.min || this.#frequency > band.max)
      this.#frequency = Math.round((band.min + band.max) / 2);

    const player = {
      type: "tuner",
      ...band,
      fm: false,
      frequency: this.#frequency,
      rssi: 34 + Math.round(6 * Math.sin(this.#ticks / 3)),
      snr: 21,
      seek: 0,
      chip: "Si4735 Firmware 6.0 Rev. D",
      volume: 45,
      volumeMax: 63,
      presets: [0, 0, 0, 0, 0, 0, 0, 0],
    };
    if (this.#input !== DemoRadio.UKW) return { ...player, antcap: 880, antcapPf: 90.6, antL: 310 };
    return {
      ...player,
      fm: true,
      presets: [8930, 10390, 9440, 8800, 10110, 9870, 9120, 10650],
      stereo: true,
      blend: 100,
      multipath: 4,
      offset: 0,
      station: "hr3",
      pty: "Pop",
      pi: "D363",
      rdsTime: "21:14 +01:00",
      rds: "Sie hören hr3 - Mehr Musik",
    };
  }
}
