# Selling XAZA: licences, installers, shop

## How a sale works
1. The buyer pays on the site (`sales/site`) through the Paddle overlay checkout. Paddle is the merchant of record and handles VAT and invoices.
2. Paddle calls the webhook (`sales/worker`, a Cloudflare Worker) with `transaction.completed`.
3. The worker signs a licence key with the private Ed25519 key, stores it in KV and emails it (Resend).
4. The success panel on the site shows the key as well (it polls `/api/license`).
5. In any plug-in the buyer clicks the trial banner, pastes the key: the whole collection is unlocked, offline.

Without a key the plug-ins run fully for 14 days; after that they drop the audio for 1 s every 45 s and show a red banner.

## Keys
- `python3 tools/license/xaza_license.py genkey --out xaza_private.key` creates the production key **once**. Keep the file offline (password manager); it is the only thing that can create licences.
- Its public key goes to the repository variable `XAZA_LICENSE_PUBKEY` (the release workflow refuses to build without it).
- The private key goes to the worker: `wrangler secret put LICENSE_PRIVATE_KEY`.
- Manual key (press, support, replacement): `xaza_license.py issue --key xaza_private.key --name "..." --email ... --order manual-001`.
- Development builds use a development key whose private half is in the project files, never in the repo.

## Releasing
Push a tag `v1.0.0`: `.github/workflows/release.yml` builds, tests, signs (when the secrets exist), runs pluginval, builds the Windows installer (Inno Setup) and the macOS pkg, notarizes it and drafts a GitHub release. Without certificates the files come out named `-UNSIGNED`.

## Accounts needed
| What | Used for | Secrets |
|---|---|---|
| Apple Developer Program (99 USD/yr) | Developer ID Application + Installer certificates, notarization | `MAC_CERTS_P12_BASE64`, `MAC_CERTS_PASSWORD`, `MAC_APP_IDENTITY`, `MAC_INSTALLER_IDENTITY`, `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD` |
| Windows code signing: Azure Artifact Signing (organisations in the EU) or SSL.com eSigner (individuals) | Signing plug-ins and installer | `AZURE_*` or `ES_*` (see release.yml) |
| Paddle | Checkout, VAT, payouts | worker: `PADDLE_WEBHOOK_SECRET`, `PADDLE_API_KEY`; site: client token + price id |
| Cloudflare | Worker + KV (free tier is enough) | `wrangler.toml` KV id |
| Resend (or any mail API) | Licence email | `RESEND_API_KEY` |
| Domain (e.g. xaza.audio) | Site, mail sender, Paddle domain approval | |
| JUCE licence | Commercial closed-source release | |

## Tests
- C++: `XalzaCoreTests` (RFC 8032 vectors, key parsing, tampering).
- Worker: `cd sales/worker && node --test test/` (cross-checks keys with the Python tool).
