"use strict";
// The live drawing of the handlebar. Each button is a <g class="cbtn"
// data-btn="ID"> that lights up while pressed; a tap on it opens the key
// picker for that button.
const Cockpit = (() => {
  const { t, emit } = App;

  const rect = (id, x, y, w, h, label, cls, size) =>
    `<g class="cbtn ${cls || ""}" data-btn="${id}" tabindex="0" role="button"><rect class="kc" x="${x}" y="${y}" width="${w}" height="${h}" rx="${cls ? 9 : 6}"/>` +
    `<text class="kl" x="${x + w / 2}" y="${y + h / 2}"${size ? ` style="font-size:${size}px"` : ""}>${label}</text></g>`;
  const round = (id, cx, cy, label, size) =>
    `<g class="cbtn" data-btn="${id}" tabindex="0" role="button"><circle class="kc" cx="${cx}" cy="${cy}" r="14"/>` +
    `<text class="kl" x="${cx}" y="${cy}"${size ? ` style="font-size:${size}px"` : ""}>${label}</text></g>`;

  function markup() {
    const L = k => t("cockpit." + k);
    const pod = x => `<rect x="${x}" y="70" width="160" height="220" rx="26" fill="url(#pod)" stroke="#2a3a4e" stroke-width="2"/>`;
    const stem = x => `<rect x="${x}" y="52" width="14" height="26" rx="4" fill="#0c131d" stroke="#22303f" stroke-width="1.5"/>`;
    const label = (x, y, key) => `<text class="sec" x="${x}" y="${y}">${L(key)}</text>`;
    return `<svg viewBox="30 30 420 270" role="img" aria-label="${L("aria")}">
<style>
.kc{fill:#0e1622;stroke:#2c3d52;stroke-width:1.5;transition:fill .05s}
.kl{fill:#9aa9bd;font:700 13px -apple-system,Helvetica,Arial,sans-serif;text-anchor:middle;dominant-baseline:central;pointer-events:none}
.sec{fill:#6f8098;font:700 9px -apple-system,Helvetica,Arial,sans-serif;letter-spacing:.1em;text-transform:uppercase;text-anchor:middle}
.cbtn:hover .kc,.cbtn:focus-visible .kc{stroke:#19b6ff}
.cbtn:focus{outline:none}
.lever .kc{fill:#3a2512;stroke:#7c4a1f}
.lever .kl{fill:#e8a06a}
.cbtn.on .kc{fill:#fc6719;stroke:#ff8a3d}
.cbtn.on .kl{fill:#160a00}
</style>
<defs><linearGradient id="pod" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1b2737"/><stop offset="1" stop-color="#121b27"/></linearGradient></defs>
<rect x="60" y="40" width="360" height="16" rx="8" fill="#0c131d" stroke="#22303f" stroke-width="1.5"/>
${stem(113)}${stem(353)}${pod(40)}${pod(280)}
${label(120, 86, "dpad")}
${rect("UP_BTN", 107, 91, 26, 26, "▲")}${rect("LEFT_BTN", 80, 118, 26, 26, "◀")}
${rect("RIGHT_BTN", 134, 118, 26, 26, "▶")}${rect("DOWN_BTN", 107, 145, 26, 26, "▼")}
${label(120, 186, "shift")}
${rect("SHFT_UP_L_BTN", 58, 192, 58, 26, L("up"), "", 10)}${rect("SHFT_DN_L_BTN", 124, 192, 58, 26, L("down"), "", 10)}
${rect("STEER_LL_BTN", 56, 228, 61, 30, "◀", "lever")}${rect("STEER_LR_BTN", 123, 228, 61, 30, "▶", "lever")}
${round("AUX_L_BTN", 120, 273, L("aux"), 8)}
${label(360, 86, "buttons")}
${round("Y_BTN", 360, 104, "Y")}${round("Z_BTN", 333, 131, "Z")}${round("A_BTN", 387, 131, "A")}${round("B_BTN", 360, 158, "B")}
${label(360, 186, "shift")}
${rect("SHFT_UP_R_BTN", 298, 192, 58, 26, L("up"), "", 10)}${rect("SHFT_DN_R_BTN", 364, 192, 58, 26, L("down"), "", 10)}
${rect("STEER_RL_BTN", 296, 228, 61, 30, "◀", "lever")}${rect("STEER_RR_BTN", 363, 228, 61, 30, "▶", "lever")}
${round("AUX_R_BTN", 360, 273, L("aux"), 8)}
</svg>`;
  }

  let host = null, pressed = [];

  function highlight(ids) {
    pressed = ids;
    if (!host) return;
    host.querySelectorAll(".cbtn").forEach(g => g.classList.toggle("on", ids.includes(g.dataset.btn)));
  }
  function render() {
    host.innerHTML = markup();
    host.querySelectorAll(".cbtn").forEach(g =>
      g.setAttribute("aria-label", App.buttonName(g.dataset.btn)));
    highlight(pressed);
  }
  function mount(container) {
    host = container;
    const pick = e => { const g = e.target.closest(".cbtn"); if (g) emit("pick", g.dataset.btn); };
    host.addEventListener("click", pick);
    host.addEventListener("keydown", e => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); pick(e); } });
    App.on("lang", render);
    App.on("btn", highlight);
    render();
  }
  return { mount };
})();
