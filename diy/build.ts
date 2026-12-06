import { readdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
const ROOT = fileURLToPath(new URL("..", import.meta.url));
const DIY = `${ROOT}diy/`;
type Kind = "function" | "proto" | "macro" | "type" | "struct" | "variant" | "var" | "label" | "target";
type Symbol = {
  name: string;
  kind: Kind;
  start: number;
  end: number;

  exported: boolean;
  parent?: string;
  doc?: string;
};
type Target = { file: string; start: number; end: number; symbol?: string };
const DIY_SOURCES = ["diy/build.ts", "diy/assets/app.js", "diy/assets/style.css"];
const SKIP_DIRS = new Set([".git", ".claude", "node_modules"]);
const SKIP_FILE = /(^|\/)\.DS_Store$|\.o$|\.elf$|\.pdf$|\.tar\.gz$|\.zip$/;
function walk(dir: string): string[] {
  return readdirSync(ROOT + dir, { withFileTypes: true }).flatMap((e) => {
    const rel = dir + e.name;
    if (e.isDirectory()) return SKIP_DIRS.has(e.name) ? [] : walk(`${rel}/`);
    return e.isFile() ? [rel] : [];
  });
}
const files = walk("")
  .filter((f) => !SKIP_FILE.test(f) && (!f.startsWith("diy/") || DIY_SOURCES.includes(f)))
  .sort();
const texts: Record<string, string> = {};
for (const f of files) texts[f] = await Bun.file(ROOT + f).text();
const lang = (f: string) => {
  const base = f.split("/").pop()!;
  if (base === "Makefile") return "make";
  const ext = base.includes(".") ? base.slice(base.lastIndexOf(".") + 1) : "";
  return ({ c: "c", h: "c", S: "asm", ld: "ld", ts: "ts", js: "ts", css: "css", html: "html", json: "json", md: "md",
    yml: "yaml", py: "py" } as Record<string, string>)[ext] ?? "text";
};

function mask(text: string): string {
  let out = "";
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (c === "/" && text[i + 1] === "*") {
      const end = text.indexOf("*/", i + 2);
      const stop = end < 0 ? text.length : end + 2;
      out += text.slice(i, stop).replace(/[^\n]/g, " ");
      i = stop - 1;
    } else if (c === "/" && text[i + 1] === "/") {
      const end = text.indexOf("\n", i);
      const stop = end < 0 ? text.length : end;
      out += " ".repeat(stop - i);
      i = stop - 1;
    } else if (c === '"' || c === "'") {
      let j = i + 1;
      while (j < text.length && text[j] !== c && text[j] !== "\n") j += text[j] === "\\" ? 2 : 1;
      out += c + " ".repeat(Math.max(0, j - i - 1)) + (text[j] === c ? c : "");
      i = text[j] === c ? j : j - 1;
    } else out += c;
  }
  return out;
}
function docAbove(lines: string[], n: number): string | undefined {
  const above = lines[n - 1]?.trim() ?? "";
  if (above.endsWith("*/")) {
    let k = n - 1;
    while (k > 0 && !lines[k].includes("/*")) {
      k--;
    }
    if (!lines[k].trim().startsWith("/*")) {
      return undefined;
    }
    return lines.slice(k, n).join("\n");
  }
  if (above.startsWith("//")) {
    let k = n - 1;
    while (k > 0 && lines[k - 1]?.trim().startsWith("//")) k--;
    return lines.slice(k, n).join("\n");
  }
}
function blockEnd(code: string[], from: number, needSemicolon: boolean): number {
  let depth = 0;
  let opened = false;
  for (let n = from; n < code.length; n++) {
    for (const c of code[n]) {
      if (c === "{") (depth++, (opened = true));
      else if (c === "}") depth--;
      else if (c === ";" && depth === 0 && (!opened || needSemicolon)) return n;
    }
    if (opened && depth === 0 && !needSemicolon) return n;
  }
  return from;
}
const C_KEYWORDS = new Set(["auto", "break", "case", "char", "const", "continue", "default", "do",
  "double", "else", "enum", "extern", "float", "for", "goto", "if", "int",
  "long", "register", "return", "short", "signed", "sizeof", "static", "struct",
  "switch", "typedef", "union", "unsigned", "void", "volatile", "while"]);
