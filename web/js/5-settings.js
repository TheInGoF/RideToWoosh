"use strict";
// Settings view: Wi-Fi, update, Bluetooth, device.
(() => {
  const { $, t, on, send, state, ask } = App;

  const badge = (id, text, kind) => { $(id).textContent = text; $(id).className = "badge " + (kind || ""); };
  const pressed = (seg, attr, value) => $(seg).querySelectorAll("button").forEach(b =>
    b.setAttribute("aria-pressed", b.dataset[attr] === value));

  function duration(seconds) {
    const d = Math.floor(seconds / 86400), h = Math.floor(seconds % 86400 / 3600), m = Math.floor(seconds % 3600 / 60);
    return d ? t("dev.days", { d, h }) : h ? t("dev.hours", { h, m }) : t("dev.minutes", { m });
  }

  function renderWifi(wifi) {
    const name = wifi.ssid;
    let text, kind = "", label;
    if (wifi.sta === "connected") { text = t("wifi.connected", { ssid: name }); label = t("wifi.badgeOn"); kind = "ok"; }
    else if (wifi.sta === "connecting") { text = t("wifi.connecting", { ssid: name }); label = t("wifi.badgeBusy"); kind = "warn"; }
    else if (wifi.sta === "failed") { text = t("wifi.failed", { ssid: name }) + " " + t("wifi.reason." + (wifi.fail || "other")); label = t("wifi.badgeOff"); kind = "warn"; }
    else { text = t("wifi.none"); label = t("wifi.badgeNone"); }
    $("wifiText").textContent = text;
    badge("wifiBadge", label, kind);
    $("wifiAp").hidden = !wifi.ap;
    $("wifiAp").textContent = t("wifi.apOn", { ssid: wifi.apSsid });
    $("wifiSetup").textContent = name ? t("wifi.change") : t("wifi.setup");
    $("wifiSetup").classList.toggle("primary", wifi.sta !== "connected");
    $("wifiForget").hidden = !name;
  }

  function renderUpdate() {
    const dev = state.dev, upd = state.upd;
    if (!dev) return;
    const online = dev.wifi.sta === "connected";
    let text, label = "", kind = "";
    if (!dev.cfg.ota) text = t("upd.noOta");
    else if (upd.s === "checking") text = t("upd.checking");
    else if (upd.s === "available") {
      text = t("upd.available", { v: upd.latest }) + (dev.cfg.failedVersion === upd.latest ? " " + t("upd.failedBefore") : "");
      label = t("upd.badgeNew"); kind = "new";
    }
    else if (upd.s === "downloading") text = t("upd.downloading", { pct: upd.pct });
    else if (upd.s === "done") text = t("upd.done");
    else if (upd.s === "error") { text = t("upd.error") + " " + t("upd.err." + (upd.err || "other")); kind = "warn"; label = t("upd.badgeError"); }
    else if (!online) text = t("upd.needWifi");
    else if (upd.s === "uptodate") { text = t("upd.uptodate"); label = t("upd.badgeOk"); kind = "ok"; }
    else text = t("upd.idle");
    $("updText").textContent = t("upd.installed", { v: dev.fw }) + " " + text;
    badge("updBadge", label, kind);

    const busy = upd.s === "checking" || upd.s === "downloading" || upd.s === "done";
    $("updBar").hidden = upd.s !== "downloading";
    $("updBar").firstElementChild.style.width = (upd.pct || 0) + "%";
    $("updNotesBox").hidden = !(upd.s === "available" && upd.notes);
    $("updNotes").textContent = upd.notes || "";
    $("updLink").href = "https://github.com/" + dev.repo + "/releases/tag/v" + upd.latest;
    $("updInstall").hidden = upd.s !== "available";
    $("updInstall").textContent = t("upd.install", { v: upd.latest });
    $("updCheck").disabled = busy || !online || !dev.cfg.ota;
    $("autoUpdate").checked = !!dev.cfg.autoUpdate;
  }

  function render() {
    const dev = state.dev;
    if (!dev) return;
    renderWifi(dev.wifi);
    renderUpdate();
    $("btRide").textContent = dev.ride.on
      ? dev.ride.name + (dev.ride.batt != null ? " · " + t("ride.battery", { pct: dev.ride.batt }) : "")
      : t("ride.searching");
    $("btHid").textContent = dev.hid.on
      ? t("conn.on") + (dev.hid.addr ? " · " + dev.hid.addr + (dev.hid.priv ? " " + t("hid.private") : "") : "")
      : t("hid.waiting");
    pressed("modeSeg", "hold", dev.cfg.hold ? "1" : "0");
    pressed("langSeg", "lang", App.lang);
    $("devFw").textContent = dev.fw;
    $("devHelp").href = "https://github.com/" + dev.repo + "#readme";
    $("devAddr").textContent = dev.wifi.sta === "connected" ? "http://" + dev.host + ".local · " + dev.wifi.ip : "http://192.168.4.1";
    $("devUp").textContent = duration(dev.up);
    $("devHeap").textContent = Math.round(dev.heap / 1024) + " kB";
  }

  // ---- actions ----
  $("wifiSetup").addEventListener("click", () => App.emit("wizard", "net"));
  $("wifiForget").addEventListener("click", async () => {
    if (await ask(t("wifi.forgetTitle"), t("wifi.forgetText", { ap: state.dev.wifi.apSsid }), t("wifi.forget"))) send({ t: "wifi_forget" });
  });
  $("apPassForm").addEventListener("submit", e => {
    e.preventDefault();
    send({ t: "cfg", apPass: $("apPass").value });
    $("apPass").value = "";
    App.toast(t("wifi.apPassSaved"));
  });

  $("updCheck").addEventListener("click", () => send({ t: "upd_check" }));
  $("updInstall").addEventListener("click", async () => {
    const riding = state.dev.ride.on ? " " + t("upd.confirmRiding") : "";
    if (await ask(t("upd.confirmTitle", { v: state.upd.latest }), t("upd.confirmText") + riding, t("upd.confirmOk"))) send({ t: "upd_install" });
  });
  $("autoUpdate").addEventListener("change", e => send({ t: "cfg", autoUpdate: e.target.checked }));
  $("uploadForm").addEventListener("submit", async e => {
    e.preventDefault();
    const file = $("fwFile").files[0];
    if (!file || !(await ask(t("upd.confirmTitle", { v: file.name }), t("upd.confirmText"), t("upd.confirmOk")))) return;
    const body = new FormData();
    body.append("firmware", file);
    App.toast(t("upd.uploading"));
    const submit = e.target.querySelector("button");
    submit.disabled = true;
    try {
      const reply = await fetch("/update", { method: "POST", body, headers: { "X-Requested-With": "RideToWoosh" } });
      App.toast(reply.ok ? t("upd.done") : t("upd.error") + " " + t("upd.err.flash"));
    } catch (_) {
      App.toast(t("upd.error") + " " + t("upd.err.connect"));
    }
    submit.disabled = false;
  });

  $("modeSeg").addEventListener("click", e => {
    const b = e.target.closest("button");
    if (b) send({ t: "cfg", hold: b.dataset.hold === "1" });
  });
  $("btForget").addEventListener("click", async () => {
    if (await ask(t("bt.forgetTitle"), t("bt.forgetHint"), t("bt.forget"))) send({ t: "bt_forget" });
  });
  $("langSeg").addEventListener("click", e => {
    const b = e.target.closest("button");
    if (b) App.setLang(b.dataset.lang);
  });
  $("restart").addEventListener("click", async () => {
    if (await ask(t("dev.restartTitle"), t("dev.restartText"), t("dev.restart"))) send({ t: "restart" });
  });

  on("state", render);
  on("upd", renderUpdate);
  on("lang", render);
})();
