// EN: Ed25519Verifier.cpp implements pure C++23 SHA-256, HMAC-SHA256, SHA-512, Base64URL and RFC 8032 Ed25519 signature verification.
// FR: Ed25519Verifier.cpp implémente SHA-256, HMAC-SHA256, SHA-512, Base64URL et la vérification de signature Ed25519 RFC 8032 en C++23 pur.

#include "security/Ed25519Verifier.hpp"

#include <algorithm>
#include <cstring>

namespace SecurityCrypto
{
namespace
{
    inline std::uint32_t rotr32(std::uint32_t x, unsigned int n)
    {
        return (x >> n) | (x << (32u - n));
    }

    inline std::uint64_t rotr64(std::uint64_t x, unsigned int n)
    {
        return (x >> n) | (x << (64u - n));
    }

    // -------------------------------------------------------------------------
    // SHA-256 (FIPS 180-4)
    // -------------------------------------------------------------------------
    constexpr std::array<std::uint32_t, 64> K256 = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
    };

    // -------------------------------------------------------------------------
    // SHA-512 (FIPS 180-4 / RFC 6234)
    // -------------------------------------------------------------------------
    constexpr std::array<std::uint64_t, 80> K512 = {
        0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
        0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
        0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
        0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
        0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
        0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
        0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
        0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
        0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
        0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
        0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
        0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
        0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
        0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
        0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
        0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
        0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
        0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
        0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
        0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
    };

    // -------------------------------------------------------------------------
    // Ed25519 field arithmetic GF(2^255 - 19) using 16 signed 16-bit limbs
    // (Public-domain TweetNaCl representation — portable, constant-time, zero deps)
    // -------------------------------------------------------------------------
    using gf = std::array<std::int64_t, 16>;

    constexpr gf GF0 = {0};
    constexpr gf GF1 = {1};
    constexpr gf D_CONST = {
        0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070,
        0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203
    };
    constexpr gf D2_CONST = {
        0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0,
        0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406
    };
    constexpr gf X_BASE = {
        0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c,
        0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169
    };
    constexpr gf Y_BASE = {
        0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
        0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666
    };
    constexpr gf I_CONST = {
        0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43,
        0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83
    };

    void car25519(gf& o)
    {
        for (int i = 0; i < 16; ++i)
        {
            o[i] += (1LL << 16);
            const std::int64_t c = o[i] >> 16;
            o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
            o[i] -= c << 16;
        }
    }

    void sel25519(gf& p, gf& q, int b)
    {
        const std::int64_t c = ~(b - 1);
        for (int i = 0; i < 16; ++i)
        {
            const std::int64_t t = c & (p[i] ^ q[i]);
            p[i] ^= t;
            q[i] ^= t;
        }
    }

    void pack25519(std::uint8_t o[32], const gf& n)
    {
        gf m = {0};
        gf t = n;
        car25519(t);
        car25519(t);
        car25519(t);
        for (int j = 0; j < 2; ++j)
        {
            m[0] = t[0] - 0xffed;
            for (int i = 1; i < 15; ++i)
            {
                m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
                m[i - 1] &= 0xffff;
            }
            m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
            const int b = static_cast<int>((m[15] >> 16) & 1);
            m[14] &= 0xffff;
            sel25519(t, m, 1 - b);
        }
        for (int i = 0; i < 16; ++i)
        {
            o[2 * i] = static_cast<std::uint8_t>(t[i] & 0xff);
            o[2 * i + 1] = static_cast<std::uint8_t>(t[i] >> 8);
        }
    }

    int neq25519(const gf& a, const gf& b)
    {
        std::uint8_t c[32];
        std::uint8_t d[32];
        pack25519(c, a);
        pack25519(d, b);
        std::uint32_t diff = 0;
        for (int i = 0; i < 32; ++i) diff |= static_cast<std::uint32_t>(c[i] ^ d[i]);
        return diff != 0 ? 1 : 0;
    }

    std::uint8_t par25519(const gf& a)
    {
        std::uint8_t d[32];
        pack25519(d, a);
        return d[0] & 1;
    }

    void unpack25519(gf& o, const std::uint8_t n[32])
    {
        for (int i = 0; i < 16; ++i)
        {
            o[i] = static_cast<std::int64_t>(n[2 * i]) + (static_cast<std::int64_t>(n[2 * i + 1]) << 8);
        }
        o[15] &= 0x7fff;
    }

    void A(gf& o, const gf& a, const gf& b)
    {
        for (int i = 0; i < 16; ++i) o[i] = a[i] + b[i];
    }