function symbolsOfC(file: string): Symbol[] {
  const lines = texts[file].split("\n");
  const code = mask(texts[file]).split("\n");
  const header = file.endsWith(".h");
  const out: Symbol[] = [];
  let depth = 0;
  for (let n = 0; n < code.length; n++) {
    const line = code[n];
    if (depth === 0) {
      let s: Symbol | undefined;
      let m: RegExpExecArray | null;
      if ((m = /^\s*#\s*define\s+(\w+)/.exec(line))) {
        let end = n;
        while (code[end].trimEnd().endsWith("\\") && end + 1 < code.length) end++;
        s = { name: m[1], kind: "macro", start: n, end, exported: header };
      } else if (/^\s*#/.test(line) || /^\s*extern\b/.test(line)) {
      } else if (/^\s*typedef\b/.test(line)) {
        const end = blockEnd(code, n, true);
        const body = code.slice(n, end + 1).join("\n");
        const fnptr = /\(\s*\*\s*(\w+)\s*\)\s*\(/.exec(body);
        const name = fnptr ? fnptr[1] : /(\w+)\s*(?:\[[^\]]*\]\s*)?;\s*$/.exec(body)?.[1];
        if (name) {
          s = { name, kind: "type", start: n, end, exported: header };
          if (/^\s*typedef\s+enum\b/.test(line)) {
            for (let k = n + 1; k < end; k++) {
              const v = /^\s*([A-Za-z_]\w*)\s*(?:=[^,]*)?,?\s*$/.exec(code[k]);
              if (v) out.push({ name: v[1], kind: "variant", start: k + 1, end: k + 1, exported: header, parent: name });
            }
          }
        }
      } else if ((m = /^\s*struct\s+(\w+)\s*\{/.exec(line))) {
        s = { name: m[1], kind: "struct", start: n, end: blockEnd(code, n, true), exported: header };
      } else if (/^[A-Za-z_]/.test(line)) {
        let joined = line;
        let k = n;
        while ((joined.match(/\(/g)?.length ?? 0) > (joined.match(/\)/g)?.length ?? 0) && k + 1 < code.length) joined += " " + code[++k];
        const fn = /^([\w\s\*]*?)\b([A-Za-z_]\w*)\s*\(([^()]|\([^()]*\))*\)\s*(__attribute__\s*\(\([^)]*\)\)\s*)?(\{|;|$)/.exec(joined);
        if (fn && !C_KEYWORDS.has(fn[2]) && fn[1].trim()) {
          const isStatic = /\bstatic\b/.test(fn[1]);
          if (fn[5] === ";") s = { name: fn[2], kind: "proto", start: n, end: k, exported: !isStatic };
          else s = { name: fn[2], kind: "function", start: n, end: blockEnd(code, n, false), exported: !isStatic && !header };
        } else {
          const v = /^((?:static|volatile|const|unsigned|signed|struct)\s+)*[\w\*\s]*?\b([A-Za-z_]\w*)\s*(\[[^\]]*\]\s*)*(=|;)/.exec(line);
          if (v && !C_KEYWORDS.has(v[2])) {
            const end = blockEnd(code, n, true);
            s = { name: v[2], kind: "var", start: n, end, exported: !/\bstatic\b/.test(line) };
          }
        }
      }
      if (s) {
        out.push({ ...s, start: s.start + 1, end: s.end + 1, doc: docAbove(lines, s.start) });
        for (let k = n; k < s.end; k++) for (const c of code[k]) depth += c === "{" ? 1 : c === "}" ? -1 : 0;
        n = s.end;
        for (const c of code[n]) depth += c === "{" ? 1 : c === "}" ? -1 : 0;
        if (depth < 0) depth = 0;
        continue;
      }
    }
    for (const c of line) depth += c === "{" ? 1 : c === "}" ? -1 : 0;
    if (depth < 0) depth = 0;
  }
  return out;
}
function symbolsOfAsm(file: string): Symbol[] {
  const lines = texts[file].split("\n");
  const code = mask(texts[file]).split("\n");
  const globals = new Set([...texts[file].matchAll(/^\s*\.globa?l\s+(\w+)/gm)].map((m) => m[1]));
  const out: Symbol[] = [];
  const starts: number[] = [];
  code.forEach((line, n) => {
    let m: RegExpExecArray | null;
    if ((m = /^([A-Za-z_]\w*):/.exec(line))) {
      out.push({ name: m[1], kind: "label", start: n + 1, end: n + 1, exported: globals.has(m[1]), doc: docAbove(lines, n) });
      starts.push(n);
    } else if ((m = /^\s*\.macro\s+(\w+)/.exec(line))) {
      const end = code.findIndex((l, k) => k > n && /^\s*\.endm\b/.test(l));
      out.push({ name: m[1], kind: "macro", start: n + 1, end: end + 1, exported: false, doc: docAbove(lines, n) });
    }
  });
  for (const s of out) {
    if (s.kind !== "label") continue;
    let k = s.start;
    while (k < code.length && !/^[A-Za-z_]\w*:/.test(code[k]) && !/^\s*\.(section|macro|global)\b/.test(code[k]) && !/^\s*$/.test(code[k])) k++;
    s.end = Math.max(s.start, k);
  }
  return out;
}
function symbolsOfMake(file: string): Symbol[] {
  const lines = texts[file].split("\n");
  const out: Symbol[] = [];
  lines.forEach((line, n) => {
    let m: RegExpExecArray | null;
    if ((m = /^([A-Za-z_]\w*)\s*[:?+]?=/.exec(line))) {
      let end = n;
      while (lines[end].endsWith("\\") && end + 1 < lines.length) end++;
      out.push({ name: m[1], kind: "var", start: n + 1, end: end + 1, exported: true, doc: docAbove(lines, n) });
    } else if ((m = /^([\w.%-]+(?:\s+[\w.%-]+)*)\s*:(?!=)/.exec(line)) && !line.startsWith(".PHONY") && !m[1].includes("%")) {
      let end = n;
      while (end + 1 < lines.length && lines[end + 1].startsWith("\t")) end++;
      out.push({ name: m[1].split(/\s+/)[0], kind: "target", start: n + 1, end: end + 1, exported: true, doc: docAbove(lines, n) });
    }
  });
  return out;
}
function symbolsOfLd(file: string): Symbol[] {
  const out: Symbol[] = [];
  mask(texts[file]).split("\n").forEach((line, n) => {
    const m = /^\s*(\w+)\s*=\s*\./.exec(line) ?? /^\s*(\.\w+)\s*:/.exec(line);
    if (m) out.push({ name: m[1], kind: m[1].startsWith(".") ? "label" : "var", start: n + 1, end: n + 1, exported: true });
  });
  return out;
}
function symbolsOfPy(file: string): Symbol[] {
  const lines = texts[file].split("\n");
  const out: Symbol[] = [];
  lines.forEach((line, n) => {
    let m: RegExpExecArray | null;
    if ((m = /^def\s+(\w+)/.exec(line))) {
      let end = n + 1;
      while (end < lines.length && (lines[end].startsWith(" ") || !lines[end].trim())) end++;
      while (end > n + 1 && !lines[end - 1].trim()) end--;
      out.push({ name: m[1], kind: "function", start: n + 1, end, exported: true, doc: docAbove(lines, n) });
    } else if ((m = /^([A-Z_]+)\s*=/.exec(line))) {
      let end = n;
      if (/[\[\(\{]\s*$/.test(line)) while (end + 1 < lines.length && !/^[\]\)\}]/.test(lines[end])) end++;
      out.push({ name: m[1], kind: "var", start: n + 1, end: end + 1, exported: true, doc: docAbove(lines, n) });
    }
  });
  return out;
}
function symbolsOfTs(file: string): Symbol[] {
  const lines = texts[file].split("\n");
  const out: Symbol[] = [];
  lines.forEach((line, n) => {
    const m = /^(?:\s{2})?(?:export\s+)?(?:async\s+)?(function|const|let|type)\s+([A-Za-z_$][\w$]*)/.exec(line);
    if (!m) return;
    const indent = line.search(/\S/);
    let end = n;
    if (m[1] === "function" || /[{[(]\s*$/.test(line)) {
      end = lines.findIndex((l, k) => k > n && l.search(/\S/) === indent && /^\s*[}\])]/.test(l));
      if (end < 0) end = n;
    } else {
      while (end + 1 < lines.length && !/;\s*$/.test(lines[end])) end++;
    }
    out.push({ name: m[2], kind: m[1] === "function" ? "function" : m[1] === "type" ? "type" : "var", start: n + 1, end: end + 1,
      exported: indent === 0, doc: docAbove(lines, n) });
  });
  for (const s of out) {
    const parent = out.filter((p) => p.kind === "function" && p !== s && p.start < s.start && p.end >= s.end).sort((a, b) => b.start - a.start)[0];
    if (parent) s.parent = parent.name;
  }
  return out;
}
const symbols: Record<string, Symbol[]> = {};
for (const f of files) {
  const l = lang(f);
  symbols[f] = l === "c" ? symbolsOfC(f) : l === "asm" ? symbolsOfAsm(f) : l === "make" ? symbolsOfMake(f)
    : l === "ld" ? symbolsOfLd(f) : l === "py" ? symbolsOfPy(f) : l === "ts" ? symbolsOfTs(f) : [];
}
type Import = { from: string; names: string[] };
const imports: Record<string, Import[]> = {};
for (const f of files) {
  if (lang(f) !== "c") continue;
  const dir = f.includes("/") ? f.slice(0, f.lastIndexOf("/") + 1) : "";
  imports[f] = [...texts[f].matchAll(/^\s*#\s*include\s+"([^"]+)"/gm)].map((m) => ({ from: dir + m[1], names: [] }));
}
const slug = (text: string) =>
  text.toLowerCase().replace(/<[^>]+>/g, "").replace(/&[a-z]+;/g, "").replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "");
const pages = readdirSync(DIY).filter((f) => f.endsWith(".html"));
const refs: Record<string, Target> = {};
const broken: string[] = [];
type Entry = { title: string; page: string; anchor?: string; kind: string; detail?: string };
const search: Entry[] = [];
function resolve(ref: string): Target | string {
  const at = ref.indexOf("#");
  const file = at < 0 ? ref : ref.slice(0, at);
  const target = at < 0 ? "" : ref.slice(at + 1);
  const text = texts[file];
  if (text === undefined) return `no such file ${file}`;
  const lines = text.split("\n");
  if (!target) return { file, start: 1, end: lines.length };
  const range = /^L(\d+)(?:-L?(\d+))?$/.exec(target);
  if (range) {
    const start = Number(range[1]);
    const end = Number(range[2] ?? range[1]);
    if (end > lines.length) return `line ${end} is past the end of ${file}`;
    return { file, start, end };
  }
  if (target.startsWith("~")) {
    const found = lines.findIndex((l) => l.includes(target.slice(1)));
    return found < 0 ? `no line contains "${target.slice(1)}" in ${file}` : { file, start: found + 1, end: found + 1 };
  }
  const dot = target.indexOf(".", 1);
  const [parent, name] = dot > 0 ? [target.slice(0, dot), target.slice(dot + 1)] : [undefined, target];
  const found = symbols[file].find((s) => s.name === name && (!parent || s.parent === parent))
    ?? symbols[file].find((s) => s.name === target);
  if (!found) return `no symbol ${target} in ${file}`;
  return { file, start: found.start, end: found.end, symbol: target };
}
for (const page of pages) {
  const html = await Bun.file(DIY + page).text();
  for (const [, ref] of html.matchAll(/data-(?:ref|src)="([^"]+)"/g)) {
    const target = resolve(ref);
    if (typeof target === "string") broken.push(`${page}: ${ref}: ${target}`);
    else refs[ref] = target;
  }
  const title = /<h1[^>]*>([\s\S]*?)<\/h1>/.exec(html)?.[1].replace(/<[^>]+>/g, "").trim() ?? page;
  search.push({ title, page, kind: "page" });
  for (const [, level, id, inner] of html.matchAll(/<h([23])(?:\s+id="([^"]+)")?[^>]*>([\s\S]*?)<\/h\1>/g)) {
    const text = inner.replace(/<[^>]+>/g, "").replace(/&amp;/g, "&").trim();
    search.push({ title: text, page, anchor: id ?? slug(inner), kind: level === "2" ? "section" : "subsection", detail: title });
  }
}
const ids: Record<string, Set<string>> = {};
for (const e of search) (ids[e.page] ??= new Set()).add(e.anchor ?? "");
for (const page of pages) {
  const html = await Bun.file(DIY + page).text();
  for (const [, id] of html.matchAll(/\sid="([^"]+)"/g)) ids[page].add(id);
}
for (const page of pages) {
  const html = await Bun.file(DIY + page).text();
  for (const [, target, anchor] of html.matchAll(/href="([\w-]+\.html)?(?:#([^"]*))?"/g)) {
    const to = target ?? page;
    if (to === "source.html") continue;
    if (!ids[to]) broken.push(`${page}: link to missing page ${to}`);
    else if (anchor && !ids[to].has(anchor)) broken.push(`${page}: no #${anchor} on ${to}`);
  }
}
for (const f of files) {
  search.push({ title: f, page: "source.html", anchor: f, kind: "file" });
  for (const s of symbols[f]) {
    search.push({ title: s.parent ? `${s.parent}.${s.name}` : s.name, page: "source.html", anchor: `${f}:${s.start}-${s.end}`, kind: s.kind, detail: f });
  }
}

