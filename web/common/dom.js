"use strict";
// Small helpers both pages use

const $ = (id) => document.getElementById(id);

// A new element. Text is always set as text, never as HTML.
function el(tag, className, text) {
  const element = document.createElement(tag);
  if (className) element.className = className;
  if (text != null) element.textContent = text;
  return element;
}

// Touches the page only if the text is another one
function setText(id, text) {
  const element = $(id);
  if (element.textContent !== text) element.textContent = text;
}

function option(value, text) {
  const element = el("option", null, text);
  element.value = value;
  return element;
}

function clamp(value, min, max) {
  return Math.max(min, Math.min(max, value));
}

// 3.14159, 2 -> "3,14"
function decimal(value, digits) {
  return value.toFixed(digits).replace(".", ",");
}
