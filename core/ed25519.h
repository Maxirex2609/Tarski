#ifndef TARSKI_CORE_ED25519_H
#define TARSKI_CORE_ED25519_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TARSKI_ED25519_SEED_SIZE 32u
#define TARSKI_ED25519_PK_SIZE   32u
#define TARSKI_ED25519_SIG_SIZE  64u

/* Derives the 32-byte Ed25519 public key from a 32-byte private seed (RFC 8032). */
void tarski_ed25519_public_key(
    uint8_t out_pk[TARSKI_ED25519_PK_SIZE],
    const uint8_t seed[TARSKI_ED25519_SEED_SIZE]
);

/* Signs `msg[0..msg_len)` using (seed, pk) and writes a 64-byte signature (RFC 8032). */
void tarski_ed25519_sign(
    uint8_t out_sig[TARSKI_ED25519_SIG_SIZE],
    const uint8_t *msg,
    size_t msg_len,
    const uint8_t seed[TARSKI_ED25519_SEED_SIZE],
    const uint8_t pk[TARSKI_ED25519_PK_SIZE]
);

/* Verifies a 64-byte Ed25519 signature against `pk` and `msg[0..msg_len)`. */
bool tarski_ed25519_verify(
    const uint8_t sig[TARSKI_ED25519_SIG_SIZE],
    const uint8_t *msg,
    size_t msg_len,
    const uint8_t pk[TARSKI_ED25519_PK_SIZE]
);

/* Hex encode/decode helpers for keys and signatures. */
void tarski_hex_encode(const uint8_t *in, size_t len, char *out_hex);
bool tarski_hex_decode(const char *hex, uint8_t *out, size_t out_len);

#endif /* TARSKI_CORE_ED25519_H */