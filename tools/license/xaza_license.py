#!/usr/bin/env python3
"""XAZA licence keys (Ed25519, offline).

  xaza_license.py genkey  --out private.key      # once; prints the public key hex for CMake
  xaza_license.py issue   --key private.key --name "Ana" --email ana@x.com --order txn_123
  xaza_license.py verify  --pub <hex> <key text>

Key format (must match modules/xalza_core/licensing/License.cpp):
  XAZA1-<base64url(payload JSON)>.<base64url(signature)>
Never commit a private key. Production key lives in the sales webhook secret store.
"""
import argparse, base64, json, sys, time
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey
from cryptography.hazmat.primitives import serialization

PRODUCT = "XAZA-MX"


def b64u(b: bytes) -> str:
    return base64.urlsafe_b64encode(b).rstrip(b"=").decode()


def unb64u(s: str) -> bytes:
    return base64.urlsafe_b64decode(s + "=" * (-len(s) % 4))


def load_private(path: str) -> Ed25519PrivateKey:
    raw = bytes.fromhex(open(path).read().strip())
    return Ed25519PrivateKey.from_private_bytes(raw)


def public_hex(sk: Ed25519PrivateKey) -> str:
    return sk.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw).hex()


def issue(sk: Ed25519PrivateKey, name: str, email: str, order: str, iat: int | None = None) -> str:
    payload = json.dumps({"v": 1, "prd": PRODUCT, "name": name, "email": email, "order": order,
                          "iat": int(iat if iat is not None else time.time())},
                         separators=(",", ":"), ensure_ascii=False).encode()
    return "XAZA1-" + b64u(payload) + "." + b64u(sk.sign(payload))


def verify(pub_hex: str, key: str) -> dict:
    key = "".join(key.split())
    if not key.startswith("XAZA1-"):
        raise ValueError("not a XAZA key")
    p, s = key[6:].split(".", 1)
    payload = unb64u(p)
    Ed25519PublicKey.from_public_bytes(bytes.fromhex(pub_hex)).verify(unb64u(s), payload)
    data = json.loads(payload)
    if data.get("v") != 1 or data.get("prd") != PRODUCT:
        raise ValueError("wrong product/version")
    return data


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    g = sub.add_parser("genkey"); g.add_argument("--out", required=True)
    i = sub.add_parser("issue"); i.add_argument("--key", required=True)
    i.add_argument("--name", required=True); i.add_argument("--email", default=""); i.add_argument("--order", default="")
    v = sub.add_parser("verify"); v.add_argument("--pub", required=True); v.add_argument("key")
    a = ap.parse_args()

    if a.cmd == "genkey":
        sk = Ed25519PrivateKey.generate()
        raw = sk.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption())
        with open(a.out, "x") as f:
            f.write(raw.hex() + "\n")
        print("public key (XAZA_LICENSE_PUBKEY):", public_hex(sk))
    elif a.cmd == "issue":
        print(issue(load_private(a.key), a.name, a.email, a.order))
    else:
        try:
            print(json.dumps(verify(a.pub, a.key), ensure_ascii=False))
        except Exception as e:
            print("INVALID:", e); sys.exit(1)


if __name__ == "__main__":
    main()
