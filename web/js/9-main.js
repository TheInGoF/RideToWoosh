"use strict";
// Navigation and start-up.
(() => {
  const { $, el, t, on } = App;
  const ICONS = {
    home: '<path d="M4 11.5 12 5l8 6.5V19a1 1 0 0 1-1 1h-4.5v-5h-5v5H5a1 1 0 0 1-1-1z"/>',
    keys: '<rect x="2.5" y="6" width="19" height="12" rx="2.5"/><path d="M6 10h.01M9.5 10h.01M13 10h.01M16.5 10h.01M8 14h8"/>',
    settings: '<circle cx="12" cy="12" r="3"/><path d="M12 3v2.5M12 18.5V21M3 12h2.5M18.5 12H21M5.6 5.6l1.8 1.8M16.6 16.6l1.8 1.8M18.4 5.6l-1.8 1.8M7.4 16.6l-1.8 1.8"/>',
  };
  const VIEWS = Object.keys(ICONS);
  let current = "";

  function buildTabs() {
    const tabs = $("tabs");
    tabs.textContent = "";
    for (const view of VIEWS) {
      const button = el("button", { type: "button", "data-view": view, "aria-current": view === current ? "page" : false,
                                    onclick: () => go(view) });
      button.innerHTML = `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${ICONS[view]}</svg>`;
      button.append(el("span", null, t("nav." + view)));
      if (view === "settings") button.append(el("span", { class: "pip", title: t("upd.badgeNew"), hidden: true }));
      tabs.append(button);
    }
    showPip();
  }
  const showPip = () => { $("tabs").querySelector(".pip").hidden = App.state.upd.s !== "available"; };

  function go(view, focus = true) {
    if (!VIEWS.includes(view)) view = "home";
    current = view;
    VIEWS.forEach(v => { $("v-" + v).hidden = v !== view; });
    $("tabs").querySelectorAll("button").forEach(b =>
      b.dataset.view === view ? b.setAttribute("aria-current", "page") : b.removeAttribute("aria-current"));
    if (location.hash.slice(1) !== view) history.replaceState(null, "", "#" + view);
    window.scrollTo(0, 0);
    if (focus) $("h-" + view).focus({ preventScroll: true });
  }

  let shownVersion = "";
  on("state", () => {
    // After an update the stick comes back with a new version.
    const fw = App.state.dev.fw;
    if (shownVersion && shownVersion !== fw) App.toast(t("upd.updated", { v: fw }));
    shownVersion = fw;
  });
  on("go", go);
  on("lang", buildTabs);
  on("upd", showPip);
  window.addEventListener("hashchange", () => go(location.hash.slice(1), false));

  Cockpit.mount($("cockpit"));
  App.setLang(App.startLang());
  go(location.hash.slice(1), false);
  App.connect();
})();
