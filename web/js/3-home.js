"use strict";
// Start view: connection cards, the key that is being sent, history.
(() => {
  const { $, el, t, on, state, keyLabel, buttonName } = App;
  const LOG_MAX = 50;
  let pressed = [];

  function renderConnections() {
    const dev = state.dev;
    const ride = (dev && state.online && dev.ride) || {};
    const hid = (dev && state.online && dev.hid) || {};

    $("cRide").classList.toggle("on", !!ride.on);
    $("rideState").textContent = ride.on ? t("conn.on") : t("ride.searching");
    $("rideDetail").textContent = ride.on
      ? ride.name + (ride.batt != null ? " · " + t("ride.battery", { pct: ride.batt }) : "")
      : t("ride.help");

    $("cHid").classList.toggle("on", !!hid.on);
    $("hidState").textContent = hid.on ? t("conn.on") : t("hid.waiting");
    $("hidDetail").textContent = hid.on ? t("hid.onDetail") : t("hid.help", { name: (dev && dev.hid.name) || "RideToWooshHID" });
  }

  function renderLive() {
    const line = $("liveKey");
    line.textContent = "";
    if (!pressed.length) return;
    const keys = [...new Set(pressed.map(id => state.map[id]).filter(Boolean))];
    if (!keys.length) { line.textContent = t("live.noKey"); return; }
    line.append(t("live.sends"), ...keys.map(k => el("kbd", null, keyLabel(k))));
  }

  function logPress(id) {
    const key = state.map[id];
    const row = el("li", null,
      el("time", null, new Date().toLocaleTimeString(App.lang, { hour: "2-digit", minute: "2-digit", second: "2-digit" })),
      el("span", { "data-btn": id }, buttonName(id)),
      key ? el("kbd", null, keyLabel(key)) : el("span", { class: "none" }, "–"));
    const log = $("log");
    log.prepend(row);
    while (log.children.length > LOG_MAX) log.lastChild.remove();
    $("logEmpty").hidden = true;
  }

  function renderNotice() {
    const upd = state.upd;
    const notice = $("updNotice");
    notice.hidden = upd.s !== "available";
    if (!notice.hidden) notice.textContent = t("upd.notice", { v: upd.latest });
    const wifi = state.dev && state.dev.wifi;
    $("wifiNotice").hidden = !(wifi && wifi.sta === "failed");
    if (wifi) $("wifiNotice").textContent = t("wifi.failed", { ssid: wifi.ssid });
  }

  on("btn", ids => {
    ids.filter(id => !pressed.includes(id)).forEach(logPress);
    pressed = ids;
    renderLive();
  });
  on("map", renderLive);
  on("state", () => { renderConnections(); renderNotice(); });
  on("online", () => { if (!state.online) pressed = []; renderConnections(); renderLive(); });
  on("upd", renderNotice);
  on("lang", () => {
    renderConnections(); renderLive(); renderNotice();
    $("log").querySelectorAll("[data-btn]").forEach(n => { n.textContent = buttonName(n.dataset.btn); });
  });
  $("updNotice").addEventListener("click", () => App.emit("go", "settings"));
  $("wifiNotice").addEventListener("click", () => App.emit("go", "settings"));
})();
