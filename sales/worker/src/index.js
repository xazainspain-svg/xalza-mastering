// XAZA licence server (Cloudflare Worker).
//  POST /paddle/webhook        Paddle Billing "transaction.completed" -> issue key, store, email it
//  GET  /api/license?txn=&email=   checkout success page fetches the key for that order
//
// Bindings (wrangler.toml / dashboard):
//   KV  LICENSES                 txn id -> { key, email, name, iat }
//   secret PADDLE_WEBHOOK_SECRET  endpoint secret key from Paddle > Notifications
//   secret PADDLE_API_KEY         to read the customer's email/name
//   secret LICENSE_PRIVATE_KEY    Ed25519 seed, 64 hex chars (tools/license/xaza_license.py genkey)
//   secret RESEND_API_KEY         transactional email (optional; without it no email is sent)
//   var    PADDLE_API             https://api.paddle.com (or https://sandbox-api.paddle.com)
//   var    PADDLE_PRICE_IDS       comma-separated price ids that grant the collection licence
//   var    MAIL_FROM              e.g. "XAZA <licences@xaza.audio>"
//   var    SITE_ORIGIN            e.g. https://xaza.audio (CORS for /api/license)

const PRODUCT = "XAZA-MX";
const enc = new TextEncoder();

const b64u = (bytes) =>
  btoa(String.fromCharCode(...new Uint8Array(bytes))).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
const hexToBytes = (hex) => new Uint8Array(hex.match(/../g).map((h) => parseInt(h, 16)));

async function importSigningKey(seedHex) {
  // PKCS#8 wrapper for a raw Ed25519 seed (RFC 8410)
  const prefix = hexToBytes("302e020100300506032b657004220420");
  const der = new Uint8Array(48);
  der.set(prefix, 0);
  der.set(hexToBytes(seedHex.trim()), 16);
  return crypto.subtle.importKey("pkcs8", der, { name: "Ed25519" }, false, ["sign"]);
}

/** Same format as tools/license/xaza_license.py and License.cpp. */
export async function issueKey(seedHex, { name, email, order, iat }) {
  const payload = enc.encode(JSON.stringify({ v: 1, prd: PRODUCT, name, email, order, iat }));
  const sig = await crypto.subtle.sign({ name: "Ed25519" }, await importSigningKey(seedHex), payload);
  return `XAZA1-${b64u(payload)}.${b64u(sig)}`;
}

/** Paddle-Signature: ts=...;h1=...  -> HMAC-SHA256(secret, `${ts}:${body}`) */
export async function verifyPaddleSignature(header, body, secret, nowSeconds = Date.now() / 1000) {
  if (!header) return false;
  const parts = Object.fromEntries(header.split(";").map((p) => p.split("=", 2)));
  const ts = Number(parts.ts);
  if (!ts || !parts.h1 || Math.abs(nowSeconds - ts) > 300) return false;
  const key = await crypto.subtle.importKey("raw", enc.encode(secret), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  const mac = new Uint8Array(await crypto.subtle.sign("HMAC", key, enc.encode(`${parts.ts}:${body}`)));
  const hex = [...mac].map((b) => b.toString(16).padStart(2, "0")).join("");
  if (hex.length !== parts.h1.length) return false;
  let diff = 0;
  for (let i = 0; i < hex.length; i++) diff |= hex.charCodeAt(i) ^ parts.h1.charCodeAt(i);
  return diff === 0;
}

async function paddleCustomer(env, id) {
  const r = await fetch(`${env.PADDLE_API}/customers/${id}`, { headers: { Authorization: `Bearer ${env.PADDLE_API_KEY}` } });
  if (!r.ok) throw new Error(`Paddle customer ${id}: ${r.status}`);
  return (await r.json()).data;
}

async function sendLicenceMail(env, to, name, key) {
  if (!env.RESEND_API_KEY) return;
  const text =
    `Hola ${name || ""},\n\nGracias por comprar XAZA Mastering Collection.\n\n` +
    `Tu clave de licencia (pégala en cualquier plugin XAZA > Activate):\n\n${key}\n\n` +
    `Descargas: ${env.SITE_ORIGIN}/download\n\nXAZA`;
  const r = await fetch("https://api.resend.com/emails", {
    method: "POST",
    headers: { Authorization: `Bearer ${env.RESEND_API_KEY}`, "Content-Type": "application/json" },
    body: JSON.stringify({ from: env.MAIL_FROM, to: [to], subject: "Tu licencia de XAZA Mastering Collection", text }),
  });
  if (!r.ok) throw new Error(`mail: ${r.status} ${await r.text()}`);
}

async function handleWebhook(request, env) {
  const body = await request.text();
  if (!(await verifyPaddleSignature(request.headers.get("Paddle-Signature"), body, env.PADDLE_WEBHOOK_SECRET)))
    return new Response("bad signature", { status: 401 });

  const event = JSON.parse(body);
  if (event.event_type !== "transaction.completed") return new Response("ignored");

  const txn = event.data;
  const priceIds = (env.PADDLE_PRICE_IDS || "").split(",").map((s) => s.trim()).filter(Boolean);
  const grants = (txn.items || []).some((it) => priceIds.includes(it.price?.id ?? it.price_id));
  if (!grants) return new Response("no licensed product");

  const existing = await env.LICENSES.get(txn.id, "json");
  if (existing) return new Response("already issued");   // Paddle retries deliveries

  const customer = await paddleCustomer(env, txn.customer_id);
  const record = {
    name: customer.name || customer.email,
    email: customer.email,
    order: txn.id,
    iat: Math.floor(Date.now() / 1000),
  };
  record.key = await issueKey(env.LICENSE_PRIVATE_KEY, record);
  await env.LICENSES.put(txn.id, JSON.stringify(record));
  await env.LICENSES.put(`email:${record.email.toLowerCase()}:${txn.id}`, txn.id);
  await sendLicenceMail(env, record.email, record.name, record.key);
  return new Response("issued");
}

async function handleLookup(url, env) {
  const cors = { "Access-Control-Allow-Origin": env.SITE_ORIGIN || "*", "Content-Type": "application/json" };
  const txn = url.searchParams.get("txn") || "";
  const email = (url.searchParams.get("email") || "").toLowerCase();
  const rec = /^txn_[a-z0-9]+$/.test(txn) ? await env.LICENSES.get(txn, "json") : null;
  if (!rec || rec.email.toLowerCase() !== email)
    return new Response(JSON.stringify({ ready: false }), { status: 404, headers: cors });
  return new Response(JSON.stringify({ ready: true, name: rec.name, key: rec.key }), { headers: cors });
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    try {
      if (request.method === "POST" && url.pathname === "/paddle/webhook") return await handleWebhook(request, env);
      if (request.method === "GET" && url.pathname === "/api/license") return await handleLookup(url, env);
      return new Response("not found", { status: 404 });
    } catch (e) {
      console.error(e);
      return new Response("error", { status: 500 });   // Paddle will retry
    }
  },
};
