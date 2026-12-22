"use strict";
// Loaded in the head, so that the design is known before anything is drawn.
// The radio names it in a cookie; a page opened without a radio remembers it itself.
const Theme = {
  NAMES: ["classic", "modern", "rs555"],

  current() {
    return document.documentElement.dataset.theme;
  },

  // False for an unknown name
  apply(name) {
    if (!Theme.NAMES.includes(name)) return false;
    document.documentElement.dataset.theme = name;
    return true;
  },

  remember(name) {
    try {
      localStorage.setItem("theme", name);
    } catch {
      // No storage allowed: the design is forgotten when the page is closed
    }
  },

  remembered() {
    const cookie = /(?:^|; )theme=(\w+)/.exec(document.cookie);
    if (cookie) return cookie[1];
    try {
      return localStorage.getItem("theme");
    } catch {
      return null;
    }
  },
};

if (!Theme.apply(Theme.remembered())) Theme.apply("classic");
