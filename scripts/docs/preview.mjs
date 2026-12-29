import { createHash } from "node:crypto";
import { spawn } from "node:child_process";
import { readFileSync, readdirSync, statSync } from "node:fs";
import { createServer } from "node:http";
import { join, extname } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import MarkdownIt from "markdown-it";

const repo = fileURLToPath(new URL("../../", import.meta.url));
const md = new MarkdownIt();
const escape = md.utils.escapeHtml;
const types = {
  ".png": "image/png",
  ".jpg": "image/jpeg",
  ".jpeg": "image/jpeg",
  ".svg": "image/svg+xml",
  ".webp": "image/webp",
  ".gif": "image/gif",
};
const read = (path) => readFileSync(path, "utf8");

function parse(source) {
  const tokens = md.parse(source, {});
  const ids = new Set(["manual"]);
  for (const [i, token] of tokens.entries()) {
    if (token.type !== "heading_open") continue;
    const heading = tokens[i + 1];
    const base =
      heading.children
        .map((t) => t.content)
        .join("")
        .replace(/[^\p{L}\p{N}]+/gu, "-")
        .replace(/^-|-$/g, "") || "section";
    let id = base;
    for (let n = 2; ids.has(id); n++) id = base + "-" + n;
    ids.add(id);
    token.attrSet("id", id);
    // Only generated markup, never raw HTML from the manual.
    const link = new token.constructor("html_inline", "", 0);
    link.content = ' <a class="anchor" href="#' + id + '">¶</a>';
    heading.children.push(link);
  }
  return { tokens, ids };
}

function render(page, pages, images, dir, version) {
  const parsed = new Map();
  function get(name) {
    if (!parsed.has(name)) parsed.set(name, parse(read(join(dir, name))));
    return parsed.get(name);
  }
  const { tokens } = get(page);
  const errors = new Set();
  for (const block of tokens) {
    for (const token of block.children || []) {
      const image = token.type === "image";
      if (!image && token.type !== "link_open") continue;
      const href = token.attrGet(image ? "src" : "href");
      if (!image && /^(https?:|mailto:)/i.test(href)) continue;
      const [path, hash] = md.utils.unescapeAll(href).split("#");
      let target, anchor;
      try {
        target = decodeURI(path || page).replace(/^\.\//, "");
        anchor = decodeURIComponent(hash || "");
      } catch {
        target = "";
      }
      const valid = image
        ? images.has(target)
        : pages.has(target) && (!anchor || get(target).ids.has(anchor));
      if (!valid) {
        errors.add(href);
        token.attrSet("class", "broken");
        if (image) token.attrSet("src", "data:,");
      }
    }
  }
  const options = [...pages]
    .map(
      ([key, name]) =>
        '<option value="' +
        escape(key) +
        '"' +
        (page === key ? " selected" : "") +
        ">" +
        escape(name) +
        "</option>",
    )
    .join("");
  const title = escape(pages.get(page)) + " User Manual";
  const warning = errors.size
    ? "<aside>Missing local links or images — " +
      [...errors].map(escape).join(", ") +
      "</aside>"
    : "";
  return `<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>${title}</title><link rel="stylesheet" href="/preview.css">
<nav><a href="/plugin.md">computerscare</a><select aria-label="Manual">${options}</select><small>Local preview</small></nav>
<main>${warning}<h1 id="manual">${title}</h1>${md.renderer.render(tokens, md.options, {})}</main>
<script src="/reload.js" data-version="${version}"></script></html>`;
}

export function preview(root = repo) {
  const dir = join(root, "manual");
  const manifest = join(root, "plugin.json");
  const assets = new Map(
    ["preview.css", "reload.js"].map((name) => [
      name,
      fileURLToPath(new URL(name, import.meta.url)),
    ]),
  );
  // Poll file metadata so saves by atomic rename and new images both work.
  function snapshot() {
    const files = readdirSync(dir, { recursive: true, withFileTypes: true })
      .filter((f) => f.isFile())
      .map((f) => join(f.parentPath, f.name))
      .sort();
    const digest = createHash("sha256");
    for (const path of [manifest, ...files, ...assets.values()]) {
      const { mtimeMs, size } = statSync(path);
      digest.update(path + ":" + mtimeMs + ":" + size);
    }
    const version = digest.digest("hex");
    const names = files.map((path) =>
      path.slice(dir.length + 1).replaceAll("\\", "/"),
    );
    const images = new Set(
      names.filter((name) => types[extname(name).toLowerCase()]),
    );
    const plugin = JSON.parse(read(manifest));
    const pages = new Map([["plugin.md", plugin.name]]);
    for (const m of plugin.modules)
      pages.set(m.slug + ".md", plugin.brand + " " + m.name);
    for (const name of names)
      if (name.endsWith(".md") && !pages.has(name))
        pages.set(name, name.slice(0, -3));
    for (const name of pages.keys())
      if (!names.includes(name)) pages.delete(name);
    return { version, images, pages };
  }
  return createServer((req, res) => {
    const send = (code, type, body) => {
      res.writeHead(code, {
        "Content-Type": type,
        "Cache-Control": "no-store",
        "X-Content-Type-Options": "nosniff",
        "Content-Security-Policy":
          "default-src 'self'; img-src 'self' data:; object-src 'none'; frame-ancestors 'none'",
      });
      res.end(body);
    };
    if (req.headers.host !== "127.0.0.1:" + res.socket.localPort)
      return send(403, "text/plain", "Invalid host");
    try {
      const name =
        decodeURIComponent(
          new URL(req.url, "http://localhost").pathname.slice(1),
        ) || "plugin.md";
      if (assets.has(name))
        return send(
          200,
          name.endsWith(".js") ? "text/javascript" : "text/css",
          read(assets.get(name)),
        );
      const { version, images, pages } = snapshot();
      if (name === "version") return send(200, "text/plain", version);
      if (images.has(name))
        return send(
          200,
          types[extname(name).toLowerCase()],
          readFileSync(join(dir, name)),
        );
      if (pages.has(name))
        return send(
          200,
          "text/html; charset=utf-8",
          render(name, pages, images, dir, version),
        );
      send(404, "text/plain", "Manual or image not found");
    } catch (err) {
      console.error(err.message);
      send(
        500,
        "text/plain",
        "Could not render the manual. Check the terminal.",
      );
    }
  });
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const args = process.argv.slice(2);
  const positional = args.filter((arg) => arg !== "--no-open");
  const module = positional[0] || "plugin";
  const name = module.replace(/\.md$/, "");
  const slug =
    name === "plugin" || name.startsWith("computerscare-")
      ? name
      : "computerscare-" + name;
  if (
    positional.length > 1 ||
    args.includes("--help") ||
    !/^[\w-]+$/.test(slug) ||
    !readdirSync(join(repo, "manual")).includes(slug + ".md")
  ) {
    console.log("Usage: vcv docs [module slug, e.g. blunch] [--no-open]");
    process.exit(args.includes("--help") ? 0 : 1);
  }
  const server = preview();
  server.listen(0, "127.0.0.1", () => {
    const url =
      "http://127.0.0.1:" + server.address().port + "/" + slug + ".md";
    console.log("Manual preview: " + url + "  (Ctrl+C to stop)");
    if (!args.includes("--no-open")) {
      const cmd =
        process.platform === "darwin"
          ? "open"
          : process.platform === "win32"
            ? "explorer.exe"
            : "xdg-open";
      spawn(cmd, [url], { stdio: "ignore" }).on("error", () =>
        console.warn("Open the URL above in your browser."),
      );
    }
  });
}
