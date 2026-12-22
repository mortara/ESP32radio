"use strict";
// Seven segment digits, meters and the tuning scale

/* ----- seven segment digits ----- */

const SEGMENTS = {
  a: "6,1 34,1 29,7 11,7",
  b: "36,3 36,35 30,31 30,9",
  c: "36,37 36,69 30,63 30,41",
  d: "6,71 11,65 29,65 34,71",
  e: "4,37 10,41 10,63 4,69",
  f: "4,3 10,9 10,31 4,35",
  g: "6,36 11,33 29,33 34,36 29,39 11,39",
};
// prettier-ignore
const DIGIT_SEGMENTS = {
  "0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc",
  "5": "afgcd", "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abcdfg",
  "-": "g", " ": "",
};
const DIGIT_WIDTH = 48;
const MIN_DIGITS = 5;

// "103.90" -> one cell a digit, the point belongs to the digit before it
function digitCells(text) {
  const cells = [];
  for (const char of text) {
    if (char === "." && cells.length) cells[cells.length - 1].dot = true;
    else cells.push({ char, dot: false });
  }
  while (cells.length < MIN_DIGITS) cells.unshift({ char: " ", dot: false });
  return cells;
}

function digitSvg(cell, position) {
  const lit = (on) => (on ? ' class="lit"' : "");
  const segments = DIGIT_SEGMENTS[cell.char] || "";
  const polygons = Object.entries(SEGMENTS)
    .map(([name, points]) => `<polygon points="${points}"${lit(segments.includes(name))}/>`)
    .join("");
  return (
    `<g transform="translate(${position * DIGIT_WIDTH} 0)">${polygons}` +
    `<circle cx="43" cy="68" r="3.4"${lit(cell.dot)}/></g>`
  );
}

// Only for texts of digits, "." "-" and " ": the result is used as HTML
function digitsSvg(text) {
  const cells = digitCells(text);
  return (
    `<svg viewBox="0 0 ${cells.length * DIGIT_WIDTH} 72"><g transform="skewX(-5) translate(6 0)">` +
    cells.map(digitSvg).join("") +
    "</g></svg>"
  );
}

/* ----- meters ----- */

const METER = { x: 75, y: 92, angle: 58, outer: 62, longTick: 52, shortTick: 56 };

function drawTicks(id) {
  const point = (radius, angle) => [
    (METER.x + radius * Math.sin(angle)).toFixed(1),
    (METER.y - radius * Math.cos(angle)).toFixed(1),
  ];
  let ticks = "";
  for (let i = 0; i <= 10; i++) {
    const angle = ((-METER.angle + (i * METER.angle) / 5) * Math.PI) / 180;
    const [x1, y1] = point(METER.outer, angle);
    const [x2, y2] = point(i % 5 === 0 ? METER.longTick : METER.shortTick, angle);
    ticks += `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}"/>`;
  }
  $(id).innerHTML = ticks;
}

// fraction: 0 = left end, 1 = right end
function moveHand(id, fraction) {
  const position = clamp(fraction || 0, 0, 1);
  const hand = $(id);
  hand.style.transform = `rotate(${(2 * position - 1) * METER.angle}deg)`;
  hand.closest(".meter").style.setProperty("--v", position); // the bar of the modern design
}

/* ----- tuning scale: frequencies are in 10 kHz on FM and in kHz everywhere else ----- */

class TuningScale {
  static DEFAULT_FM = { min: 8750, max: 10800 };
  static DEFAULT_AM = { min: 520, max: 1620 };
  static LABEL_STEPS = [1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000];
  static MAX_LABELS = 9;

  #range = null; // of the tuner, null without one
  #drawn = {};

  constructor(onTune) {
    $("scale").addEventListener("click", (event) => {
      if (this.#range) onTune(this.#frequencyAt(event));
    });
  }

  render(player) {
    const tuner = player.type === "tuner" && player.max > player.min;
    const fm = tuner && player.fm;
    const am = tuner && !player.fm;
    this.#range = tuner ? { min: player.min, max: player.max, fm: player.fm } : null;

    this.#drawFmRow(fm ? player : TuningScale.DEFAULT_FM);
    this.#drawAmRow(am ? player : TuningScale.DEFAULT_AM, am ? player.band : "MW");
    $("rowfm").classList.toggle("on", fm);
    $("rowam").classList.toggle("on", am);
    this.#movePointer(player, tuner);
  }

  #movePointer(player, tuner) {
    const pointer = $("pointer");
    pointer.classList.toggle("parked", !tuner);
    if (tuner) pointer.style.left = ((player.frequency - player.min) / (player.max - player.min)) * 100 + "%";
    // Beside the row that is on, or across both
    pointer.style.top = tuner && !player.fm ? "36px" : "-4px";
    pointer.style.bottom = tuner && player.fm ? "40px" : "-4px";
  }

  #drawFmRow({ min, max }) {
    const labels = [];
    for (let v = 8800; v <= 10800; v += 200) if (v >= min && v < max - 80) labels.push(v);
    this.#drawRow("rowfm", "UKW MHz", { min, max }, labels, 100);
  }

  #drawAmRow({ min, max }, band) {
    this.#drawRow("rowam", band + " kHz", { min, max }, TuningScale.#niceLabels(min, max), 1);
  }

  #drawRow(id, name, { min, max }, labels, divisor) {
    const key = [name, min, max].join("|");
    if (this.#drawn[id] === key) return;
    this.#drawn[id] = key;

    const marks = labels.map((value) => {
      const mark = el("b", null, (value / divisor).toFixed(0));
      mark.style.left = ((value - min) / (max - min)) * 100 + "%";
      return mark;
    });
    $(id).replaceChildren(...marks, el("i", null, name));
  }

  // Round numbers, none too close to the ends
  static #niceLabels(min, max) {
    const span = max - min;
    const step = TuningScale.LABEL_STEPS.find((s) => span / s <= TuningScale.MAX_LABELS) || span;
    const labels = [];
    for (let v = Math.ceil(min / step) * step; v <= max; v += step) {
      const position = (v - min) / span;
      if (position > 0.03 && position < 0.93) labels.push(v);
    }
    return labels;
  }

  // The channel next to the place that was clicked
  #frequencyAt(event) {
    const { min, max } = this.#range;
    const box = $("scale").getBoundingClientRect();
    const frequency = min + ((event.clientX - box.left) / box.width) * (max - min);
    const raster = this.#raster();
    return clamp(Math.round(frequency / raster) * raster, min, max);
  }

  #raster() {
    if (this.#range.fm) return 10;
    return this.#range.max <= 3500 ? 9 : 5;
  }
}
