import { test } from "node:test";
import assert from "node:assert/strict";
import { once } from "node:events";
import {
  mkdtempSync,
  mkdirSync,
  readdirSync,
  rmSync,
  writeFileSync,
} from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { preview } from "../scripts/docs/preview.mjs";

async function start(t, root, generatePanel) {
  const server = preview(root, generatePanel).listen(0, "127.0.0.1");
  await once(server, "listening");
  t.after(() => server.close());
  return (path) =>
    fetch("http://127.0.0.1:" + server.address().port + "/" + path);
}

test("each published page renders with working local links", async (t) => {
  const get = await start(t);
  for (const name of readdirSync(
    new URL("../doc/manual/", import.meta.url),
  ).filter((name) => name.endsWith(".md"))) {
    const response = await get(name);
    assert.equal(response.status, 200, name);
    const html = await response.text();
    assert.doesNotMatch(html, /images\/panels\//, name);
    assert.match(html, /User Manual<\/h1>/, name);
    assert.doesNotMatch(html, /<aside>/, name);
    if (name === "plugin.md") {
      assert.doesNotMatch(html, /class="listing"/);
    } else {
      const slug = name.slice(0, -3);
      assert.ok(html.includes('src="/panels/' + slug + '.png"'), name);
      assert.doesNotMatch(html, /<img[^>]+https?:/);
      assert.match(
        html,
        /<header>[\s\S]*href="#manual"[\s\S]*<\/header>\s*<main><h1 id="manual">/,
      );
    }
    for (const [, src] of html.matchAll(/<img src="([^"]+)"/g)) {
      const image = await get(src);
      assert.equal(image.status, 200, src);
      assert.match(image.headers.get("content-type"), /^image\//);
      await image.body.cancel();
    }
  }
  for (const path of ["plugin.json", "%2e%2e%2fplugin.json", "scripts/dev.sh"])
    assert.equal((await get(path)).status, 404);
});

test("editing pages and adding images refreshes diagnostics", async (t) => {
  const root = mkdtempSync(join(tmpdir(), "manual-test-"));
  t.after(() => rmSync(root, { recursive: true, force: true }));
  mkdirSync(join(root, "doc/manual/images"), { recursive: true });
  writeFileSync(
    join(root, "plugin.json"),
    JSON.stringify({ name: "Test", modules: [] }),
  );
  writeFileSync(
    join(root, "doc/manual/plugin.md"),
    "[Link](other.md#New-Heading) ![Image](images/test.png)\n\n<script>alert(1)</script>",
  );
  const get = await start(t, root);
  const version = await (await get("version")).text();
  const html = await (await get("")).text();
  assert.match(html, /<aside>.*other.md#New-Heading.*images\/test.png/);
  assert.doesNotMatch(html, /<script>alert/);
  writeFileSync(join(root, "doc/manual/other.md"), "## New heading");
  writeFileSync(join(root, "doc/manual/images/test.png"), "image");
  assert.notEqual(await (await get("version")).text(), version);
  assert.match(
    await (await get("")).text(),
    /<aside>.*other.md#New-Heading<\/aside>/,
  );
  writeFileSync(join(root, "doc/manual/other.md"), "## New Heading");
  assert.doesNotMatch(await (await get("")).text(), /<aside>/);
});

test("render only published panels and reuse them during live reload", async (t) => {
  const calls = [];
  const get = await start(t, undefined, async (slug) => {
    calls.push(slug);
    return Buffer.from("local panel");
  });
  for (const path of [
    "panels/computerscare-missing.png",
    "panels/..%2Fplugin.png",
  ])
    assert.equal((await get(path)).status, 404);
  const fetchPanel = () => get("panels/computerscare-blunch.png");
  for (const response of await Promise.all([fetchPanel(), fetchPanel()])) {
    assert.equal(response.headers.get("content-type"), "image/png");
    assert.equal(await response.text(), "local panel");
  }
  assert.deepEqual(calls, ["computerscare-blunch"]);
});

test("only the panel directory is excluded, regardless of image order", async (t) => {
  const root = mkdtempSync(join(tmpdir(), "manual-panels-"));
  t.after(() => rmSync(root, { recursive: true, force: true }));
  const dir = join(root, "doc/manual");
  mkdirSync(join(dir, "images/panels"), { recursive: true });
  writeFileSync(
    join(root, "plugin.json"),
    JSON.stringify({ name: "Test", modules: [] }),
  );
  writeFileSync(join(dir, "images/example.png"), "example");
  writeFileSync(join(dir, "images/panels/intro.png"), "panel");
  writeFileSync(
    join(dir, "plugin.md"),
    [
      "![First](images/example.png)",
      "![Panel](./images/panels/intro.png)",
      "Instructions",
      "![Panel](images/panels/intro.png)",
    ].join("\n\n"),
  );
  const get = await start(t, root);
  const html = await (await get("")).text();
  assert.match(html, /images\/example.png/);
  assert.match(html, /Instructions/);
  assert.doesNotMatch(html, /intro.png|<aside>/);
  assert.equal((await get("images/panels/intro.png")).status, 404);
});
