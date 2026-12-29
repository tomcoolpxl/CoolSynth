/* MIDI controller setup (docs/design/screen.md, "MIDI controller setup"). The page draws it; its words, rows and
   doings are the synth's: the link's topic controller (the rows and their words, the MiniLab driver, the ready setups
   and the one chosen, the learned controls, the guided setup's step) and its actions, made in C++ from the panel
   card's own code (ControllerSetupCard), so Load, Reset, the learned controls' removal and every step of the guided
   setup happen there. Opened by the gear or a control's menu (MIDI controller setup…), over the views as the sound
   browser; the top card stays live above it. Its scripts run in the head, so it starts once the document is there. */
Link.ready.then(() => {
  "use strict";
  const $ = (id) => document.getElementById(id);
  const make = (tag, cls, text) => {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const act = (name, args) => Link.action(name, args || {});
  const button = (words, action, args, hint) => {
    const b = make("cs-button", "", words);
    b.addEventListener("click", () => act(action, args));
    if (hint) b.setAttribute("hint", hint);
    return b;
  };

  // its head, ×, Escape and place over the views (shared/box.js): × closes; Escape the guided setup back to the box
  // first, else the box closes (the panel card's, controller.escape)
  const box = Box.wire($("controller"), { close: () => act("controller.close"), escape: () => act("controller.escape") });
  let state = { open: false };

  function draw(s) {
    state = s || { open: false };
    box.show(!!state.open);
    if (!state.open) return;
    const w = state.words, steps = state.steps || null;
    box.title(steps ? w.guidedTitle : w.title);
    $("controllerCard").hidden = !!steps;
    $("controllerSteps").hidden = !steps;
    if (steps) drawSteps(w, steps);
    else { drawRows(w); drawLearned(w); }
  }

  // the two columns: each row its name, its controls, its words (the synth's rows, in their columns)
  function drawRows(w) {
    const columns = [$("controllerCol0"), $("controllerCol1")];
    for (const c of columns) c.replaceChildren();
    for (const r of state.rows) {
      const row = make("div", "box-setting");
      row.dataset.key = r.key;
      row.append(make("div", "box-label", r.label));
      const controls = make("div", "box-row");
      if (r.key === "presets") {
        const chosen = state.presets[state.chosen];
        const drop = make("cs-button", "box-drop", chosen || w.choose);
        drop.setAttribute("shows", "#controllerPresets");
        const menu = make("cs-menu");
        menu.setAttribute("id", "controllerPresets");
        state.presets.forEach((name, index) => {
          const item = make("cs-item", "", name);
          item.toggleAttribute("chosen", index === state.chosen);
          item.addEventListener("click", () => act("controller.choose", { index }));
          menu.append(item);
        });
        const load = button(w.load, "controller.load");
        load.toggleAttribute("dim", state.chosen < 0);
        controls.append(drop, load, menu);
      } else if (r.key === "guided") controls.append(button(w.start, "controller.guided"));
      else if (r.key === "driver") {
        const seg = make("span", "cs-seg");
        const on = button(w.on, "controller.driver", { on: true }), off = button(w.off, "controller.driver", { on: false });
        on.toggleAttribute("chosen", !!state.driver);
        off.toggleAttribute("chosen", !state.driver);
        seg.append(on, off);
        controls.append(seg);
      } else if (r.key === "reset") {
        if (state.askReset) controls.append(button(w.remove, "controller.reset.remove"), button(w.cancel, "controller.reset.cancel"));
        else controls.append(button(w.resetAll, "controller.reset"));
      }
      if (controls.children.length) row.append(controls);
      row.append(make("div", "box-says", r.says));
      columns[r.column ? 1 : 0].append(row);
    }
  }

  // the learned controls under the columns: the head with the count and Remove all… (asking first), then a row each,
  // or the words for none
  function drawLearned(w) {
    const place = $("controllerLearned"), rows = state.learned || [];
    const head = make("div", "box-row controller-learned-head");
    head.append(make("span", "box-head", w.learnedTitle), make("span", "controller-count", rows.length ? String(rows.length) : w.learnedNone));
    if (state.askLearned) {
      head.append(make("span", "box-ask", state.askLearned), button(w.remove, "controller.learned.removeAll.remove"), button(w.cancel, "controller.learned.removeAll.cancel"));
    } else {
      const all = button(w.removeAllLearned, "controller.learned.removeAll");
      all.toggleAttribute("dim", !rows.length);
      head.append(all);
    }
    if (!rows.length) { place.replaceChildren(head, make("div", "box-says", state.learnedEmpty)); return; }
    const columns = make("div", "controller-learned-row controller-learned-columns");
    columns.append(make("span"), make("span", "", w.controllerColumn), make("span", "", w.movesColumn), make("span", "", w.rangeColumn), make("span"), make("span"));
    const list = make("cs-list", "controller-learned-list");
    rows.forEach((r, i) => {
      const row = make("cs-item", "controller-learned-row");
      row.dataset.id = r.id;
      const listening = state.listening && state.listening.id === r.id;
      // the control's cell: what it is, or while Learn listens "Move a control…" and what was heard so far
      const control = make("span", "controller-control", listening ? state.listening.words : r.control);
      control.toggleAttribute("listening", !!listening);
      // Learn: the next control moved takes the row, its range kept; Cancel while it listens (the old panel's row)
      const learn = button(listening ? w.cancel : w.learn, "controller.learned.learn", { id: r.id },
        listening ? w.cancel + " \u00B7 click" : w.learn + ": move a control to take this row, its range kept \u00B7 click");
      learn.setAttribute("part", "controller.learned.learn." + r.id);
      learn.toggleAttribute("listening", !!listening);
      const remove = button("\u00D7", "controller.learned.remove", { id: r.id }, r.moves + " \u00B7 " + w.remove);
      remove.setAttribute("part", "controller.learned.remove." + r.id);
      row.append(make("span", "", String(i + 1)), control, make("span", "controller-moves", r.moves), range(r, w), learn, remove);
      list.append(row);
    });
    place.replaceChildren(head, columns, list);
  }

  /* A learned row's range (the old panel's): Lowest, the bar from the lower end to the higher, Highest. A field dragged
     up or right raises it, 200 px the whole range, ten times finer with Ctrl; while dragging the words and the bar
     follow (controller.learned.range with preview, the newest once a frame, nothing kept), written once at the
     release as one undo step; a double-click gives back its end of the whole range. Ctrl-click (no move) types an end
     in the setting's own words, as a knob's value is typed: Return writes it (the end's text, lowText or highText, read
     by the setting as its typing box reads it), Escape or leaving keeps it. A range turned round (its high under its
     low) shows as a fading bar. */
  function range(r, w) {
    const cell = make("span", "controller-range");
    const low = make("span", "controller-end", r.low), high = make("span", "controller-end", r.high);
    const bar = make("span", "controller-bar"), swept = make("i");
    bar.append(swept);
    const now = { low: r.lowNorm, high: r.highNorm };
    const drawBar = () => {
      const a = Math.min(now.low, now.high), b = Math.max(now.low, now.high);
      swept.style.left = (100 * a).toFixed(2) + "%";
      swept.style.width = "max(2px, " + (100 * (b - a)).toFixed(2) + "%)";
      bar.toggleAttribute("turned", now.high < now.low);
    };
    drawBar();
    let pending = null, waiting = false;
    const send = () => {
      if (!pending || waiting) return;
      const args = pending;
      pending = null;
      waiting = true;
      act("controller.learned.range", args).then((x) => {
        waiting = false;
        if (x && x.ok !== false && args.preview) { low.textContent = x.low; high.textContent = x.high; }
        if (pending) requestAnimationFrame(send);
      });
    };
    const want = (preview) => {
      pending = { id: r.id, low: now.low, high: now.high, preview };
      if (!preview) { send(); return; }
      requestAnimationFrame(send);
    };
    // an end typed: its words in the link's typing box, Return sends them for the synth to read
    const type = (field, end) => {
      if (field.querySelector("input")) return;
      const was = field.textContent, box = make("input", "link-typing");
      box.value = was.trim();
      field.textContent = "";
      field.append(box);
      box.focus();
      box.select();
      let done = false;
      const close = (text) => {
        if (done) return;
        done = true;
        box.remove();
        field.textContent = was;
        if (text === undefined || !text.trim()) return;
        act("controller.learned.range", { id: r.id, low: now.low, high: now.high, [end + "Text"]: text.trim() }).then((x) => {
          if (!x || x.ok === false) return;
          low.textContent = x.low;
          high.textContent = x.high;
          if (typeof x.lowNorm === "number") { now.low = x.lowNorm; now.high = x.highNorm; drawBar(); }
        });
      };
      box.addEventListener("keydown", (ev) => {
        ev.stopPropagation(); // the page's own keys (the computer keys, the box's Escape) wait
        if (ev.key === "Enter") close(box.value);
        else if (ev.key === "Escape") close();
      });
      box.addEventListener("pointerdown", (ev) => ev.stopPropagation()); // no drag of the end under it
      box.addEventListener("blur", () => close());
    };
    for (const [field, end, words] of [[low, "low", w.lowest], [high, "high", w.highest]]) {
      field.setAttribute("part", "controller.learned." + end + "." + r.id);
      field.setAttribute("hint", words + ": " + field.textContent + " \u00B7 drag: up or right raises it, Ctrl: finer \u00B7 Ctrl-click: type \u00B7 double-click: " + (end === "low" ? "0" : "all the way"));
      let start = null;
      field.addEventListener("pointerdown", (ev) => {
        if (ev.button !== 0) return;
        ev.preventDefault();
        field.setPointerCapture(ev.pointerId);
        start = { x: ev.clientX, y: ev.clientY, v: now[end], moved: false };
      });
      field.addEventListener("pointermove", (ev) => {
        if (!start) return;
        const travel = (ev.clientX - start.x) - (ev.clientY - start.y);
        if (!start.moved && Math.abs(travel) < 2) return;
        start.moved = true;
        now[end] = Math.max(0, Math.min(1, start.v + travel / (ev.ctrlKey || ev.metaKey ? 2000 : 200)));
        drawBar();
        want(true);
      });
      const up = (ev) => {
        if (start && start.moved) want(false);
        else if (start && ev.type === "pointerup" && (ev.ctrlKey || ev.metaKey)) type(field, end);
        start = null;
      };
      field.addEventListener("pointerup", up);
      field.addEventListener("pointercancel", up);
      // a Ctrl-click with no press before it (a script's): the same
      field.addEventListener("click", (ev) => { if (ev.ctrlKey || ev.metaKey) type(field, end); });
      field.addEventListener("dblclick", () => { now[end] = end === "low" ? 0 : 1; drawBar(); want(false); });
    }
    cell.append(low, bar, high);
    return cell;
  }

  // a step of the guided setup: its number, place, what to do, the current mapping, what was heard; Back, Skip, the
  // steps as dots, Cancel and Done
  function drawSteps(w, s) {
    const place = $("controllerSteps");
    const heard = make("div", "controller-heard", s.heard);
    heard.toggleAttribute("waiting", !!s.waiting);
    const dots = make("span", "controller-dots");
    for (let i = 0; i < s.count; i++) {
      const dot = make("i");
      if (i < s.at) dot.setAttribute("done", "");
      if (i === s.at) dot.setAttribute("now", "");
      dots.append(dot);
    }
    const back = button(w.back, "controller.step.back");
    back.toggleAttribute("dim", s.at === 0);
    const foot = make("div", "box-foot");
    foot.append(back, button(w.skip, "controller.step.skip"), dots, button(w.cancel, "controller.step.cancel"), button(w.done, "controller.step.done"));
    place.replaceChildren(make("div", "box-label", s.number), make("div", "controller-place", s.place), make("div", "controller-how", s.how),
      make("div", "box-label", s.current), heard, foot);
  }

  // always heard: the box opens wherever it was asked for (the gear, a control's menu)
  Link.subscribe("controller", draw);
  // controller=1 in the address: open from the start (to look at it in a plain browser)
  if (/[?&]controller=1(&|$)/.test(location.search)) act("controller.open");
});