    void Z(gf& o, const gf& a, const gf& b)
    {
        for (int i = 0; i < 16; ++i) o[i] = a[i] - b[i];
    }

    void M(gf& o, const gf& a, const gf& b)
    {
        std::int64_t t[31] = {0};
        for (int i = 0; i < 16; ++i)
        {
            for (int j = 0; j < 16; ++j)
            {
                t[i + j] += a[i] * b[j];
            }
        }
        for (int i = 0; i < 15; ++i)
        {
            t[i] += 38 * t[i + 16];
        }
        for (int i = 0; i < 16; ++i) o[i] = t[i];
        car25519(o);
        car25519(o);
    }

    void S(gf& o, const gf& a)
    {
        M(o, a, a);
    }

    void inv25519(gf& o, const gf& i)
    {
        gf c = i;
        for (int a = 253; a >= 0; --a)
        {
            S(c, c);
            if (a != 2 && a != 4) M(c, c, i);
        }
        o = c;
    }

    void pow2523(gf& o, const gf& i)
    {
        gf c = i;
        for (int a = 250; a >= 0; --a)
        {
            S(c, c);
            if (a != 1) M(c, c, i);
        }
        o = c;
    }

    void addPoint(gf p[4], gf q[4])
    {
        gf a, b, c, d, t, e, f, g, h;
        Z(a, p[1], p[0]);
        Z(t, q[1], q[0]);
        M(a, a, t);
        A(b, p[0], p[1]);
        A(t, q[0], q[1]);
        M(b, b, t);
        M(c, p[3], q[3]);
        M(c, c, D2_CONST);
        M(d, p[2], q[2]);
        A(d, d, d);
        Z(e, b, a);
        Z(f, d, c);
        A(g, d, c);
        A(h, b, a);
        M(p[0], e, f);
        M(p[1], h, g);
        M(p[2], g, f);
        M(p[3], e, h);
    }

    void cswapPoint(gf p[4], gf q[4], std::uint8_t b)
    {
        for (int i = 0; i < 4; ++i) sel25519(p[i], q[i], b);
    }

    void packPoint(std::uint8_t r[32], gf p[4])
    {
        gf tx, ty, zi;
        inv25519(zi, p[2]);
        M(tx, p[0], zi);
        M(ty, p[1], zi);
        pack25519(r, ty);
        r[31] ^= static_cast<std::uint8_t>(par25519(tx) << 7);
    }

    void scalarmult(gf p[4], gf q[4], const std::uint8_t s[32])
    {
        p[0] = GF0;
        p[1] = GF1;
        p[2] = GF1;
        p[3] = GF0;
        for (int i = 255; i >= 0; --i)
        {
            const std::uint8_t b = static_cast<std::uint8_t>((s[i / 8] >> (i & 7)) & 1);
            cswapPoint(p, q, b);
            addPoint(q, p);
            addPoint(p, p);
            cswapPoint(p, q, b);
        }
    }

    void scalarbase(gf p[4], const std::uint8_t s[32])
    {
        gf q[4];
        q[0] = X_BASE;
        q[1] = Y_BASE;
        q[2] = GF1;
        M(q[3], X_BASE, Y_BASE);
        scalarmult(p, q, s);
    }

    bool unpackNeg(gf r[4], const std::uint8_t p[32])
    {
        gf t, chk, num, den, den2, den4, den6;
        r[2] = GF1;
        unpack25519(r[1], p);
        S(num, r[1]);
        M(den, num, D_CONST);
        Z(num, num, r[2]);
        A(den, r[2], den);

        S(den2, den);
        S(den4, den2);
        M(den6, den4, den2);
        M(t, den6, num);
        M(t, t, den);

        pow2523(t, t);
        M(t, t, num);
        M(t, t, den);
        M(t, t, den);
        M(r[0], t, den);

        S(chk, r[0]);
        M(chk, chk, den);
        if (neq25519(chk, num)) M(r[0], r[0], I_CONST);

        S(chk, r[0]);
        M(chk, chk, den);
        if (neq25519(chk, num)) return false;

        if (par25519(r[0]) == (p[31] >> 7)) Z(r[0], GF0, r[0]);

        M(r[3], r[0], r[1]);
        return true;
    }

    // Group order L = 2^252 + 27742317777372353535851937790883648493 (little-endian)
    constexpr std::array<std::uint8_t, 32> ED25519_L = {
        0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
        0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10
    };

