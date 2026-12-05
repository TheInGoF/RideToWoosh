"use strict";
// Core: translation, connection to the stick, dialogs, small helpers.
// Everything else hangs on the events emitted here:
//   state, map, btn, upd, scan (messages from the stick), online, lang.
const App = (() => {
  const $ = id => document.getElementById(id);
  const listeners = {};
  const state = { online: false, dev: null, map: {}, upd: { s: "idle" } };
  let lang = "en", socket = null, lastFocus = null, toastTimer = 0;

  const on = (type, fn) => (listeners[type] = listeners[type] || []).push(fn);
  const emit = (type, data) => (listeners[type] || []).forEach(fn => fn(data));

  // el("button", {class: "btn", onclick: fn}, "Text", childNode)
  function el(tag, props, ...children) {
    const node = document.createElement(tag);
    for (const [k, v] of Object.entries(props || {})) {
      if (k.startsWith("on")) node.addEventListener(k.slice(2), v);
      else if (v !== false && v != null) node.setAttribute(k, v === true ? "" : v);
    }
    node.append(...children.filter(c => c != null));
    return node;
  }

  // ---- translation ----
  const lookup = (dict, key) => key.split(".").reduce((o, k) => (o ? o[k] : undefined), dict);
  function t(key, vars) {
    let text = lookup(window.I18N[lang], key);
    if (text == null) text = lookup(window.I18N.en, key);
    if (text == null) return key;
    return vars ? text.replace(/\{(\w+)\}/g, (_, k) => (vars[k] != null ? vars[k] : "")) : text;
  }
  function setLang(next) {
    lang = window.I18N[next] ? next : "en";
    localStorage.setItem("lang", lang);
    document.documentElement.lang = lang;
    document.querySelectorAll("[data-i18n]").forEach(n => { n.textContent = t(n.dataset.i18n); });
    document.querySelectorAll("[data-i18n-aria]").forEach(n => n.setAttribute("aria-label", t(n.dataset.i18nAria)));
    emit("lang");
  }
  const startLang = () => localStorage.getItem("lang") || ((navigator.language || "").startsWith("de") ? "de" : "en");

  // ---- connection ----
  function send(message) {
    if (socket && socket.readyState === 1) socket.send(JSON.stringify(message));
  }
  function setOnline(value) {
    if (state.online === value) return;
    state.online = value;
    $("offline").hidden = value;
    emit("online");
  }
  function connect() {
    socket = new WebSocket((location.protocol === "https:" ? "wss://" : "ws://") + location.host + "/ws");
    socket.onopen = () => setOnline(true);
    socket.onclose = () => { setOnline(false); setTimeout(connect, 1500); };
    socket.onmessage = event => {
      let m;
      try { m = JSON.parse(event.data); } catch (_) { return; }
      if (m.t === "state") { state.dev = m; emit("state"); }
      else if (m.t === "map") { state.map = m.map || {}; emit("map"); }
      else if (m.t === "btn") { emit("btn", m.on || []); }
      else if (m.t === "upd") { state.upd = m; emit("upd"); }
      else if (m.t === "scan") { emit("scan", m.nets || []); }
    };
  }

  // ---- dialogs ----
  function openModal(id) {
    lastFocus = document.activeElement;
    const modal = $(id);
    modal.hidden = false;
    const first = modal.querySelector("[data-focus],input,button:not([data-close])") || modal.querySelector("button");
    if (first) first.focus();
  }
  function closeModal(id) {
    const modal = $(id);
    if (modal.hidden) return;
    modal.hidden = true;
    modal.dispatchEvent(new Event("closed"));
    if (lastFocus && document.contains(lastFocus)) lastFocus.focus();
  }
  const openModalId = () => { const m = document.querySelector(".modal:not([hidden])"); return m && m.id; };
  document.addEventListener("click", e => {
    const modal = e.target.closest(".modal");
    if (modal && (e.target === modal || e.target.closest("[data-close]"))) closeModal(modal.id);
  });
  document.addEventListener("keydown", e => {
    if (e.key === "Escape" && openModalId() && !e.defaultPrevented) closeModal(openModalId());
  });

  // Styled yes/no question. Resolves to true or false.
  function ask(title, text, okLabel) {
    return new Promise(resolve => {
      $("cfTitle").textContent = title;
      $("cfText").textContent = text;
      $("cfOk").textContent = okLabel;
      let answer = false;
      $("cfOk").onclick = () => { answer = true; closeModal("confirm"); };
      $("confirm").addEventListener("closed", () => resolve(answer), { once: true });
      openModal("confirm");
    });
  }

  function toast(text, actionLabel, action) {
    clearTimeout(toastTimer);
    $("toastText").textContent = text;
    const button = $("toastAction");
    button.hidden = !action;
    button.textContent = actionLabel || "";
    button.onclick = () => { $("toast").hidden = true; action(); };
    $("toast").hidden = false;
    toastTimer = setTimeout(() => { $("toast").hidden = true; }, action ? 6000 : 2500);
  }

  // ---- shared formatting ----
  const ARROWS = { UP: "↑", DOWN: "↓", LEFT: "←", RIGHT: "→" };
  const NAMES = { SPACE: "Space", ENTER: "Enter", ESC: "Esc", TAB: "Tab", BKSP: "⌫", PGUP: "PgUp", PGDN: "PgDn" };
  const keyLabel = token => ARROWS[token] || NAMES[token] || token || "";
  const buttonName = id => t("btn." + id);
  const rideLabel = ride => ride.name + (ride.batt != null ? " · " + t("ride.battery", { pct: ride.batt }) : "");

  return { $, el, on, emit, t, setLang, startLang, send, connect, state, openModal, closeModal, openModalId,
           ask, toast, keyLabel, buttonName, rideLabel, get lang() { return lang; } };
})();