const UPSTREAM = ["LICENSE", "Makefile", "Readme.md", "boot.S", "io.h", "kernel.c", "link.ld",
  "serial.c", "serial.h", "string.c", "string.h", "types.h"];
const upstreamNames = new Set(UPSTREAM.map((f) => f.toLowerCase()));
const newFiles = files.filter((f) => !upstreamNames.has(f.split("/").pop()!.toLowerCase()));
const commit = process.env.GITHUB_SHA ? `commit ${process.env.GITHUB_SHA.slice(0, 7)}` : "the working tree";
const data = {
  commit,
  built: new Date().toISOString(),
  files: Object.fromEntries(files.map((f) => [f, { lang: lang(f), text: texts[f] }])),
  symbols,
  imports,
  refs,
  search,
  newFiles,
};
const banner = `/* Auto-generated by diy/build.ts. Do not edit manually. */\n`;
await Bun.write(`${DIY}assets/data.js`, `${banner}window.DOCS = ${JSON.stringify(data)};\n`);
await Bun.write(`${DIY}assets/live.js`, `${banner}window.LIVE = {};\n`);
console.log(`${files.length} files, ${Object.values(symbols).flat().length} symbols, ${Object.keys(refs).length} references, ${pages.length} pages (at ${commit})`);
if (broken.length) {
  console.error(`\n${broken.length} broken reference(s):\n  ${broken.join("\n  ")}`);
  process.exit(1);
}
