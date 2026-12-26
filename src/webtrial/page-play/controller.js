/* MIDI controller setup (docs/design/web-ui-trial.md, "MIDI controller setup"). The page draws it; its words, rows and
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

  const box = $("controller"), views = $("views");
  let state = { open: false };

  function draw(s) {
    state = s || { open: false };
    box.hidden = !state.open;
    views.toggleAttribute("controlling", !!state.open);
    if (!state.open) return;
    const w = state.words, steps = state.steps || null;
    $("controllerTitle").textContent = steps ? w.guidedTitle : w.title;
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
      const row = make("div", "controller-row");
      row.dataset.key = r.key;
      row.append(make("div", "box-label", r.label));
      const controls = make("div", "box-row");
      if (r.key === "presets") {
        const chosen = state.presets[state.chosen];
        const drop = make("cs-button", "controller-drop", chosen || w.choose);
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
      row.append(make("div", "controller-says", r.says));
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
    if (!rows.length) { place.replaceChildren(head, make("div", "controller-says", state.learnedEmpty)); return; }
    const columns = make("div", "controller-learned-row controller-learned-columns");
    columns.append(make("span"), make("span", "", w.controllerColumn), make("span", "", w.movesColumn), make("span", "", w.rangeColumn), make("span"));
    const list = make("cs-list", "controller-learned-list");
    rows.forEach((r, i) => {
      const row = make("cs-item", "controller-learned-row");
      row.dataset.id = r.id;
      const remove = button("\u00D7", "controller.learned.remove", { id: r.id }, r.moves + " \u00B7 " + w.remove);
      row.append(make("span", "", String(i + 1)), make("span", "controller-control", r.control), make("span", "controller-moves", r.moves),
        make("span", "controller-range", r.low + " \u2013 " + r.high), remove);
      list.append(row);
    });
    place.replaceChildren(head, columns, list);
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

  $("controllerClose").addEventListener("click", () => act("controller.close"));
  // Escape: the guided setup back to the box, else the box closes (the panel card's)
  document.addEventListener("keydown", (ev) => {
    if (!state.open || ev.defaultPrevented || ev.key !== "Escape") return;
    if (ev.preventDefault) ev.preventDefault();
    act("controller.escape");
  });
  // always heard: the box opens wherever it was asked for (the gear, a control's menu)
  Link.subscribe("controller", draw);
  // controller=1 in the address: open from the start (to look at it in a plain browser)
  if (/[?&]controller=1(&|$)/.test(location.search)) act("controller.open");
});