    bool isCanonicalScalarS(const std::uint8_t s[32])
    {
        for (int i = 31; i >= 0; --i)
        {
            if (s[i] < ED25519_L[i]) return true;
            if (s[i] > ED25519_L[i]) return false;
        }
        return false; // s == L is non-canonical
    }

    void reduceModL(std::uint8_t out[32], const std::uint8_t in[64])
    {
        std::int64_t x[64];
        for (int i = 0; i < 64; ++i) x[i] = static_cast<std::int64_t>(in[i]);

        for (int i = 63; i >= 32; --i)
        {
            std::int64_t carry = 0;
            for (int j = i - 32, k = i - 12; j < k; ++j)
            {
                x[j] += carry - 16 * x[i] * static_cast<std::int64_t>(ED25519_L[j - (i - 32)]);
                carry = (x[j] + 128) >> 8;
                x[j] -= carry << 8;
            }
            x[i - 12] += carry;
            x[i] = 0;
        }

        std::int64_t carry = 0;
        for (int j = 0; j < 32; ++j)
        {
            x[j] += carry - (x[31] >> 4) * static_cast<std::int64_t>(ED25519_L[j]);
            carry = x[j] >> 8;
            x[j] &= 255;
        }
        for (int j = 0; j < 32; ++j) x[j] -= carry * static_cast<std::int64_t>(ED25519_L[j]);
        for (int i = 0; i < 32; ++i)
        {
            if (i + 1 < 32) x[i + 1] += x[i] >> 8;
            out[i] = static_cast<std::uint8_t>(x[i] & 255);
        }
    }
}

