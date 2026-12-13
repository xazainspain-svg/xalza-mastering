#pragma once
// Standard Ed25519 (RFC 8032, SHA-512) signature check on top of Monocypher's
// curve arithmetic (Monocypher's own crypto_eddsa_check uses BLAKE2b instead).
#include <cstdint>
#include <cstddef>

namespace xalza::licensing
{
/** FIPS 180-4 SHA-512. */
class Sha512
{
public:
    Sha512() noexcept;
    void update (const uint8_t* data, size_t len) noexcept;
    void finish (uint8_t out[64]) noexcept;

private:
    void block (const uint8_t* p) noexcept;
    uint64_t h[8];
    uint8_t buf[128];
    size_t used = 0;
    uint64_t total = 0;
};

/** true if sig (64 bytes) is a valid Ed25519 signature of msg by publicKey (32 bytes). */
bool ed25519Verify (const uint8_t sig[64], const uint8_t publicKey[32],
                    const uint8_t* msg, size_t msgLen) noexcept;
} // namespace xalza::licensing
