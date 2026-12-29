# Post-quantum readiness

A large enough quantum computer would break the public-key cryptography in use nearly
everywhere today: RSA and elliptic curves. None that can do so is known to exist. This note
says what that would mean for the board, and what would have to change.

**The board is not quantum-safe today.** Its connection to the server and the signature on
its firmware both rest on elliptic curves. Nothing here has run on a board yet.

## What we use

| Part | How it is protected | Quantum-safe? |
|---|---|---|
| Agreeing on a key with the server | TLS 1.2 with ECDHE | no |
| Knowing the server | certificates signed with ECDSA or RSA | no |
| The messages themselves | AES-GCM | yes with a 256-bit key, but only as safe as the agreed key |
| Firmware | ECDSA P-256, checked by the bootloader (MCUboot) | no |
| The device key | a random secret of 256 bits, sent inside TLS | yes in itself, but only as safe as the connection |

`config/tls_config.h` chooses the first three, `scripts/signing_key.sh` the fourth. The device
key has 256 bits if it was made with `openssl rand -hex 32`, as the server's README says.

## What could go wrong, and when

- **Recorded now, read later.** Someone who records the connection today could decrypt it once
  such a computer exists. The readings matter little by then. The device key does, and so does
  a firmware download, which contains the device key and the Wi-Fi password. Changing both
  makes a recording worthless.
- **Forged later.** A signature cannot be forged in advance, so firmware and certificates are
  safe until such a computer exists. From then on, anyone could sign firmware for our boards.
  The public key is in the bootloader, which cannot be updated over the network, so **a board
  that must last that long needs a safe bootloader before it leaves**.

Firmware therefore comes first for boards with a long life, and the connection first for
secrets that must last.

## What the SDK offers

Looked up in SDK 26.12, not tried:

| Need | In the SDK | Missing |
|---|---|---|
| Key agreement (ML-KEM) | Mbed TLS 3.6.7, which we use, and 4.2.0 both have TLS 1.3 | neither has a TLS group with ML-KEM, so TLS 1.3 alone would not help |
| Firmware signatures (ML-DSA) | NXP's `els_pkc/pqc` add-on, which lists the RW61x as a target | MCUboot and its `imgtool` 2.5.0 offer only RSA, ECDSA and Ed25519 for signing |
| Firmware signatures (LMS) | Mbed TLS 3.6.7 can check them | the same |

The server is ahead of the board: on 2026-12-29 ours agreed on a key with X25519MLKEM768, a
mix of an elliptic curve and ML-KEM, when offered it. Its certificate is still ECDSA.

## What we would do

1. **Now:** nothing in the code. Change the device key and the Wi-Fi password from time to time,
   and at once if a firmware file gets out.
2. **Before boards go out for years:** have the bootloader require a second signature, ML-DSA or
   LMS, next to ECDSA, so that breaking one is not enough. LMS keys can each sign only a limited
   number of times, and using a one-time part twice breaks them, so the signing computer must
   never lose count. ML-DSA has no such trap. Its signatures are larger: 2,420 bytes for
   ML-DSA-44, against about 70 for ECDSA P-256.
3. **When Mbed TLS has it:** move to TLS 1.3 with X25519MLKEM768. Measure the memory and stack it
   takes first (R-26 in [requirements.md](requirements.md)).
4. **Certificates:** follow the public certificate authorities, and then add their new roots to
   `config/root_certificates.hpp`.

Look again at each SDK upgrade: search it for `MLKEM` in Mbed TLS and `ML-DSA` in MCUboot.
