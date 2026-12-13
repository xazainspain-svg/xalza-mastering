// node --test sales/worker/test/ : checks the worker against the C++/Python key format.
import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { createHmac } from "node:crypto";
import worker, { issueKey, verifyPaddleSignature } from "../src/index.js";

const SEED = process.env.XAZA_TEST_SEED || "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60"; // RFC 8032 test 1
const PUB = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";
const here = new URL("../../../tools/license/xaza_license.py", import.meta.url).pathname;

test("worker key verifies with the Python tool (same format as the plugins)", async () => {
  const key = await issueKey(SEED, { name: "Ana Núñez", email: "ana@example.com", order: "txn_01abc", iat: 1765584000 });
  const out = execFileSync("python3", [here, "verify", "--pub", PUB, key]).toString();
  assert.equal(JSON.parse(out).name, "Ana Núñez");
});

function memKV() {
  const m = new Map();
  return { get: async (k, t) => (m.has(k) ? (t === "json" ? JSON.parse(m.get(k)) : m.get(k)) : null), put: async (k, v) => m.set(k, v), m };
}

test("webhook issues once, lookup needs the matching email", async () => {
  const env = { LICENSES: memKV(), PADDLE_WEBHOOK_SECRET: "pdl_ntfset_test", PADDLE_API: "https://paddle.test",
                PADDLE_API_KEY: "k", LICENSE_PRIVATE_KEY: SEED, PADDLE_PRICE_IDS: "pri_xaza", SITE_ORIGIN: "https://xaza.audio" };
  globalThis.fetch = async (url) => {
    assert.match(String(url), /customers\/ctm_1$/);
    return new Response(JSON.stringify({ data: { email: "Ana@Example.com", name: "Ana" } }));
  };
  const body = JSON.stringify({ event_type: "transaction.completed",
    data: { id: "txn_01abc", customer_id: "ctm_1", items: [{ price: { id: "pri_xaza" } }] } });
  const ts = Math.floor(Date.now() / 1000);
  const sig = `ts=${ts};h1=${createHmac("sha256", env.PADDLE_WEBHOOK_SECRET).update(`${ts}:${body}`).digest("hex")}`;
  const post = (s) => worker.fetch(new Request("https://k.xaza.audio/paddle/webhook", { method: "POST", body, headers: { "Paddle-Signature": s } }), env);

  assert.equal((await post("ts=1;h1=00")).status, 401);
  assert.equal(await (await post(sig)).text(), "issued");
  assert.equal(await (await post(sig)).text(), "already issued");

  const bad = await worker.fetch(new Request("https://k.xaza.audio/api/license?txn=txn_01abc&email=x@y.z"), env);
  assert.equal(bad.status, 404);
  const ok = await (await worker.fetch(new Request("https://k.xaza.audio/api/license?txn=txn_01abc&email=ana@example.com"), env)).json();
  assert.ok(ok.ready && ok.key.startsWith("XAZA1-"));
  execFileSync("python3", [here, "verify", "--pub", PUB, ok.key]);
});

test("stale or forged Paddle signatures are rejected", async () => {
  assert.equal(await verifyPaddleSignature("ts=100;h1=abcd", "{}", "s", 100000), false);
  assert.equal(await verifyPaddleSignature(null, "{}", "s"), false);
});
