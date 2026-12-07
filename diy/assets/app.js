(() => {
  "use strict";
  const D = window.DOCS;
  if (!D) {
    document.body.prepend(Object.assign(document.createElement("p"), {
      textContent: "assets/data.js is missing. Run `bun diy/build.ts` from the repository root.",
    }));
    return;
  }
  const NAV = [
    ["Start", [
      ["index.html", "Overview"],
      ["concepts.html", "OS concepts from zero"],
      ["architecture.html", "Architecture"],
      ["boot-sequence.html", "Life of a boot"],
      ["life-of-a-tick.html", "Life of a timer tick"],
      ["constraints.html", "Constraints and why"],
    ]],
    ["Kernel (src/)", [
      ["boot.html", "boot and linking", "boot.S, link.ld"],
      ["interrupts.html", "interrupts", "interrupt.c, isr.S"],
      ["serial.html", "serial console", "serial.c"],
      ["memory.html", "heap allocator", "memory.c"],
      ["stacks.html", "stack allocator", "memory.c"],
      ["process.html", "process manager", "process.c"],
      ["ipc.html", "message passing", "process.c"],
      ["scheduler.html", "scheduler", "scheduler.c"],
      ["ctxsw.html", "context switch", "ctxsw.S"],
      ["kernel-shell.html", "kmain and shell", "kernel.c, shell.c"],
      ["lib.html", "helpers", "string.c, io.h, types.h"],
    ]],
    ["Project", [
      ["building.html", "Build, run, debug"],
      ["testing.html", "Testing"],
      ["docs-site.html", "This documentation"],
    ]],
    ["Assignment", [
      ["checklist.html", "Checklist mapping"],
      ["team.html", "Who did what"],
      ["viva.html", "Viva questions"],
    ]],
    ["Reference", [
      ["shell-commands.html", "Shell commands"],
      ["glossary.html", "Glossary"],
      ["items.html", "All items"],
      ["source.html", "Source browser"],
    ]],
  ];
  const page = location.pathname.split("/").pop() || "index.html";
  const $ = (sel, root = document) => root.querySelector(sel);
  const $$ = (sel, root = document) => [...root.querySelectorAll(sel)];
  const h = (tag, props = {}, ...children) => {
    const node = document.createElement(tag);
    for (const [k, v] of Object.entries(props)) {
      if (v == null || v === false) continue;
      if (k === "class") node.className = v;
      else if (k === "html") node.innerHTML = v;
      else if (k.startsWith("on")) node.addEventListener(k.slice(2), v);
      else node.setAttribute(k, v === true ? "" : v);
    }
    node.append(...children.flat().filter((c) => c != null && c !== false));
    return node;
  };
  const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
  const store = {
    get: (k, d) => { try { return localStorage.getItem(k) ?? d; } catch { return d; } },
    set: (k, v) => { try { localStorage.setItem(k, v); } catch {} },
  };
  const ROOT = (() => {
    const path = decodeURIComponent(location.pathname);
    const at = path.lastIndexOf("/diy/");
    let root = at >= 0 ? path.slice(0, at) : path.replace(/\/[^/]*$/, "/..");
    if (/^\/[A-Za-z]:/.test(root)) root = root.slice(1);
    return root;
  })();
  const EDITORS = { vscode: "VS Code", "vscode-insiders": "VS Code Insiders", cursor: "Cursor", windsurf: "Windsurf" };
  let editor = store.get("diy.editor", "vscode");
  const sourceUrl = (file, start, end) => `source.html#${file}${start ? `:${start}${end && end !== start ? `-${end}` : ""}` : ""}`;
  const LOCAL = location.protocol === "file:";
  const editorUrl = (file, line = 1) => LOCAL
    ? `${editor}://file${ROOT.startsWith("/") ? "" : "/"}${encodeURI(`${ROOT}/${file}`)}:${line}:1`
    : sourceUrl(file, line);
  const EDNAME = () => LOCAL ? EDITORS[editor] : "the source browser";
  const KW = new Set(("abstract as async await break case catch class const continue debugger default delete do else enum export extends " +
    "false finally for from function get if implements import in instanceof interface keyof let new null of private protected public " +
    "readonly return satisfies set static super switch this throw true try type typeof undefined var void while with yield").split(" "));
  const C_KW = new Set(("auto break case char const continue default do double else enum extern float for goto if inline int long " +
    "register return short signed sizeof static struct switch typedef union unsigned void volatile while __asm__ __attribute__ " +
    "__builtin_va_list __builtin_va_start __builtin_va_arg __builtin_va_end").split(" "));
  const C_TY = /^(?:u?int(?:8|16|32)_t|size_t|uintptr_t|[a-z_]+_t|va_list)$/;
  const SH_KW = new Set("if then else elif fi for while do done in case esac exit continue read echo set run uses with name on".split(" "));
  const REGEX_BEFORE = /[(,=:[!&|?{};+\-*%<>~^]$|^$|\breturn$|\btypeof$/;
  function tokenize(text, lang) {
    const out = [];
    const push = (cls, s) => s && out.push([cls, s]);
    let i = 0;
    let last = "";
    const at = (re) => {
      re.lastIndex = i;
      const m = re.exec(text);
      return m ? m[0] : null;
    };
    if (lang === "c" || lang === "ld") {
      while (i < text.length) {
        let m;
        if ((m = at(/\s+/y))) push("", m);
        else if ((m = at(/\/\/[^\n]*/y))) push("t-com", m);
        else if ((m = at(/\/\*[\s\S]*?\*\//y))) push("t-com", m);
        else if ((m = at(/#\s*\w+/y))) push("t-attr", m);
        else if ((m = at(/"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'/y))) push("t-str", m);
        else if ((m = at(/0[xX][\da-fA-F]+[uUlL]*|\d+(?:\.\d+)?[uUlL]*/y))) push("t-num", m);
        else if ((m = at(/[A-Za-z_]\w*/y))) {
          const prev = text.slice(0, i).trimEnd().at(-1);
          const next = text.slice(i + m.length).match(/^\s*(.)/)?.[1];
          push(C_KW.has(m) ? "t-kw"
            : C_TY.test(m) ? "t-ty"
            : next === "(" ? "t-fn"
            : prev === "." || text.slice(0, i).endsWith("->") ? "t-prop"
            : "t-id", m);
        } else push("", text[i]);
        i += out.at(-1)[1].length;
      }
      return out;
    }
    if (lang === "asm") {
      while (i < text.length) {
        let m;
        if ((m = at(/\s+/y))) push("", m);
        else if ((m = at(/\/\*[\s\S]*?\*\//y))) push("t-com", m);
        else if ((m = at(/"(?:\\.|[^"\\\n])*"/y))) push("t-str", m);
        else if ((m = at(/%\w+/y))) push("t-prop", m);
        else if ((m = at(/\$-?(?:0x[\da-fA-F]+|\d+|\w+)/y))) push("t-num", m);
        else if ((m = at(/-?(?:0x[\da-fA-F]+|\d+)\b/y))) push("t-num", m);
        else if ((m = at(/\.\w+/y))) push("t-attr", m);
        else if ((m = at(/[A-Za-z_\\][\w\\]*:/y))) push("t-fn", m);
        else if ((m = at(/[A-Za-z_]\w*/y))) {
          const lineStart = /(^|\n)\s*$/.test(text.slice(0, i));
          push(lineStart ? "t-kw" : "t-id", m);
        } else push("", text[i]);
        i += out.at(-1)[1].length;
      }
      return out;
    }
    if (lang === "ts") {
      while (i < text.length) {
        let m;
        if ((m = at(/\s+/y))) push("", m);
        else if ((m = at(/\/\/[^\n]*/y))) push(/ponytail:/.test(m) ? "t-com t-ponytail" : "t-com", m);
        else if ((m = at(/\/\*[\s\S]*?\*\//y))) push("t-com", m);
        else if ((m = at(/"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'/y))) push("t-str", m), (last = "s");
        else if ((m = at(/`(?:\\[\s\S]|\$\{(?:[^{}`]|\{[^{}]*\})*\}|[^`\\])*`/y))) push("t-str", m), (last = "s");
        else if (REGEX_BEFORE.test(last) && (m = at(/\/(?![*/])(?:\\.|\[(?:\\.|[^\]\\\n])*\]|[^/\\\n[])+\/[dgimsuyv]*/y))) push("t-re", m), (last = "r");
        else if ((m = at(/0[xX][\da-fA-F_]+n?|\d[\d_]*(?:\.\d+)?(?:[eE][+-]?\d+)?n?/y))) push("t-num", m), (last = "n");
        else if ((m = at(/[A-Za-z_$][\w$]*/y))) {
          const prev = text.slice(0, i).trimEnd().at(-1);
          const next = text.slice(i + m.length).match(/^\s*(.)/)?.[1];
          const cls = KW.has(m) ? "t-kw"
            : next === "(" ? "t-fn"
            : prev === "." ? "t-prop"
            : /^[A-Z]/.test(m) && !/^[A-Z0-9_]+$/.test(m) ? "t-ty"
            : "t-id";
          push(cls, m);
          last = KW.has(m) ? m : "i";
        } else {
          const c = text[i];
          push("", c);
          last = c;
        }
        i += out.at(-1)[1].length;
      }
      return out;
    }
    const rules = {
      css: [
        [/\/\*[\s\S]*?\*\//y, "t-com"], [/"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/y, "t-str"], [/@[\w-]+/y, "t-kw"],
        [/#[\da-fA-F]{3,8}\b/y, "t-num"], [/-?\d*\.?\d+(?:px|em|rem|s|ms|%|fr|ch|vh|vw|deg)?/y, "t-num"],
        [/[\w-]+(?=\s*:[^{;]*[;}])/y, "t-prop"], [/::?[\w-]+/y, "t-fn"], [/[\w-]+(?=\()/y, "t-fn"], [/[\w-]+/y, ""], [/\s+/y, ""], [/./y, ""],
      ],
      html: [
        [/<!--[\s\S]*?-->/y, "t-com"], [/<\/?[\w-]+/y, "t-tag"], [/\/?>/y, "t-tag"], [/"[^"]*"|'[^']*'/y, "t-str"],
        [/[\w:-]+(?==)/y, "t-attr"], [/&\w+;/y, "t-num"], [/[^<"'&\s=]+/y, ""], [/\s+/y, ""], [/./y, ""],
      ],
      json: [
        [/"(?:\\.|[^"\\])*"(?=\s*:)/y, "t-prop"], [/"(?:\\.|[^"\\])*"/y, "t-str"], [/-?\d+(?:\.\d+)?/y, "t-num"],
        [/\b(?:true|false|null)\b/y, "t-kw"], [/\s+/y, ""], [/./y, ""],
      ],
      sh: [
        [/#[^\n]*/y, "t-com"], [/"(?:\\.|[^"\\])*"|'[^']*'/y, "t-str"], [/\$\{\{[^}]*\}\}|\$\{?[\w#?@*!-]+\}?/y, "t-prop"],
        [/^\s*[\w-]+(?=:)/my, "t-attr"], [/-{1,2}[\w-]+/y, "t-num"], [/\b\d+\b/y, "t-num"], [/[A-Za-z_][\w.-]*/y, "word"], [/\s+/y, ""], [/./y, ""],
      ],
    };
    const r = rules[["yaml", "toml", "make", "py"].includes(lang) ? "sh" : lang];
    if (!r) return [["", text]];
    while (i < text.length) {
      for (const [re, cls] of r) {
        const m = at(re);
        if (m === null || m === "") continue;
        push(cls === "word" ? (SH_KW.has(m) ? "t-kw" : "") : cls, m);
        i += m.length;
        break;
      }
    }
    return out;
  }
  function highlight(text, lang) {
    const lines = [""];
    for (const [cls, s] of tokenize(text, lang)) {
      s.split("\n").forEach((piece, k) => {
        if (k) lines.push("");
        if (piece) lines[lines.length - 1] += cls ? `<span class="${cls}">${esc(piece)}</span>` : esc(piece);
      });
    }
    return lines;
  }
  const cache = new Map();
  const linesOf = (file) => {
    if (!cache.has(file)) cache.set(file, highlight(D.files[file].text, D.files[file].lang));
    return cache.get(file);
  };
  function codeBlock(file, start = 1, end, opts = {}) {
    const all = linesOf(file);
    end = Math.min(end ?? all.length, all.length);
    const pre = h("pre", { class: "code" });
    let html = "";
    for (let n = start; n <= end; n++) {
      const sel = opts.select && n >= opts.select[0] && n <= opts.select[1] ? " sel" : "";
      const href = opts.local ? `#${file}:${n}` : editorUrl(file, n);
      html += `<div class="ln${sel}" data-n="${n}"${opts.ids ? ` id="L${n}"` : ""}><a class="num" href="${esc(href)}" title="${opts.local ? "Select line (shift-click for a range)" : `Open line ${n} in ${EDNAME()}`}">${n}</a><span class="tx">${all[n - 1] || " "}</span></div>`;
    }
    pre.innerHTML = html;
    return pre;
  }
  function snippet(text, lang) {
    const pre = h("pre", { class: "code plain" });
    pre.innerHTML = highlight(text.replace(/^\n/, "").replace(/\s+$/, ""), lang).map((l) => `<div class="ln"><span class="tx">${l || " "}</span></div>`).join("");
    return pre;
  }

  function target(ref) {
    if (D.refs[ref]) return D.refs[ref];
    const [file, t] = ref.split("#");
    if (!D.files[file]) return null;
    if (!t) return { file, start: 1, end: D.files[file].text.split("\n").length };
    const range = /^L(\d+)(?:-L?(\d+))?$/.exec(t);
    if (range) return { file, start: +range[1], end: +(range[2] ?? range[1]) };
    const [parent, name] = t.includes(".") ? t.split(".") : [null, t];
    const s = D.symbols[file]?.find((x) => x.name === name && (!parent || x.parent === parent));
    return s ? { file, start: s.start, end: s.end, symbol: t } : null;
  }
  const symbolAt = (file, line) => D.symbols[file]?.find((s) => s.start === line);
  let pop;
  let popTimer;
  function showPop(anchor, t) {
    hidePop();
    const s = symbolAt(t.file, t.start);
    const shown = Math.min(t.end, t.start + 28);
    pop = h("div", { class: "pop", role: "dialog" },
      h("header", {},
        h("b", {}, `${t.file}:${t.start}${t.end !== t.start ? `–${t.end}` : ""}`),
        h("a", { href: sourceUrl(t.file, t.start, t.end) }, "View in docs"),
        h("a", { href: editorUrl(t.file, t.start) }, `Open in ${EDNAME()}`)),
      s?.doc ? h("div", { class: "doc" }, s.doc) : null,
      codeBlock(t.file, t.start, shown),
      t.end > shown ? h("div", { class: "more" }, `… ${t.end - shown} more line${t.end - shown > 1 ? "s" : ""}`) : null);
    document.body.append(pop);
    const r = anchor.getBoundingClientRect();
    const w = pop.offsetWidth;
    const left = Math.max(12, Math.min(r.left + scrollX, scrollX + document.documentElement.clientWidth - w - 12));
    const below = r.bottom + pop.offsetHeight + 12 < innerHeight;
    pop.style.left = `${left}px`;
    pop.style.top = `${below ? r.bottom + scrollY + 6 : r.top + scrollY - pop.offsetHeight - 6}px`;
    pop.addEventListener("mouseenter", () => clearTimeout(popTimer));
    pop.addEventListener("mouseleave", () => (popTimer = setTimeout(hidePop, 200)));
  }
  function hidePop() {
    pop?.remove();
    pop = undefined;
  }
  function wireRefs(root = document) {
    for (const a of $$("[data-ref]", root)) {
      const t = target(a.dataset.ref);
      if (a.tagName !== "A") {
        const link = h("a", {});
        for (const attr of a.attributes) link.setAttribute(attr.name, attr.value);
        link.append(...a.childNodes);
        a.replaceWith(link);
        wireOne(link, t);
      } else wireOne(a, t);
    }
  }
  function wireOne(a, t) {
    a.classList.add("ref");
    if (!a.textContent.trim()) a.textContent = a.dataset.ref.split("#")[1]?.replace(/^~/, "") || a.dataset.ref;
    if (!t) {
      a.classList.add("broken");
      a.title = `Broken reference: ${a.dataset.ref}. Run bun diy/build.ts to see why.`;
      return;
    }
    a.href = editorUrl(t.file, t.start);
    a.title = `${t.file}:${t.start} — click to open in ${EDNAME()}`;
    const open = () => {
      clearTimeout(popTimer);
      popTimer = setTimeout(() => showPop(a, t), 280);
    };
    const close = () => {
      clearTimeout(popTimer);
      popTimer = setTimeout(hidePop, 220);
    };
    a.addEventListener("mouseenter", open);
    a.addEventListener("mouseleave", close);
    a.addEventListener("focus", open);
    a.addEventListener("blur", close);
  }
  function embedSources(root = document) {
    for (const el of $$("pre[data-src]", root)) {
      const t = target(el.dataset.src);
      if (!t) {
        el.replaceWith(h("p", { class: "callout warn" }, `Broken source embed: ${el.dataset.src}`));
        continue;
      }
      const label = `${t.file}${t.start !== 1 || t.end !== D.files[t.file].text.split("\n").length ? `:${t.start}–${t.end}` : ""}`;
      el.replaceWith(h("figure", { class: "src" },
        h("header", {},
          h("b", {}, label),
          h("a", { href: sourceUrl(t.file, t.start, t.end) }, "View in docs"),
          h("a", { href: editorUrl(t.file, t.start) }, `Open in ${EDNAME()}`)),
        codeBlock(t.file, t.start, t.end),
        el.dataset.caption ? h("figcaption", { html: el.dataset.caption }) : null));
    }
    for (const el of $$("pre[data-lang]", root)) el.replaceWith(snippet(el.textContent, el.dataset.lang));
  }
  const importersOf = (file) =>
    Object.entries(D.imports).filter(([, list]) => list.some((i) => i.from === file)).map(([f]) => f);
  function infoboxes() {
    for (const box of $$("aside.infobox[data-file]")) {
      const file = box.dataset.file;
      const f = D.files[file];
      if (!f) continue;
      const lines = f.text.split("\n").length - (f.text.endsWith("\n") ? 1 : 0);
      const syms = D.symbols[file] || [];
      const exported = syms.filter((s) => s.exported);
      const imports = (D.imports[file] || []);
      const importers = importersOf(file);
      const fileLink = (p) => h("a", { href: sourceUrl(p), title: p }, h("code", {}, p));
      const list = (items) => items.length ? items.flatMap((x, k) => (k ? [h("br"), x] : [x])) : [h("span", { style: "color:var(--faint)" }, "none")];
      const row = (label, ...content) => h("tr", {}, h("th", {}, label), h("td", {}, ...content));
      const extra = $$(":scope > [data-row]", box).map((r) => row(r.dataset.row, ...r.childNodes));
      $$(":scope > [data-row]", box).forEach((r) => r.remove());
      const caption = box.dataset.caption;
      box.replaceChildren(...[
        h("div", { class: "ib-title" }, box.dataset.title || file.split("/").pop()),
        caption ? h("div", { class: "ib-caption", html: caption }) : null,
        h("table", {}, h("tbody", {},
          row("File", fileLink(file)),
          row("Context", box.dataset.context || "—"),
          row("Size", `${lines} lines, ${syms.filter((s) => !s.parent && s.kind !== "case").length} top-level items`),
          exported.length ? row("Exports", ...list(exported.map((s) => h("a", { "data-ref": `${file}#${s.name}`, class: "plain" }, s.name)))) : null,
          imports.length ? row("Imports", ...list(imports.map((i) =>
            D.files[i.from] ? h("span", {}, fileLink(i.from), i.names.length ? h("small", {}, ` ${i.names.join(", ")}`) : null) : h("code", {}, i.from)))) : null,
          row("Imported by", ...list(importers.map(fileLink))),
          ...extra)),
        h("div", { class: "ib-actions" },
          h("a", { href: sourceUrl(file) }, "Source"),
          h("a", { href: editorUrl(file) }, EDNAME()))].filter(Boolean));
    }
  }
  const slug = (text) => text.toLowerCase().replace(/<[^>]+>/g, "").replace(/&[a-z]+;/g, "").replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "");
  const NEW_NAMES = new Set((D.newFiles || []).map((f) => f.split("/").pop()));
  function frame() {
    const article = $("article");
    const wide = document.body.dataset.wide !== undefined;
    const top = h("header", { class: "top" },
      h("button", { class: "icon menu-toggle", "aria-label": "Menu", onclick: () => document.body.classList.toggle("menu") }, "☰"),
      h("a", { class: "brand", href: "index.html" }, h("span", { class: "logo" }, "kO"), h("span", {}, "kacchiOS", " ", h("small", {}, "developer docs"))),
      h("span", { class: "spacer" }),
      h("button", { class: "search-open", onclick: openSearch, "aria-label": "Search" }, h("span", {}, "Search pages, functions, files…"), h("kbd", {}, "/")),
      !LOCAL ? null : h("select", { class: "editor-pick", title: "Editor that code links open in", onchange: (e) => { store.set("diy.editor", e.target.value); location.reload(); } },
        ...Object.entries(EDITORS).map(([k, v]) => h("option", { value: k, selected: k === editor }, v))),
      h("button", { class: "icon", title: "Toggle dark mode", "aria-label": "Toggle dark mode", onclick: toggleTheme }, "◐"));
    const side = h("nav", { class: "side", "aria-label": "Documentation" });
    for (const [group, items] of NAV) {
      side.append(h("h4", {}, group));
      for (const [href, label, hint] of items) {
        const isNew = !!hint && hint.split(/,\s*/).some((f) => NEW_NAMES.has(f.trim()));
        side.append(h("a", { href, class: href === page ? "here" : null }, label,
          isNew ? h("span", { class: "badge-new", title: "Added in this project: not in the original kacchiOS" }, "new") : null,
          hint ? h("small", {}, hint) : null));
      }
    }
    const main = h("main", { class: "page" });
    article.replaceWith(main);
    main.append(article, h("div", { class: "foot" },
      `Generated from ${D.commit} on ${new Date(D.built).toLocaleString()}. `,
      "Code links open in your editor at the exact line; hover one for a preview. Rebuild with ",
      h("code", {}, "bun diy/build.ts"), "."));
    const toc = h("nav", { class: "toc", "aria-label": "On this page" }, h("b", {}, "On this page"));
    for (const hd of $$("h2, h3", article)) {
      if (!hd.id) hd.id = slug(hd.innerHTML);
      hd.append(h("a", { class: "anchor", href: `#${hd.id}`, "aria-label": "Link to this section" }, "¶"));
      toc.append(h("a", { href: `#${hd.id}`, class: hd.tagName === "H3" ? "h3" : null }, hd.textContent.replace(/¶$/, "")));
    }
    const grid = h("div", { class: `frame${wide ? " wide" : ""}` }, side, main, wide ? null : toc);
    document.body.prepend(top, grid);
    const heads = $$("h2, h3", article);
    const spy = () => {
      let current = heads[0];
      for (const hd of heads) if (hd.getBoundingClientRect().top < 120) current = hd;
      for (const a of $$("a", toc)) a.classList.toggle("on", current && a.getAttribute("href") === `#${current.id}`);
    };
    addEventListener("scroll", spy, { passive: true });
    spy();
    if (location.hash && !page.startsWith("source")) document.getElementById(location.hash.slice(1))?.scrollIntoView();
    for (const table of $$("article table:not(.bare)")) {
      if (table.parentElement.classList.contains("table-wrap")) continue;
      const wrap = h("div", { class: "table-wrap" });
      table.replaceWith(wrap);
      wrap.append(table);
    }
  }

  function toggleTheme() {
    const dark = document.documentElement.dataset.theme
      ? document.documentElement.dataset.theme === "dark"
      : matchMedia("(prefers-color-scheme: dark)").matches;
    document.documentElement.dataset.theme = dark ? "light" : "dark";
    store.set("diy.theme", document.documentElement.dataset.theme);
  }

  let modal;
  function openSearch() {
    if (modal) return;
    const input = h("input", { type: "search", placeholder: "Search pages, sections, functions, files…", "aria-label": "Search" });
    const list = h("ul", { role: "listbox" });
    modal = h("div", { class: "search-modal", onclick: (e) => e.target === modal && closeSearch() },
      h("div", { class: "search-box" }, input, list,
        h("div", { class: "hint" }, "↑ ↓ to move, Enter to open, Esc to close. Searches every heading in these pages and every declaration in the code.")));
    document.body.append(modal);
    let active = 0;
    const render = () => {
      const q = input.value.trim().toLowerCase();
      const scored = D.search.map((e) => {
        if (!q) return [e.kind === "page" ? 1 : 0, e];
        const t = e.title.toLowerCase();
        const last = t.split(".").pop();
        let score = t === q || last === q ? 100 : t.startsWith(q) || last.startsWith(q) ? 60 : t.includes(q) ? 30 : 0;
        if (!score && q.split(/\s+/).every((w) => `${t} ${(e.detail || "").toLowerCase()}`.includes(w))) score = 10;
        if (score && (e.kind === "page" || e.kind === "section")) score += 8;
        if (score && ["const", "let"].includes(e.kind) && e.title.includes(".")) score -= 12;
        return [score, e];
      }).filter(([s]) => s > 0).sort((a, b) => b[0] - a[0]).slice(0, 40);
      active = 0;
      list.replaceChildren(...scored.map(([, e], k) => h("li", {}, h("a", {
        href: `${e.page}${e.anchor ? `#${e.anchor}` : ""}`, class: k === 0 ? "active" : null,
      }, h("span", { class: `kind k-${e.kind}` }, e.kind), h("span", {}, e.title), e.detail ? h("small", {}, e.detail) : null))));
    };
    input.addEventListener("input", render);
    input.addEventListener("keydown", (e) => {
      const links = $$("a", list);
      if (e.key === "ArrowDown" || e.key === "ArrowUp") {
        e.preventDefault();
        links[active]?.classList.remove("active");
        active = (active + (e.key === "ArrowDown" ? 1 : -1) + links.length) % Math.max(1, links.length);
        links[active]?.classList.add("active");
        links[active]?.scrollIntoView({ block: "nearest" });
      } else if (e.key === "Enter" && links[active]) {
        location.href = links[active].href;
        closeSearch();
      }
    });
    render();
    input.focus();
  }
  function closeSearch() {
    modal?.remove();
    modal = undefined;
  }
  addEventListener("keydown", (e) => {
    if (e.key === "Escape") { closeSearch(); hidePop(); }
    const typing = /INPUT|TEXTAREA|SELECT/.test(document.activeElement?.tagName);
    if (!typing && (e.key === "/" || e.key === "s" || ((e.metaKey || e.ctrlKey) && e.key === "k"))) {
      e.preventDefault();
      openSearch();
    }
  });
  addEventListener("hashchange", () => closeSearch());
  function steppers() {
    for (const root of $$(".stepper")) {
      const steps = $$("ol.steps > li", root);
      let k = 0;
      let timer;
      const count = h("span", { class: "count" });
      const bar = h("div", { class: "bar" }, h("i"));
      const playBtn = h("button", { class: "primary", onclick: () => (timer ? stop() : play()) }, "▶ Play");
      const show = (n) => {
        k = (n + steps.length) % steps.length;
        steps.forEach((s, j) => s.classList.toggle("on", j === k));
        $$(".lit", root).forEach((x) => x.classList.remove("lit"));
        for (const id of (steps[k].dataset.lit || "").split(/\s+/).filter(Boolean)) root.querySelector(`#${CSS.escape(id)}`)?.classList.add("lit");
        count.textContent = `Step ${k + 1} of ${steps.length}`;
        $("i", bar).style.width = `${((k + 1) / steps.length) * 100}%`;
      };
      const stop = () => { clearInterval(timer); timer = undefined; playBtn.textContent = "▶ Play"; };
      const play = () => {
        playBtn.textContent = "❚❚ Pause";
        timer = setInterval(() => (k === steps.length - 1 ? stop() : show(k + 1)), 3800);
      };
      root.prepend(h("div", { class: "controls" },
        h("button", { onclick: () => (stop(), show(0)) }, "⏮"),
        h("button", { onclick: () => (stop(), show(k - 1)) }, "‹ Back"),
        playBtn,
        h("button", { onclick: () => (stop(), show(k + 1)) }, "Next ›"),
        count), bar);
      root.tabIndex = 0;
      root.addEventListener("keydown", (e) => {
        if (e.key === "ArrowRight") (stop(), show(k + 1));
        if (e.key === "ArrowLeft") (stop(), show(k - 1));
      });
      show(0);
    }
  }
  function sourcePage() {
    const article = $("article");
    let anchorLine;
    const render = () => {
      const [file = "", range = ""] = decodeURIComponent(location.hash.slice(1)).split(/:(?=\d+(?:-\d+)?$)/);
      if (!D.files[file]) return renderTree(article);
      const [a, b] = range.split("-").map(Number);
      const select = a ? [a, b || a] : null;
      const syms = D.symbols[file] || [];
      const importers = importersOf(file);
      const imports = D.imports[file] || [];
      const lines = D.files[file].text.split("\n").length;
      const showLocals = store.get("diy.locals", "0") === "1";
      const outline = h("div", { class: "outline" }, h("b", {}, "Outline"),
        ...syms.filter((s) => showLocals || !s.parent).map((s) =>
          h("a", { href: `#${file}:${s.start}-${s.end}`, class: s.parent ? "nested" : null, title: s.doc || `${s.kind} ${s.name}` },
            h("span", { class: `kind k-${s.kind}` }, s.kind === "function" ? "fn" : s.kind), s.parent ? `${s.name}` : s.name)),
        syms.length ? h("label", {}, h("input", { type: "checkbox", checked: showLocals, onchange: (e) => { store.set("diy.locals", e.target.checked ? "1" : "0"); render(); } }), " show locals and enum variants") : h("span", { style: "color:var(--faint);padding:4px" }, "No declarations indexed for this file type."));
      const code = codeBlock(file, 1, undefined, { ids: true, local: true, select });
      const fileDoc = /^\/\*\*?([\s\S]*?)\*\//.exec(D.files[file].text)?.[1].replace(/^\s*\* ?/gm, "").trim();
      article.replaceChildren(
        h("div", { class: "src-head" },
          h("h1", {}, file),
          LOCAL ? h("a", { class: "btn", href: editorUrl(file, a || 1) }, `Open${a ? ` line ${a}` : ""} in ${EDNAME()}`)
            : h("a", { class: "btn", href: `https://github.com/shu-vro/kacchiOS/blob/main/${file}${a ? `#L${a}${b && b !== a ? `-L${b}` : ""}` : ""}` }, "View on GitHub"),
          h("a", { class: "btn", href: "source.html" }, "All files")),
        h("p", { class: "src-meta" },
          `${lines} lines · ${D.files[file].lang} · `,
          imports.length ? h("span", {}, "imports ", ...imports.flatMap((i, k) => [k ? ", " : "", D.files[i.from] ? h("a", { href: sourceUrl(i.from) }, h("code", {}, i.from)) : h("code", {}, i.from)]), " · ") : null,
          importers.length ? h("span", {}, "imported by ", ...importers.flatMap((f, k) => [k ? ", " : "", h("a", { href: sourceUrl(f) }, h("code", {}, f))])) : "imported by nothing",
          h("br"), h("small", {}, "Click a line number to select it (shift-click for a range); click any identifier to find every occurrence across the project.")),
        fileDoc ? h("div", { class: "callout" }, h("b", {}, "File comment"), h("p", { style: "white-space:pre-wrap" }, fileDoc)) : null,
        h("div", { class: "src-grid" }, code, outline));
      code.addEventListener("click", (e) => {
        const num = e.target.closest(".num");
        if (num) {
          e.preventDefault();
          const n = +num.parentElement.dataset.n;
          if (e.shiftKey && anchorLine) location.hash = `${file}:${Math.min(anchorLine, n)}-${Math.max(anchorLine, n)}`;
          else (anchorLine = n), (location.hash = `${file}:${n}`);
          return;
        }
        const id = e.target.closest(".t-id, .t-fn, .t-ty, .t-prop");
        if (id) findRefs(id.textContent);
      });
      if (select) document.querySelector(`[data-n="${select[0]}"]`)?.scrollIntoView({ block: "center" });
      document.title = `${file} — source`;
    };
    addEventListener("hashchange", render);
    render();
  }
  function renderTree(article) {
    const groups = {};
    for (const f of Object.keys(D.files)) (groups[f.includes("/") ? f.slice(0, f.lastIndexOf("/")) : "(root)"] ??= []).push(f);
    article.replaceChildren(
      h("h1", {}, "Source browser"),
      h("p", { class: "tagline" }, `Every source file in ${D.commit}, except PDFs, build output and the documentation pages themselves. Pick one to read it with line numbers, an outline and cross-references.`),
      ...Object.entries(groups).sort().flatMap(([dir, list]) => [
        h("h3", {}, dir),
        h("ul", {}, ...list.map((f) => h("li", {},
          h("a", { href: sourceUrl(f) }, h("code", {}, f.split("/").pop())),
          ` — ${D.files[f].text.split("\n").length} lines`,
          (D.symbols[f] || []).length ? `, ${(D.symbols[f] || []).filter((s) => !s.parent).length} items` : "",
          " · ", h("a", { href: editorUrl(f) }, "open")))),
      ]));
  }
  function findRefs(word) {
    $$(".hit").forEach((x) => x.classList.remove("hit"));
    $$(".t-id, .t-fn, .t-ty, .t-prop").filter((x) => x.textContent === word).forEach((x) => x.classList.add("hit"));
    $(".refs-panel")?.remove();
    const re = new RegExp(`(?<![\\w$])${word.replace(/[$]/g, "\\$")}(?![\\w$])`);
    const panel = h("div", { class: "refs-panel" }, h("header", {}, h("b", {}, word), h("button", { onclick: () => panel.remove(), "aria-label": "Close" }, "✕")));
    let total = 0;
    for (const [f, { text }] of Object.entries(D.files)) {
      const hits = text.split("\n").map((l, k) => [k + 1, l]).filter(([, l]) => re.test(l));
      if (!hits.length) continue;
      total += hits.length;
      panel.append(h("div", { class: "file" }, f));
      for (const [n, l] of hits.slice(0, 60)) {
        const def = D.symbols[f]?.some((s) => s.start === n && s.name === word);
        panel.append(h("a", { href: sourceUrl(f, n), title: def ? "declaration" : "" }, h("small", {}, `${n}${def ? " def" : ""}`), l.trim()));
      }
    }
    $("header b", panel).textContent = `${word} — ${total} occurrence${total === 1 ? "" : "s"}`;
    document.body.append(panel);
  }
  function itemsPage() {
    const mount = $("#items");
    if (!mount) return;
    const q = h("input", { type: "text", placeholder: "Filter by name or file…" });
    const kinds = ["function", "proto", "macro", "type", "struct", "variant", "var", "label", "target"];
    const boxes = Object.fromEntries(kinds.map((k) => [k, h("input", { type: "checkbox", checked: true })]));
    const exportedOnly = h("input", { type: "checkbox" });
    const locals = h("input", { type: "checkbox" });
    const tests = h("input", { type: "checkbox", checked: true });
    const out = h("div");
    const render = () => {
      const term = q.value.toLowerCase();
      const rows = [];
      for (const [f, syms] of Object.entries(D.symbols)) {
        if (!tests.checked && /^tests\//.test(f)) continue;
        const keep = syms.filter((s) => boxes[s.kind]?.checked && (!exportedOnly.checked || s.exported) &&
          (locals.checked || !s.parent) &&
          (!term || `${s.parent || ""}.${s.name} ${f}`.toLowerCase().includes(term)));
        if (!keep.length) continue;
        rows.push(h("h3", {}, h("a", { href: sourceUrl(f) }, f)));
        rows.push(h("table", { class: "items" }, h("tbody", {}, ...keep.map((s) => h("tr", {},
          h("td", {}, h("span", { class: `kind k-${s.kind}` }, s.kind), " ", h("a", { "data-ref": `${f}#${s.parent ? `${s.parent}.` : ""}${s.name}`, class: "plain" }, s.parent ? `${s.parent} › ${s.name}` : s.name)),
          h("td", {}, s.exported ? h("span", { class: "chip on" }, "export") : ""),
          h("td", {}, h("a", { href: sourceUrl(f, s.start, s.end) }, `L${s.start}${s.end !== s.start ? `–${s.end}` : ""}`)),
          h("td", {}, s.doc ? h("span", { class: "doc" }, s.doc.split("\n")[0]) : ""))))));
      }
      out.replaceChildren(...rows);
      wireRefs(out);
    };
    for (const el of [q, exportedOnly, locals, tests, ...Object.values(boxes)]) el.addEventListener("input", render);
    mount.append(h("div", { class: "filters" }, q,
      ...kinds.map((k) => h("label", {}, boxes[k], ` ${k}`)),
      h("label", {}, exportedOnly, " exported only"), h("label", {}, locals, " locals and enum variants"), h("label", {}, tests, " tests")), out);
    render();
  }
  frame();
  if (page === "source.html") sourcePage();
  embedSources();
  infoboxes();
  itemsPage();
  steppers();
  wireRefs();
  window.DIY = { h, $, $$, esc, highlight, codeBlock, editorUrl, sourceUrl, target, wireRefs };
})();