std::array<std::uint8_t, 32> sha256(const std::uint8_t* data, std::size_t length)
{
    std::array<std::uint32_t, 8> h = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };

    const std::uint64_t bitLen = static_cast<std::uint64_t>(length) * 8ULL;
    const std::size_t paddedLen = ((length + 9 + 63) / 64) * 64;
    std::vector<std::uint8_t> buf(paddedLen, 0);
    if (length > 0 && data != nullptr)
    {
        std::memcpy(buf.data(), data, length);
    }
    buf[length] = 0x80u;
    for (int i = 0; i < 8; ++i)
    {
        buf[paddedLen - 1 - i] = static_cast<std::uint8_t>((bitLen >> (i * 8)) & 0xffu);
    }

    std::uint32_t w[64];
    for (std::size_t chunk = 0; chunk < paddedLen; chunk += 64)
    {
        for (int i = 0; i < 16; ++i)
        {
            w[i] = (static_cast<std::uint32_t>(buf[chunk + i * 4]) << 24)
                 | (static_cast<std::uint32_t>(buf[chunk + i * 4 + 1]) << 16)
                 | (static_cast<std::uint32_t>(buf[chunk + i * 4 + 2]) << 8)
                 | static_cast<std::uint32_t>(buf[chunk + i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i)
        {
            const std::uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        std::uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];

        for (int i = 0; i < 64; ++i)
        {
            const std::uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
            const std::uint32_t ch = (e & f) ^ ((~e) & g);
            const std::uint32_t temp1 = hh + S1 + ch + K256[i] + w[i];
            const std::uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = S0 + maj;

            hh = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }

    std::array<std::uint8_t, 32> out{};
    for (int i = 0; i < 8; ++i)
    {
        out[i * 4] = static_cast<std::uint8_t>((h[i] >> 24) & 0xffu);
        out[i * 4 + 1] = static_cast<std::uint8_t>((h[i] >> 16) & 0xffu);
        out[i * 4 + 2] = static_cast<std::uint8_t>((h[i] >> 8) & 0xffu);
        out[i * 4 + 3] = static_cast<std::uint8_t>(h[i] & 0xffu);
    }
    return out;
}

std::string sha256Hex(const std::string& data)
{
    const auto digest = sha256(reinterpret_cast<const std::uint8_t*>(data.data()), data.size());
    return bytesToHex(digest.data(), digest.size());
}

std::string hmacSha256Hex(const std::string& key, const std::string& data)
{
    std::array<std::uint8_t, 64> keyBlock{};
    if (key.size() > 64)
    {
        const auto hk = sha256(reinterpret_cast<const std::uint8_t*>(key.data()), key.size());
        std::memcpy(keyBlock.data(), hk.data(), 32);
    }
    else if (!key.empty())
    {
        std::memcpy(keyBlock.data(), key.data(), key.size());
    }

    std::vector<std::uint8_t> inner(64 + data.size());
    for (std::size_t i = 0; i < 64; ++i) inner[i] = static_cast<std::uint8_t>(keyBlock[i] ^ 0x36u);
    if (!data.empty()) std::memcpy(inner.data() + 64, data.data(), data.size());
    const auto innerHash = sha256(inner.data(), inner.size());

    std::array<std::uint8_t, 64 + 32> outer{};
    for (std::size_t i = 0; i < 64; ++i) outer[i] = static_cast<std::uint8_t>(keyBlock[i] ^ 0x5cu);
    std::memcpy(outer.data() + 64, innerHash.data(), 32);
    const auto outerHash = sha256(outer.data(), outer.size());
    return bytesToHex(outerHash.data(), outerHash.size());
}

std::array<std::uint8_t, 64> sha512(const std::uint8_t* data, std::size_t length)
{
    std::array<std::uint64_t, 8> h = {
        0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
        0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
    };

    const std::uint64_t bitLenLo = static_cast<std::uint64_t>(length) * 8ULL;
    const std::uint64_t bitLenHi = static_cast<std::uint64_t>(length) >> 61;
    const std::size_t paddedLen = ((length + 17 + 127) / 128) * 128;
    std::vector<std::uint8_t> buf(paddedLen, 0);
    if (length > 0 && data != nullptr)
    {
        std::memcpy(buf.data(), data, length);
    }
    buf[length] = 0x80u;
    for (int i = 0; i < 8; ++i)
    {
        buf[paddedLen - 9 - i] = static_cast<std::uint8_t>((bitLenHi >> (i * 8)) & 0xffu);
        buf[paddedLen - 1 - i] = static_cast<std::uint8_t>((bitLenLo >> (i * 8)) & 0xffu);
    }

    std::uint64_t w[80];
    for (std::size_t chunk = 0; chunk < paddedLen; chunk += 128)
    {
        for (int i = 0; i < 16; ++i)
        {
            w[i] = 0;
            for (int b = 0; b < 8; ++b)
            {
                w[i] = (w[i] << 8) | static_cast<std::uint64_t>(buf[chunk + i * 8 + b]);
            }
        }
        for (int i = 16; i < 80; ++i)
        {
            const std::uint64_t s0 = rotr64(w[i - 15], 1) ^ rotr64(w[i - 15], 8) ^ (w[i - 15] >> 7);
            const std::uint64_t s1 = rotr64(w[i - 2], 19) ^ rotr64(w[i - 2], 61) ^ (w[i - 2] >> 6);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        std::uint64_t a = h[0], b = h[1], c = h[2], d = h[3];
        std::uint64_t e = h[4], f = h[5], g = h[6], hh = h[7];

        for (int i = 0; i < 80; ++i)
        {
            const std::uint64_t S1 = rotr64(e, 14) ^ rotr64(e, 18) ^ rotr64(e, 41);
            const std::uint64_t ch = (e & f) ^ ((~e) & g);
            const std::uint64_t temp1 = hh + S1 + ch + K512[i] + w[i];
            const std::uint64_t S0 = rotr64(a, 28) ^ rotr64(a, 34) ^ rotr64(a, 39);
            const std::uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint64_t temp2 = S0 + maj;

            hh = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }

    std::array<std::uint8_t, 64> out{};
    for (int i = 0; i < 8; ++i)
    {
        for (int b = 0; b < 8; ++b)
        {
            out[i * 8 + b] = static_cast<std::uint8_t>((h[i] >> ((7 - b) * 8)) & 0xffu);
        }
    }
    return out;
}

std::string bytesToHex(const std::uint8_t* data, std::size_t length)
{
    static constexpr char HEX[] = "0123456789abcdef";
    std::string out;
    out.reserve(length * 2);
    for (std::size_t i = 0; i < length; ++i)
    {
        out.push_back(HEX[(data[i] >> 4) & 0x0f]);
        out.push_back(HEX[data[i] & 0x0f]);
    }
    return out;
}

bool hexToBytes(const std::string& hex, std::vector<std::uint8_t>& out)
{
    out.clear();
    if (hex.size() % 2 != 0) return false;
    out.reserve(hex.size() / 2);
    auto nibble = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return 10 + (ch - 'a');
        if (ch >= 'A' && ch <= 'F') return 10 + (ch - 'A');
        return -1;
    };
    for (std::size_t i = 0; i < hex.size(); i += 2)
    {
        const int hi = nibble(hex[i]);
        const int lo = nibble(hex[i + 1]);
        if (hi < 0 || lo < 0)
        {
            out.clear();
            return false;
        }
        out.push_back(static_cast<std::uint8_t>((hi << 4) | lo));
    }
    return true;
}

std::string base64UrlEncode(const std::uint8_t* data, std::size_t length)
{
    static constexpr char TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    out.reserve(((length + 2) / 3) * 4);
    std::size_t i = 0;
    while (i + 3 <= length)
    {
        const std::uint32_t v = (static_cast<std::uint32_t>(data[i]) << 16)
                              | (static_cast<std::uint32_t>(data[i + 1]) << 8)
                              | static_cast<std::uint32_t>(data[i + 2]);
        out.push_back(TABLE[(v >> 18) & 0x3f]);
        out.push_back(TABLE[(v >> 12) & 0x3f]);
        out.push_back(TABLE[(v >> 6) & 0x3f]);
        out.push_back(TABLE[v & 0x3f]);
        i += 3;
    }
    if (i < length)
    {
        std::uint32_t v = static_cast<std::uint32_t>(data[i]) << 16;
        if (i + 1 < length) v |= static_cast<std::uint32_t>(data[i + 1]) << 8;
        out.push_back(TABLE[(v >> 18) & 0x3f]);
        out.push_back(TABLE[(v >> 12) & 0x3f]);
        if (i + 1 < length) out.push_back(TABLE[(v >> 6) & 0x3f]);
    }
    return out;
}

bool base64UrlDecode(const std::string& encoded, std::vector<std::uint8_t>& out)
{
    out.clear();
    auto val = [](char ch) -> int {
        if (ch >= 'A' && ch <= 'Z') return ch - 'A';
        if (ch >= 'a' && ch <= 'z') return 26 + (ch - 'a');
        if (ch >= '0' && ch <= '9') return 52 + (ch - '0');
        if (ch == '-' || ch == '+') return 62;
        if (ch == '_' || ch == '/') return 63;
        return -1;
    };

    std::uint32_t acc = 0;
    int bits = 0;
    for (char ch : encoded)
    {
        if (ch == '=' || ch == ' ' || ch == '\r' || ch == '\n' || ch == '\t') continue;
        const int v = val(ch);
        if (v < 0)
        {
            out.clear();
            return false;
        }
        acc = (acc << 6) | static_cast<std::uint32_t>(v);
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            out.push_back(static_cast<std::uint8_t>((acc >> bits) & 0xffu));
        }
    }
    return true;
}

bool verifyEd25519(
    const std::array<std::uint8_t, 32>& publicKey,
    const std::uint8_t* message,
    std::size_t messageLength,
    const std::array<std::uint8_t, 64>& signature
)
{
    if (!isCanonicalScalarS(signature.data() + 32))
    {
        return false;
    }

    gf p[4];
    if (!unpackNeg(p, publicKey.data()))
    {
        return false;
    }

    std::vector<std::uint8_t> hashInput;
    hashInput.reserve(64 + messageLength);
    hashInput.insert(hashInput.end(), signature.begin(), signature.begin() + 32);
    hashInput.insert(hashInput.end(), publicKey.begin(), publicKey.end());
    if (messageLength > 0 && message != nullptr)
    {
        hashInput.insert(hashInput.end(), message, message + messageLength);
    }

    const std::array<std::uint8_t, 64> hram = sha512(hashInput.data(), hashInput.size());
    std::uint8_t hReduced[32];
    reduceModL(hReduced, hram.data());

    gf q[4];
    scalarmult(q, p, hReduced);

    gf sB[4];
    scalarbase(sB, signature.data() + 32);
    addPoint(q, sB);

    std::uint8_t checkR[32];
    packPoint(checkR, q);

    std::uint32_t diff = 0;
    for (int i = 0; i < 32; ++i)
    {
        diff |= static_cast<std::uint32_t>(checkR[i] ^ signature[i]);
    }
    return diff == 0;
}

bool verifyEd25519HexKey(
    const std::string& publicKeyHex,
    const std::string& message,
    const std::vector<std::uint8_t>& signatureBytes
)
{
    if (signatureBytes.size() != 64) return false;
    std::vector<std::uint8_t> pkVec;
    if (!hexToBytes(publicKeyHex, pkVec) || pkVec.size() != 32) return false;

    std::array<std::uint8_t, 32> pk{};
    std::array<std::uint8_t, 64> sig{};
    std::memcpy(pk.data(), pkVec.data(), 32);
    std::memcpy(sig.data(), signatureBytes.data(), 64);

    return verifyEd25519(
        pk,
        reinterpret_cast<const std::uint8_t*>(message.data()),
        message.size(),
        sig
    );
}
}
