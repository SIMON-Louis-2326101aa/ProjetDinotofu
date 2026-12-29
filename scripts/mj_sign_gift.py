#!/usr/bin/env python3
"""
Local MJ Signing Tool (Ed25519) for ProjetDinotofu.
Reads the private signing key exclusively via --key or the DINOTOFU_MJ_KEY environment variable (kept strictly outside Git).
Produces portable DINO-<payload>.<sig> gift codes and signed TournamentDate.txt entries!

Examples:
  # 1. Targeted auto-delivery gift (use mj_gifts.local.txt for local tests, mj_gifts.txt for releases):
  python3 scripts/mj_sign_gift.py \
      --id cadeau_joueur --scope auto --target "NomCompte/NomPerso" \
      --reward "item:bonnet_dane" --title "Bonnet d'ane officiel du MJ" \
      --note "Decerne par le MJ."

  # 2. Account-wide opt-in gift code to share with any player on Discord:
  python3 scripts/mj_sign_gift.py \
      --id lancement_2026 --scope account --target "*/*" \
      --reward "copper:100" --title "Bourse de bienvenue" \
      --note "Offert par le createur (activable au choix sur chaque perso)."

  # 3. Sign an official TournamentDate.txt period (tamper-proof):
  python3 scripts/mj_sign_gift.py \
      --sign-tournament "winter_2026|Tournoi d'Hiver 2026|2026-12-20|2027-01-05"

  # 3. Custom unique exclusive souvenir item without recompiling the game:
  python3 scripts/mj_sign_gift.py \
      --id coupe_hiver --scope account --target "*/*" \
      --reward "unique:medaille_hiver:Medaille du Froid 2026" \
      --title "Souvenir d'hiver" --note "Objet unique de collection."
"""

import argparse
import base64
import os
import sys
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives import serialization

ENV_KEY_VAR = "DINOTOFU_MJ_KEY"


def b64url(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).rstrip(b"=").decode("ascii")


def load_or_create_key(key_path: str) -> Ed25519PrivateKey:
    os.makedirs(os.path.dirname(key_path), mode=0o700, exist_ok=True)
    if os.path.exists(key_path):
        with open(key_path, "rb") as f:
            return Ed25519PrivateKey.from_private_bytes(f.read())
    priv = Ed25519PrivateKey.generate()
    raw = priv.private_bytes(
        encoding=serialization.Encoding.Raw,
        format=serialization.PrivateFormat.Raw,
        encryption_algorithm=serialization.NoEncryption(),
    )
    with open(key_path, "wb") as f:
        f.write(raw)
    os.chmod(key_path, 0o600)
    return priv


def sanitize_field(value: str) -> str:
    return value.replace(";", ",").replace("\n", " ").replace("\r", " ").strip()


def main() -> int:
    parser = argparse.ArgumentParser(description="Sign a Dinotofu Ed25519 MJ gift code or official tournament entry.")
    parser.add_argument(
        "--key",
        default=os.environ.get(ENV_KEY_VAR, ""),
        help=f"Path to local private Ed25519 key (or set {ENV_KEY_VAR} env var; never stored in Git)",
    )
    parser.add_argument("--show-pubkey", action="store_true", help="Only print the public key hex and exit")
    parser.add_argument("--sign-tournament", default="", help="Sign an official tournament line: 'id|name|YYYY-MM-DD|YYYY-MM-DD'")
    parser.add_argument("--id", help="Unique gift ID (anti-duplicate)")
    parser.add_argument("--kid", default="k1", help="Key ID in the game's trusted keyring (default: k1; bump to k2 if rotating keys)")
    parser.add_argument("--scope", choices=["char", "account", "auto"], default="char")
    parser.add_argument("--target", default="*/*", help="Target(s) comma-separated: 'Account/Character' or 'Acct1/*,Acct2/*' or '*/*'")
    parser.add_argument("--max-global", type=int, default=0, help="Global server-side activation cap (0 = offline-usable 1x per player; e.g. 1 or 1000 for online server-verified cap)")
    parser.add_argument("--reward", help="Reward spec: copper:<N>, item:bonnet_dane, unique:<id>:<name>, potion:heal:<N>")
    parser.add_argument("--title", default="", help="Display title of the gift")
    parser.add_argument("--note", default="", help="Optional RP note displayed to the player")
    parser.add_argument("--append-auto-file", default="", help="Optional path (e.g. assets/config/mj_gifts.txt) to append the signed code")
    args = parser.parse_args()

    if not args.key:
        parser.error(f"Missing private key path: pass --key <path> or set {ENV_KEY_VAR}.")

    priv = load_or_create_key(args.key)
    pub_hex = priv.public_key().public_bytes(
        encoding=serialization.Encoding.Raw,
        format=serialization.PublicFormat.Raw,
    ).hex()

    if args.show_pubkey:
        print(pub_hex)
        return 0

    if args.sign_tournament:
        parts = [p.strip() for p in args.sign_tournament.split("|")]
        if len(parts) != 4 or any(not p for p in parts):
            parser.error("--sign-tournament expects 'id|name|YYYY-MM-DD|YYYY-MM-DD'")
        tid, tname, tstart, tend = parts
        msg = f"DTF_TRN_V1|{tid}|{tname}|{tstart}|{tend}".encode("utf-8")
        sig = b64url(priv.sign(msg))
        line = f"{tid} | {tname} | {tstart} | {tend} | SIG:{sig}"
        if args.append_auto_file:
            os.makedirs(os.path.dirname(args.append_auto_file) or ".", exist_ok=True)
            with open(args.append_auto_file, "a", encoding="utf-8") as f:
                f.write(line + "\n")
        print(line)
        return 0

    if not args.id or not args.reward:
        parser.error("--id and --reward are required unless --show-pubkey is set.")

    parts = [
        "v=1",
        f"kid={sanitize_field(args.kid)}",
        f"id={sanitize_field(args.id)}",
        f"scope={args.scope}",
        f"target={sanitize_field(args.target)}",
        f"reward={sanitize_field(args.reward)}",
    ]
    if args.max_global > 0:
        parts.append(f"max_global={args.max_global}")
    if args.title:
        parts.append(f"title={sanitize_field(args.title)}")
    if args.note:
        parts.append(f"note={sanitize_field(args.note)}")

    payload = ";".join(parts).encode("utf-8")
    sig = priv.sign(payload)
    token = f"DINO-{b64url(payload)}.{b64url(sig)}"

    if args.append_auto_file:
        os.makedirs(os.path.dirname(args.append_auto_file) or ".", exist_ok=True)
        with open(args.append_auto_file, "a", encoding="utf-8") as f:
            f.write(f"# {args.title or args.id} ({args.target})\n")
            f.write(token + "\n")

    print(token)
    return 0


if __name__ == "__main__":
    sys.exit(main())
