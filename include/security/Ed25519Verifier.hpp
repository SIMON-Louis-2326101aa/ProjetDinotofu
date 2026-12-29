// EN: Ed25519Verifier.hpp provides pure C++23 SHA-256, HMAC-SHA256, SHA-512, Base64URL and Ed25519 signature verification (zero external dependencies).
// FR: Ed25519Verifier.hpp fournit SHA-256, HMAC-SHA256, SHA-512, Base64URL et la vérification de signature Ed25519 en C++23 pur (zéro dépendance externe).

#ifndef INCLUDE_SECURITY_ED25519VERIFIER_HPP
#define INCLUDE_SECURITY_ED25519VERIFIER_HPP

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace SecurityCrypto
{
    std::array<std::uint8_t, 32> sha256(const std::uint8_t* data, std::size_t length);
    std::string sha256Hex(const std::string& data);
    std::string hmacSha256Hex(const std::string& key, const std::string& data);

    std::array<std::uint8_t, 64> sha512(const std::uint8_t* data, std::size_t length);

    bool hexToBytes(const std::string& hex, std::vector<std::uint8_t>& out);
    std::string bytesToHex(const std::uint8_t* data, std::size_t length);

    std::string base64UrlEncode(const std::uint8_t* data, std::size_t length);
    bool base64UrlDecode(const std::string& encoded, std::vector<std::uint8_t>& out);

    // EN: Verifies a 64-byte RFC 8032 Ed25519 signature against a 32-byte public key and message bytes.
    // FR: Vérifie une signature Ed25519 RFC 8032 de 64 octets avec une clé publique de 32 octets et le message.
    bool verifyEd25519(
        const std::array<std::uint8_t, 32>& publicKey,
        const std::uint8_t* message,
        std::size_t messageLength,
        const std::array<std::uint8_t, 64>& signature
    );

    bool verifyEd25519HexKey(
        const std::string& publicKeyHex,
        const std::string& message,
        const std::vector<std::uint8_t>& signatureBytes
    );
}

#endif
