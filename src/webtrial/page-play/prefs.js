/* Preferences and About (docs/design/web-ui-trial.md, "Preferences and About"). The rows, their names, choices and
   words are the panel's Preferences (Prefs.cpp: its two columns, the words under a row for the value chosen); the
   values and the words that change (the device playing, the controller, the MCP server, the CPU lines, the version)
   are the synth's: the link's topic prefs, set by prefs.set { key, value }. Audio and MIDI is the standalone's own
   device setup, the topic audio and audio.set, audio.midi, in the box in place of the rows (the panel opened a window
   of its own). Opened by the gear, over the views as the sound browser; About by the logo, a small box beside it.
   A refusal is said on the hint line (Link.act). */
Link.ready.then(() => {
  "use strict";
  const make = (tag, cls, text) => {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const views = document.getElementById("views");
  const ELLIPSIS = "\u2026";

  // the choices of a row: [value, words]; the words under it for the value chosen (Prefs.cpp's says)
  const ROWS = [
    { key: "saveSound", label: "Sound", column: 0, button: "Save sound" + ELLIPSIS, open: () => { show(false); if (window.SaveSound) window.SaveSound.open(); } },
    { key: "audio", label: "Audio and MIDI", column: 0, when: (p) => p.audio !== null, button: "Audio and MIDI settings" + ELLIPSIS, open: () => sheet(true),
      says: (p) => p.audio },
    { key: "controller", label: "MIDI controller", column: 0, button: "Set up" + ELLIPSIS, open: () => { show(false); Link.act("controller.open", {}, "MIDI controller"); },
      says: (p) => p.controller },
    { key: "keyboard", label: "Keyboard size", column: 0, choices: [[0, "Off"], [25, "25"], [37, "37"], [49, "49"], [61, "61"], [88, "88"]], says: (p) => p.keyboardSays },
    { key: "clock", label: "MIDI clock in", column: 0, when: (p) => p.clock !== null, choices: [[0, "Off"], [1, "Tempo"], [2, "Tempo + Start/Stop"]],
      says: (p) => (p.clockBpm > 0 ? "Following a MIDI clock: " + p.clockBpm.toFixed(1) + " BPM."
        : ["Off: the app's own tempo.", "Follows a clock's tempo; keeps it when the clock stops.", "Follows a clock's tempo, Start and Stop."][p.clock]) },
    { key: "reset", label: "Reset", column: 0 },
    { key: "quality", label: "Quality", column: 0, choices: [["standard", "Standard"], ["high", "High"]],
      says: (p) => (p.quality === "high" ? "High: cleaner highs, about twice the CPU." : "Standard: the usual sound and CPU.") },
    { key: "multicore", label: "Multicore", column: 1, choices: [[true, "Auto"], [false, "Off"]],
      says: (p) => (p.multicore ? "Auto: voices run on several CPU cores." : "Off: everything on the audio thread.") },
    { key: "velocity", label: "Velocity curve", column: 1, choices: [[0, "Soft"], [1, "Normal"], [2, "Hard"]],
      says: (p) => ["Full volume with light playing.", "Linear.", "Needs harder playing for full volume."][p.velocity] },
    { key: "theme", label: "Theme", column: 1, choices: [["ice", "Ice"], ["fresh", "Fresh"]] },
    { key: "valueArcs", label: "Knob value arcs", column: 1, choices: [[true, "On"], [false, "Off"]] },
    // the sizes the synth offers; none lit after a corner drag to another size
    { key: "windowSize", label: "Window size", column: 1, choices: (p) => (p.windowSizes || []).map((n) => [n, String(n)]), says: (p) => p.windowSizeSays },
    { key: "mcp", label: "MCP server", column: 1, when: (p) => p.mcp !== null, choices: [[false, "Off"], [true, "On"]], value: (p) => p.mcp.on, says: (p) => p.mcp.says },
  ];
  const LOOKS = { ice: "panel-ice", fresh: "panel-fresh" };

  // the box: its head (shared/box.js), the rows' two columns or the device setup, the foot with the CPU lines and the version
  const el = make("cs-box", "prefs");
  for (const [k, v] of Object.entries({ id: "prefs", part: "prefs", "data-box": "views", "data-box-title": "Preferences", hidden: "" })) el.setAttribute(k, v);
  const columns = make("div", "box-columns"), cols = [make("div", "box-column"), make("div", "box-column")];
  columns.append(...cols);
  const devices = make("div", "prefs-devices");
  devices.hidden = true;
  const foot = make("div", "box-foot prefs-foot"), cpu = make("div", "prefs-cpu"), version = make("span", "prefs-version");
  foot.append(make("span", "box-label", "CPU"), cpu, version);
  el.append(columns, devices, foot);
  views.append(el);
  let p = null, asking = false, stop = null, stopAudio = null;
  const box = Box.wire(el, { escape: () => (devices.hidden ? show(false) : sheet(false)), close: () => show(false) });

  function show(on) {
    box.show(on);
    if (!on) { asking = false; sheet(false); if (stop) { stop(); stop = null; } return; }
    if (!stop) stop = Link.subscribe("prefs", (x) => { p = x; draw(); });
  }
  function choiceRow(r) {
    const seg = make("span", "cs-seg");
    const now = r.value ? r.value(p) : p[r.key];
    for (const [value, words] of typeof r.choices === "function" ? r.choices(p) : r.choices) {
      const b = make("cs-button", "", words);
      b.setAttribute("part", "prefs." + r.key + "." + String(value).toLowerCase());
      b.toggleAttribute("chosen", now === value);
      b.addEventListener("click", () => Link.act("prefs.set", { key: r.key, value }, r.label));
      seg.append(b);
    }
    return seg;
  }
  function button(words, part, fn) {
    const b = make("cs-button", "", words);
    b.setAttribute("part", part);
    b.addEventListener("click", fn);
    return b;
  }
  function draw() {
    if (!p) return;
    for (const c of cols) c.replaceChildren();
    for (const r of ROWS) {
      if (r.when && !r.when(p)) continue;
      const row = make("div", "box-setting"), controls = make("div", "box-row");
      row.dataset.key = r.key;
      row.append(make("div", "box-label", r.label));
      let says = r.says ? r.says(p) : "";
      if (r.key === "reset") {
        if (asking) {
          controls.append(button("Reset", "prefs.reset.yes", () => { asking = false; Link.act("sound.reset", {}, "Reset").then((x) => { if (x && x.ok !== false) show(false); }); }),
                          button("Cancel", "prefs.reset.no", () => { asking = false; draw(); }));
          says = "Loads the default sound and clears layer B. Continue?";
        } else controls.append(button("Reset sound" + ELLIPSIS, "prefs.reset", () => { asking = true; draw(); }));
      } else if (r.choices) controls.append(choiceRow(r));
      else controls.append(button(r.button, "prefs." + r.key, r.open));
      row.append(controls);
      if (says) row.append(make("div", "box-says", says));
      cols[r.column].append(row);
    }
    cpu.replaceChildren(...(p.cpu || []).map((line) => make("div", "", line)));
    version.textContent = p.version || "";
    about.version.textContent = p.version || "";
  }
  // the theme is the page's look at start and at once on each change, Preferences open or not (prefs.set from the box,
  // the MCP server or another window): its own lasting subscription, the box's ends when it closes
  function applyLook(theme) {
    const look = LOOKS[theme], panel = document.querySelector("cs-panel");
    if (look && panel && panel.getAttribute("look") !== look) CS.set("look", look);
  }
  // Knob value arcs Off: the round knobs without their track and value arc (style.css), the same way
  CS.ready.then(() => Link.subscribe("prefs", (x) => {
    applyLook(x && x.theme);
    document.documentElement.classList.toggle("value-arcs-off", !!x && x.valueArcs === false);
  }));

  /* Audio and MIDI: the standalone's devices (its AudioDeviceManager, the panel's settings window): the device type,
     the output, the sample rate and the buffer size the device offers, each MIDI input on or off; the device
     playing, or why none, under them. Escape or Back returns to the rows. */
  function sheet(on) {
    devices.hidden = !on;
    columns.hidden = on;
    box.title(on ? "Audio and MIDI" : "Preferences");
    if (!on) { if (stopAudio) { stopAudio(); stopAudio = null; } return; }
    if (!stopAudio) stopAudio = Link.subscribe("audio", drawDevices);
  }
  function drop(id, words, list, chosen, pick) {
    const b = make("cs-button", "box-drop", words);
    b.setAttribute("shows", "#" + id);
    b.setAttribute("part", "prefs." + id);
    const menu = make("cs-menu");
    menu.setAttribute("id", id);
    for (const v of list) {
      const i = make("cs-item", "", String(v));
      i.toggleAttribute("chosen", v === chosen);
      i.addEventListener("click", () => pick(v));
      menu.append(i);
    }
    return [b, menu];
  }
  function drawDevices(a) {
    devices.replaceChildren();
    if (!a || a.absent) { devices.append(make("div", "box-says", "The host's: its own audio and MIDI settings.")); return; }
    const set = (args, what) => Link.act("audio.set", args, what);
    const row = (label, ...controls) => {
      const r = make("div", "box-setting"), c = make("div", "box-row");
      c.append(...controls);
      r.append(make("div", "box-label", label), c);
      devices.append(r);
    };
    row("Device type", ...drop("audioType", a.type, a.types, a.type, (v) => set({ type: v }, "Device type")));
    row("Output", ...drop("audioOutput", a.output, a.outputs, a.output, (v) => set({ output: v }, "Output")));
    const seg = (list, now, key, label, words) => {
      const s = make("span", "cs-seg");
      for (const v of list) {
        const b = make("cs-button", "", words(v));
        b.toggleAttribute("chosen", v === now);
        b.addEventListener("click", () => set({ [key]: v }, label));
        s.append(b);
      }
      return s;
    };
    row("Sample rate", seg(a.rates, a.rate, "rate", "Sample rate", (v) => (v / 1000).toFixed(1) + " kHz"));
    row("Buffer size", seg(a.buffers, a.buffer, "buffer", "Buffer size", (v) => String(v)));
    const inputs = a.midiInputs.map((m) => {
      const b = make("cs-button", "", m.name);
      b.setAttribute("part", "prefs.midi." + m.id);
      b.toggleAttribute("chosen", !!m.on);
      b.setAttribute("hint", m.name + (m.on ? ": on \u00B7 click: off" : ": off \u00B7 click: on"));
      b.addEventListener("click", () => Link.act("audio.midi", { id: m.id, on: !m.on }, "MIDI input"));
      return b;
    });
    row("MIDI inputs", ...(inputs.length ? inputs : [make("span", "box-says", "No MIDI input found.")]));
    devices.append(make("div", "box-says", a.says || ""));
    const back = button("\u2039 Back", "prefs.devices.back", () => sheet(false));
    devices.append(back);
  }

  // the gear opens it; prefs=1 in the address from the start (to look at it in a plain browser), prefs=audio with
  // Audio and MIDI open
  const gear = document.querySelector('cs-topbar [part="prefs"]');
  if (gear) {
    gear.setAttribute("hint", "Preferences");
    gear.addEventListener("click", () => show(!box.shown()));
  }

  /* About (AboutBox.cpp): CoolSynth, the version, Close; beside the logo, a click outside or Escape closes it, the
     logo's click again too */
  const aboutEl = make("cs-box", "about");
  for (const [k, v] of Object.entries({ id: "about", part: "about", "data-box": "beside", "data-box-title": "CoolSynth", hidden: "" })) aboutEl.setAttribute(k, v);
  const about = { version: make("div", "about-version") };
  const aboutClose = make("cs-button", "", "Close");
  aboutClose.setAttribute("part", "about.close");
  const aboutFoot = make("div", "box-row about-foot");
  aboutFoot.append(aboutClose);
  aboutEl.append(about.version, aboutFoot);
  views.append(aboutEl);
  const aboutBox = Box.wire(aboutEl);
  aboutClose.addEventListener("click", () => aboutBox.show(false));
  const logo = document.querySelector('cs-topbar [part="logo"]');
  const showAbout = (on) => {
    if (on && !p) Link.subscribe("prefs", (x) => { if (!p) { p = x; about.version.textContent = x.version || ""; } });
    aboutBox.show(on);
    if (on) Box.place(aboutEl, logo);
  };
  if (logo) {
    logo.setAttribute("hint", "About CoolSynth");
    logo.addEventListener("click", () => showAbout(!aboutBox.shown()));
  }
  // a press outside About closes it (not the logo's own, which toggles it)
  document.addEventListener("pointerdown", (ev) => {
    if (!aboutBox.shown() || aboutEl.contains(ev.target) || (logo && logo.contains(ev.target))) return;
    aboutBox.show(false);
  }, true);

  const q = new URLSearchParams(location.search).get("prefs");
  if (q) { show(true); if (q === "audio") sheet(true); }
  if (new URLSearchParams(location.search).get("about") === "1") showAbout(true);
  window.Prefs = { show, sheet, about: showAbout };
});
