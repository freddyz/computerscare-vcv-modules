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

async function start(t, root) {
  const server = preview(root).listen(0, "127.0.0.1");
  await once(server, "listening");
  t.after(() => server.close());
  return (path) =>
    fetch("http://127.0.0.1:" + server.address().port + "/" + path);
}

test("each published page renders with working local links", async (t) => {
  const get = await start(t);
  for (const name of readdirSync(new URL("../manual/", import.meta.url)).filter(
    (name) => name.endsWith(".md"),
  )) {
    const response = await get(name);
    assert.equal(response.status, 200, name);
    const html = await response.text();
    assert.match(html, /User Manual<\/h1>/, name);
    assert.doesNotMatch(html, /<aside>/, name);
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
  mkdirSync(join(root, "manual/images"), { recursive: true });
  writeFileSync(
    join(root, "plugin.json"),
    JSON.stringify({ name: "Test", modules: [] }),
  );
  writeFileSync(
    join(root, "manual/plugin.md"),
    "[Link](other.md#New-Heading) ![Image](images/test.png)\n\n<script>alert(1)</script>",
  );
  const get = await start(t, root);
  const version = await (await get("version")).text();
  const html = await (await get("")).text();
  assert.match(html, /<aside>.*other.md#New-Heading.*images\/test.png/);
  assert.doesNotMatch(html, /<script>alert/);
  writeFileSync(join(root, "manual/other.md"), "## New heading");
  writeFileSync(join(root, "manual/images/test.png"), "image");
  assert.notEqual(await (await get("version")).text(), version);
  assert.match(
    await (await get("")).text(),
    /<aside>.*other.md#New-Heading<\/aside>/,
  );
  writeFileSync(join(root, "manual/other.md"), "## New Heading");
  assert.doesNotMatch(await (await get("")).text(), /<aside>/);
});
