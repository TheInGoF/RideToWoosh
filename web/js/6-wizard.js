"use strict";
// Wi-Fi set-up assistant: welcome -> choose network -> password -> result.
// Opens by itself while the stick has no Wi-Fi, and from the settings.
(() => {
  const { $, el, t, on, send, state } = App;
  const WAIT_TIMEOUT_MS = 45000;
  let step = "", ssid = "", locked = true, sawConnecting = false, timer = 0, networks = null;

  const body = (...nodes) => { $("wzBody").textContent = ""; $("wzBody").append(...nodes); };
  const button = (label, cls, onclick) => el("button", { class: "btn " + cls, type: "button", onclick }, label);
  const progress = n => $("wzSteps").querySelectorAll("li").forEach((li, i) => li.classList.toggle("done", i < n));

  function show(next) {
    step = next;
    clearTimeout(timer);
    ({ welcome, net, pass, wait, done, fail })[next]();
    const focus = $("wzBody").querySelector("input,[autofocus]");
    if (focus) focus.focus();
  }

  function welcome() {
    progress(0);
    $("wzTitle").textContent = t("wz.welcomeTitle");
    const seg = el("div", { class: "seg", role: "group" },
      ...["de", "en"].map(l => el("button", { type: "button", "aria-pressed": App.lang === l,
        onclick: () => { App.setLang(l); show("welcome"); } }, l === "de" ? "Deutsch" : "English")));
    body(el("p", null, t("wz.welcomeText")), seg,
      el("div", { class: "row" },
        button(t("wz.start"), "primary", () => show("net")),
        button(t("wz.later"), "", () => App.closeModal("wizard"))),
      el("p", { class: "muted" }, t("wz.laterHint")));
  }

  function signalBars(rssi) {
    const level = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -78 ? 2 : 1;
    return el("span", { class: "bars", "aria-hidden": "true" }, ...[1, 2, 3, 4].map(i => el("i", { class: i <= level ? "on" : "" })));
  }

  function net() {
    progress(1);
    $("wzTitle").textContent = t("wz.netTitle");
    if (!networks) send({ t: "scan" });
    const list = !networks
      ? el("div", { class: "waiting" }, el("span", { class: "spinner" }), t("wz.scanning"))
      : networks.length
        ? el("ul", { class: "nets" }, ...networks.map(n => el("li", null,
            el("button", { type: "button", onclick: () => choose(n.ssid, n.lock) },
              signalBars(n.rssi), el("span", { class: "ssid" }, n.ssid),
              n.lock ? el("span", { class: "lock" }, t("wz.secured")) : null))))
        : el("p", { class: "muted" }, t("wz.noNets"));
    const other = el("form", { class: "inline", onsubmit: e => { e.preventDefault(); choose(other.firstChild.value.trim(), true); } },
      el("input", { type: "text", maxlength: 32, required: true, placeholder: t("wz.ssidPlaceholder"),
                    "aria-label": t("wz.ssidPlaceholder"), autocapitalize: "none", autocomplete: "off", spellcheck: "false" }),
      el("button", { class: "btn", type: "submit" }, t("wz.next")));
    body(list,
      el("div", { class: "row" }, button(t("wz.rescan"), "", () => { networks = null; show("net"); })),
      el("details", null, el("summary", null, t("wz.other")), other));
  }

  function choose(name, isLocked) {
    if (!name) return;
    ssid = name;
    locked = isLocked;
    if (locked) show("pass"); else connect("");
  }

  function pass() {
    progress(2);
    $("wzTitle").textContent = t("wz.passTitle");
    const input = el("input", { type: "password", id: "wzPass", maxlength: 64, required: true,
                                autocomplete: "off", autocapitalize: "none", spellcheck: "false" });
    const toggle = el("button", { class: "btn", type: "button", onclick: () => {
      input.type = input.type === "password" ? "text" : "password";
      toggle.textContent = t(input.type === "password" ? "wz.show" : "wz.hide");
    } }, t("wz.show"));
    body(el("form", { onsubmit: e => { e.preventDefault(); connect(input.value); } },
      el("label", { class: "wzlabel", for: "wzPass" }, t("wz.passLabel", { ssid })),
      el("div", { class: "pwrow" }, input, toggle),
      el("div", { class: "row" },
        el("button", { class: "btn primary", type: "submit" }, t("wz.connect")),
        button(t("back"), "", () => show("net")))));
  }

  function connect(password) {
    sawConnecting = false;
    send({ t: "wifi", ssid, pass: password });
    show("wait");
  }

  function wait() {
    progress(3);
    $("wzTitle").textContent = t("wz.waitTitle");
    body(el("div", { class: "waiting" }, el("span", { class: "spinner" }), t("wz.waitText", { ssid })),
      el("p", { class: "muted center" }, t("wz.waitHint")));
    timer = setTimeout(() => show("fail"), WAIT_TIMEOUT_MS);
  }

  function done() {
    progress(3);
    const wifi = state.dev.wifi, url = "http://" + state.dev.host + ".local";
    $("wzTitle").textContent = t("wz.doneTitle");
    body(el("div", { class: "resulticon ok", "aria-hidden": "true" }, "✓"),
      el("p", { class: "big center" }, t("wz.doneText", { ssid: wifi.ssid })),
      el("p", { class: "center" }, t("wz.doneAddr")),
      el("a", { class: "addr", href: url }, url),
      el("p", { class: "muted center" }, t("wz.doneAlt", { ip: wifi.ip }) + " " + (wifi.ap ? t("wz.doneSwitch", { ssid: wifi.ssid }) : "")),
      el("div", { class: "row end" }, button(t("wz.finish"), "primary", () => App.closeModal("wizard"))));
  }

  function fail() {
    progress(2);
    const reason = (state.dev && state.dev.wifi.sta === "failed" && state.dev.wifi.fail) || "other";
    $("wzTitle").textContent = t("wz.failTitle");
    body(el("div", { class: "resulticon bad", "aria-hidden": "true" }, "!"),
      el("p", { class: "big center" }, t("wifi.failed", { ssid })),
      el("p", { class: "center" }, t("wifi.reason." + reason)),
      el("div", { class: "row end" },
        button(t("wz.otherNet"), "", () => show("net")),
        locked ? button(t("wz.retry"), "primary", () => show("pass")) : null));
  }

  on("scan", list => { networks = list; if (step === "net") show("net"); });
  on("state", () => {
    const wifi = state.dev.wifi;
    if (step === "wait") {
      if (wifi.sta === "connecting") sawConnecting = true;
      else if (wifi.sta === "connected" && wifi.ssid === ssid) show("done");
      else if (wifi.sta === "failed" && sawConnecting) show("fail");
    }
    // First visit without Wi-Fi: offer the set-up once.
    if (wifi.sta === "none" && !wifi.ssid && !sessionStorage.getItem("wizardSeen") && !App.openModalId()) open("welcome");
  });
  on("wizard", open);
  $("wizard").addEventListener("closed", () => { step = ""; clearTimeout(timer); });

  function open(first) {
    sessionStorage.setItem("wizardSeen", "1");
    networks = null;
    App.openModal("wizard");
    show(first);
  }
})();
