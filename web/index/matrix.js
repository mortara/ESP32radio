"use strict";
// The dot matrix display of the design "rs555"

// 5 x 7 dots a character: a column is a byte with the top dot as bit 0
// prettier-ignore
const MATRIX_FONT = {
  " ": "0000000000", "!": "00005F0000", "&": "3649552250", "'": "0005030000", "(": "001C224100", ")": "0041221C00",
  "*": "14083E0814", "+": "08083E0808", ",": "0050300000", "-": "0808080808", ".": "0060600000", "/": "2010080402",
  ":": "0036360000", "?": "0201510906", "_": "4040404040",
  "0": "3E5149453E", "1": "00427F4000", "2": "4261514946", "3": "2141454B31", "4": "1814127F10",
  "5": "2745454539", "6": "3C4A494930", "7": "0171090503", "8": "3649494936", "9": "064949291E",
  "A": "7E1111117E", "B": "7F49494936", "C": "3E41414122", "D": "7F4141221C", "E": "7F49494941", "F": "7F09090901",
  "G": "3E4149497A", "H": "7F0808087F", "I": "00417F4100", "J": "2040413F01", "K": "7F08142241", "L": "7F40404040",
  "M": "7F020C027F", "N": "7F0408107F", "O": "3E4141413E", "P": "7F09090906", "Q": "3E4151215E", "R": "7F09192946",
  "S": "4649494931", "T": "01017F0101", "U": "3F4040403F", "V": "1F2040201F", "W": "3F4038403F", "X": "6314081463",
  "Y": "0708700807", "Z": "6151494543",
  "Ä": "7D1211127D", "Ö": "3D4242423D", "Ü": "3D4040403D",
};

class DotMatrix {
  static COLUMNS = 35;
  static ROWS = 9; // the text has 7, with an empty one above and below
  static TEXT_ROWS = 7;
  static GAP = 14; // empty columns between the end and the start of a running text
  static STEP_MS = 130;

  #root;
  #dots;
  #lit = [];
  #text = null;
  #columns = [];
  #shift = 0;

  constructor(root) {
    this.#root = root;

    let circles = "";
    for (let y = 0; y < DotMatrix.ROWS; y++)
      for (let x = 0; x < DotMatrix.COLUMNS; x++) circles += `<circle cx="${x + 0.5}" cy="${y + 0.5}" r=".36"/>`;
    root.innerHTML =
      `<svg viewBox="0 0 ${DotMatrix.COLUMNS} ${DotMatrix.ROWS}" aria-hidden="true">` +
      `<g>${circles}</g><g class="glow">${circles}</g></svg>`;
    this.#dots = root.querySelectorAll(".glow circle");

    const calm = matchMedia("(prefers-reduced-motion:reduce)").matches;
    if (!calm) setInterval(() => this.#run(), DotMatrix.STEP_MS);
  }

  show(text) {
    const upper = text.toUpperCase();
    if (upper !== this.#text) {
      this.#text = upper;
      this.#shift = 0;
      this.#columns = DotMatrix.#columnsOf(upper);
      this.#root.setAttribute("aria-label", upper);
    }
    this.draw();
  }

  draw() {
    if (!DotMatrix.#visible()) return;
    for (let x = 0; x < DotMatrix.COLUMNS; x++) this.#drawColumn(x, this.#columnAt(x));
  }

  static #visible() {
    return Theme.current() === "rs555";
  }

  static #columnsOf(text) {
    const columns = [];
    for (const char of text) {
      // A letter the display does not have is shown without its accent, or as a gap
      const glyph = MATRIX_FONT[char] || MATRIX_FONT[char.normalize("NFD")[0]] || MATRIX_FONT[" "];
      if (columns.length) columns.push(0);
      for (let i = 0; i < glyph.length; i += 2) columns.push(parseInt(glyph.slice(i, i + 2), 16));
    }
    return columns;
  }

  get #fits() {
    return this.#columns.length <= DotMatrix.COLUMNS;
  }

  // A text that fits stands in the middle, a longer one runs through
  #columnAt(x) {
    const length = this.#columns.length;
    const index = this.#fits
      ? x - Math.floor((DotMatrix.COLUMNS - length) / 2)
      : (x + this.#shift) % (length + DotMatrix.GAP);
    return this.#columns[index] || 0;
  }

  #drawColumn(x, bits) {
    for (let y = 0; y < DotMatrix.TEXT_ROWS; y++) {
      const on = ((bits >> y) & 1) === 1;
      const dot = (y + 1) * DotMatrix.COLUMNS + x;
      if (this.#lit[dot] === on) continue;
      this.#lit[dot] = on;
      this.#dots[dot].classList.toggle("lit", on);
    }
  }

  #run() {
    if (document.hidden || this.#fits || !DotMatrix.#visible()) return;
    this.#shift = (this.#shift + 1) % (this.#columns.length + DotMatrix.GAP);
    this.draw();
  }
}
