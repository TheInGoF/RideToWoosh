"use strict";
// Keys view: which key each button types. Every change is stored on the
// stick at once; "Undo" in the toast brings the previous mapping back.
(() => {
  const { $, el, t, on, send, state, keyLabel, buttonName } = App;

  const GROUPS = [
    ["shiftL", ["SHFT_UP_L_BTN", "SHFT_DN_L_BTN"]],
    ["shiftR", ["SHFT_UP_R_BTN", "SHFT_DN_R_BTN"]],
    ["dpad", ["UP_BTN", "DOWN_BTN", "LEFT_BTN", "RIGHT_BTN"]],
    ["action", ["Y_BTN", "Z_BTN", "A_BTN", "B_BTN"]],
    ["levers", ["STEER_LL_BTN", "STEER_LR_BTN", "STEER_RL_BTN", "STEER_RR_BTN"]],
    ["aux", ["AUX_L_BTN", "AUX_R_BTN"]],
  ];
  const ALL = GROUPS.flatMap(g => g[1]);
  const PRESETS = {
    MyWhoosh: { SHFT_UP_L_BTN: "i", SHFT_DN_L_BTN: "k", SHFT_UP_R_BTN: "i", SHFT_DN_R_BTN: "k",
                LEFT_BTN: "LEFT", RIGHT_BTN: "RIGHT", UP_BTN: "UP", DOWN_BTN: "DOWN" },
    Zwift: { SHFT_UP_L_BTN: "UP", SHFT_DN_L_BTN: "DOWN", SHFT_UP_R_BTN: "UP", SHFT_DN_R_BTN: "DOWN",
             LEFT_BTN: "LEFT", RIGHT_BTN: "RIGHT", UP_BTN: "UP", DOWN_BTN: "DOWN", A_BTN: "SPACE" },
  };
  // The same key on a left/right pair is intended, not a conflict.
  const PAIR = { SHFT_UP_R_BTN: "SHFT_UP_L_BTN", SHFT_DN_R_BTN: "SHFT_DN_L_BTN", AUX_R_BTN: "AUX_L_BTN",
                 STEER_RL_BTN: "STEER_LL_BTN", STEER_RR_BTN: "STEER_LR_BTN" };
  const SPECIAL = ["LEFT", "UP", "DOWN", "RIGHT", "SPACE", "ENTER", "ESC", "TAB"];
  const MORE = ["PGUP", "PGDN", "BKSP", "-", "=", "[", "]", ",", ".", "/",
                "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"];
  let target = null, pressed = [];

  // ---- mapping list ----
  function buildGroups() {
    const host = $("groups");
    host.textContent = "";
    for (const [group, ids] of GROUPS) {
      host.append(el("section", { class: "group" },
        el("h2", null, t("groups." + group)),
        el("div", { class: "maprows" }, ...ids.map(id =>
          el("div", { class: "maprow", "data-btn": id },
            el("span", { class: "name" }, buttonName(id), el("span", { class: "dup" }, t("keys.duplicate"))),
            el("button", { class: "cap", type: "button", onclick: () => openPicker(id) }))))));
    }
    renderMap();
  }

  function renderMap() {
    const users = {};
    for (const id of ALL) {
      const key = state.map[id];
      if (key) (users[key] = users[key] || new Set()).add(PAIR[id] || id);
    }
    document.querySelectorAll(".maprow").forEach(row => {
      const id = row.dataset.btn, key = state.map[id] || "";
      const cap = row.querySelector(".cap");
      cap.textContent = key ? keyLabel(key) : t("keys.none");
      cap.classList.toggle("empty", !key);
      cap.setAttribute("aria-label", buttonName(id) + ": " + (key ? keyLabel(key) : t("keys.none")) + ". " + t("keys.change"));
      row.classList.toggle("conflict", !!key && users[key].size > 1);
    });
    markActive();
  }
  function markActive() {
    document.querySelectorAll(".maprow").forEach(row => row.classList.toggle("active", pressed.includes(row.dataset.btn)));
  }

  function change(next, message) {
    const previous = { ...state.map };
    state.map = next;
    renderMap();
    send({ t: "setmap", map: next });
    App.toast(message, t("undo"), () => { state.map = previous; renderMap(); send({ t: "setmap", map: previous }); });
  }
  const assign = (id, token) => {
    if ((state.map[id] || "") === token) return;
    change({ ...state.map, [id]: token }, t("saved"));
  };

  // ---- key picker ----
  function pickerKey(token) {
    return el("button", { class: "pkkey", type: "button", "data-key": token,
                          onclick: () => choose(token) }, keyLabel(token).toUpperCase());
  }
  function buildPicker() {
    const fill = (id, tokens) => $(id).replaceChildren(...tokens.map(pickerKey));
    fill("pkSpecial", SPECIAL);
    fill("pkLetters", "abcdefghijklmnopqrstuvwxyz".split(""));
    fill("pkNumbers", "1234567890".split(""));
    fill("pkMore", MORE);
  }
  function openPicker(id) {
    if (!ALL.includes(id)) return;
    target = id;
    $("pkTitle").textContent = t("picker.title", { name: buttonName(id) });
    const current = state.map[id] || "";
    $("picker").querySelectorAll(".pkkey").forEach(b => b.setAttribute("aria-pressed", b.dataset.key === current));
    App.openModal("picker");
  }
  function choose(token) {
    const id = target;
    App.closeModal("picker");
    if (id) assign(id, token);
  }
  $("picker").addEventListener("closed", () => { target = null; });
  $("pkClear").addEventListener("click", () => choose(""));

  // A real keyboard works too: press the key you want.
  const NAMED = { ArrowUp: "UP", ArrowDown: "DOWN", ArrowLeft: "LEFT", ArrowRight: "RIGHT", " ": "SPACE",
                  Enter: "ENTER", Tab: "TAB", PageUp: "PGUP", PageDown: "PGDN" };
  document.addEventListener("keydown", e => {
    if (App.openModalId() !== "picker" || e.ctrlKey || e.metaKey || e.altKey) return;
    if (e.key === "Escape") return;                         // closes the dialog
    const onControl = e.target.closest("button,summary");
    if (onControl && (e.key === "Enter" || e.key === " " || e.key === "Tab")) return;   // normal operation
    let token = NAMED[e.key];
    if (!token && /^F([1-9]|1[0-2])$/.test(e.key)) token = e.key;
    if (!token && e.key === "Backspace") token = "";
    if (!token && e.key.length === 1 && /^[\x21-\x7e]$/.test(e.key)) token = e.key.toLowerCase();
    if (token === undefined) return;
    e.preventDefault();
    choose(token);
  });

  document.addEventListener("click", e => {
    const chip = e.target.closest("[data-preset]");
    if (!chip) return;
    const preset = PRESETS[chip.dataset.preset];
    change(Object.fromEntries(ALL.map(id => [id, preset[id] || ""])), t("keys.presetLoaded", { name: chip.dataset.preset }));
  });

  on("map", renderMap);
  on("btn", ids => { pressed = ids; markActive(); });
  on("lang", buildGroups);
  buildPicker();
  on("pick", openPicker);
})();
