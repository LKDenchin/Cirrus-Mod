// Kuwo's query cipher: DES in ECB mode with a fixed key, written out longhand because its
// bit order is the reverse of the usual one. See kw_des.h for why OpenSSL's DES cannot
// stand in here.
#include "kw_des.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace cirrus::thirdparty
{
namespace
{
constexpr char kKey[] = "ylzsxkwm";
// How far each round rotates the key halves.
constexpr int kRotation[16] = {1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1};
// The 28 bits each rotation moves, indexed by the rotation amount.
constexpr uint64_t kRotationMask[3] = {0, 0x100001ULL, 0x300003ULL};

constexpr int kIp[] = {57, 49, 41, 33, 25, 17, 9, 1, 59, 51, 43, 35, 27, 19, 11, 3, 61, 53, 45, 37, 29, 21, 13, 5, 63, 55, 47, 39, 31, 23, 15, 7, 56, 48, 40, 32, 24, 16, 8, 0, 58, 50, 42, 34, 26, 18, 10, 2, 60, 52, 44, 36, 28, 20, 12, 4, 62, 54, 46, 38, 30, 22, 14, 6};
constexpr int kIpInverse[] = {39, 7, 47, 15, 55, 23, 63, 31, 38, 6, 46, 14, 54, 22, 62, 30, 37, 5, 45, 13, 53, 21, 61, 29, 36, 4, 44, 12, 52, 20, 60, 28, 35, 3, 43, 11, 51, 19, 59, 27, 34, 2, 42, 10, 50, 18, 58, 26, 33, 1, 41, 9, 49, 17, 57, 25, 32, 0, 40, 8, 48, 16, 56, 24};
constexpr int kPc1[] = {56, 48, 40, 32, 24, 16, 8, 0, 57, 49, 41, 33, 25, 17, 9, 1, 58, 50, 42, 34, 26, 18, 10, 2, 59, 51, 43, 35, 62, 54, 46, 38, 30, 22, 14, 6, 61, 53, 45, 37, 29, 21, 13, 5, 60, 52, 44, 36, 28, 20, 12, 4, 27, 19, 11, 3};
constexpr int kPc2[] = {13, 16, 10, 23, 0, 4, -1, -1, 2, 27, 14, 5, 20, 9, -1, -1, 22, 18, 11, 3, 25, 7, -1, -1, 15, 6, 26, 19, 12, 1, -1, -1, 40, 51, 30, 36, 46, 54, -1, -1, 29, 39, 50, 44, 32, 47, -1, -1, 43, 48, 38, 55, 33, 52, -1, -1, 45, 41, 49, 35, 28, 31, -1, -1};
constexpr int kExpansion[] = {31, 0, 1, 2, 3, 4, -1, -1, 3, 4, 5, 6, 7, 8, -1, -1, 7, 8, 9, 10, 11, 12, -1, -1, 11, 12, 13, 14, 15, 16, -1, -1, 15, 16, 17, 18, 19, 20, -1, -1, 19, 20, 21, 22, 23, 24, -1, -1, 23, 24, 25, 26, 27, 28, -1, -1, 27, 28, 29, 30, 31, 30, -1, -1};
constexpr int kPermutation[] = {15, 6, 19, 20, 28, 11, 27, 16, 0, 14, 22, 25, 4, 17, 30, 9, 1, 7, 23, 13, 31, 26, 2, 8, 18, 12, 29, 5, 21, 10, 3, 24};
constexpr int kNsBox[8][64] = {
    {14, 4, 3, 15, 2, 13, 5, 3, 13, 14, 6, 9, 11, 2, 0, 5, 4, 1, 10, 12, 15, 6, 9, 10, 1, 8, 12, 7, 8, 11, 7, 0, 0, 15, 10, 5, 14, 4, 9, 10, 7, 8, 12, 3, 13, 1, 3, 6, 15, 12, 6, 11, 2, 9, 5, 0, 4, 2, 11, 14, 1, 7, 8, 13},
    {15, 0, 9, 5, 6, 10, 12, 9, 8, 7, 2, 12, 3, 13, 5, 2, 1, 14, 7, 8, 11, 4, 0, 3, 14, 11, 13, 6, 4, 1, 10, 15, 3, 13, 12, 11, 15, 3, 6, 0, 4, 10, 1, 7, 8, 4, 11, 14, 13, 8, 0, 6, 2, 15, 9, 5, 7, 1, 10, 12, 14, 2, 5, 9},
    {10, 13, 1, 11, 6, 8, 11, 5, 9, 4, 12, 2, 15, 3, 2, 14, 0, 6, 13, 1, 3, 15, 4, 10, 14, 9, 7, 12, 5, 0, 8, 7, 13, 1, 2, 4, 3, 6, 12, 11, 0, 13, 5, 14, 6, 8, 15, 2, 7, 10, 8, 15, 4, 9, 11, 5, 9, 0, 14, 3, 10, 7, 1, 12},
    {7, 10, 1, 15, 0, 12, 11, 5, 14, 9, 8, 3, 9, 7, 4, 8, 13, 6, 2, 1, 6, 11, 12, 2, 3, 0, 5, 14, 10, 13, 15, 4, 13, 3, 4, 9, 6, 10, 1, 12, 11, 0, 2, 5, 0, 13, 14, 2, 8, 15, 7, 4, 15, 1, 10, 7, 5, 6, 12, 11, 3, 8, 9, 14},
    {2, 4, 8, 15, 7, 10, 13, 6, 4, 1, 3, 12, 11, 7, 14, 0, 12, 2, 5, 9, 10, 13, 0, 3, 1, 11, 15, 5, 6, 8, 9, 14, 14, 11, 5, 6, 4, 1, 3, 10, 2, 12, 15, 0, 13, 2, 8, 5, 11, 8, 0, 15, 7, 14, 9, 4, 12, 7, 10, 9, 1, 13, 6, 3},
    {12, 9, 0, 7, 9, 2, 14, 1, 10, 15, 3, 4, 6, 12, 5, 11, 1, 14, 13, 0, 2, 8, 7, 13, 15, 5, 4, 10, 8, 3, 11, 6, 10, 4, 6, 11, 7, 9, 0, 6, 4, 2, 13, 1, 9, 15, 3, 8, 15, 3, 1, 14, 12, 5, 11, 0, 2, 12, 14, 7, 5, 10, 8, 13},
    {4, 1, 3, 10, 15, 12, 5, 0, 2, 11, 9, 6, 8, 7, 6, 9, 11, 4, 12, 15, 0, 3, 10, 5, 14, 13, 7, 8, 13, 14, 1, 2, 13, 6, 14, 9, 4, 1, 2, 14, 11, 13, 5, 0, 1, 10, 8, 3, 0, 11, 3, 5, 9, 4, 15, 2, 7, 8, 12, 15, 10, 7, 6, 12},
    {13, 7, 10, 0, 6, 9, 5, 15, 8, 4, 3, 10, 11, 14, 12, 5, 2, 11, 9, 6, 15, 12, 0, 3, 4, 1, 14, 13, 1, 2, 7, 8, 1, 2, 12, 15, 10, 4, 0, 3, 13, 14, 6, 9, 7, 8, 9, 6, 15, 1, 5, 12, 3, 10, 14, 5, 8, 7, 11, 0, 4, 13, 2, 11},
};

// Moves the bits of `value` to the positions `table` names. A negative entry marks a
// position the table leaves empty (the key schedules are shorter than their output).
uint64_t permute(const int* table, int count, uint64_t value)
{
    uint64_t out = 0;
    for (int i = 0; i < count; ++i) {
        const int from = table[i];
        if (from < 0)
            continue;
        if (value & (1ULL << from))
            out |= (1ULL << i);
    }
    return out;
}

void roundKeys(uint64_t key, uint64_t* out)
{
    uint64_t halves = permute(kPc1, 56, key);
    for (int i = 0; i < 16; ++i) {
        const int rotation = kRotation[i];
        const uint64_t mask = kRotationMask[rotation];
        halves = ((halves & mask) << (28 - rotation)) | ((halves & ~mask) >> rotation);
        out[i] = permute(kPc2, 64, halves);
    }
}

uint64_t encryptBlock(const uint64_t* keys, uint64_t block)
{
    uint64_t half[2];
    const uint64_t permuted = permute(kIp, 64, block);
    half[0] = permuted & 0xffffffffULL;
    half[1] = (permuted & 0xFFFFFFFF00000000ULL) >> 32;

    for (int round = 0; round < 16; ++round) {
        uint64_t substituted = 0;
        uint64_t right = permute(kExpansion, 64, half[1]) ^ keys[round];
        int bytes[8];
        for (int i = 0; i < 8; ++i)
            bytes[i] = int((right >> (i * 8)) & 255);
        for (int box = 7; box >= 0; --box)
            substituted = (substituted << 4) | uint64_t(kNsBox[box][bytes[box]]);
        right = permute(kPermutation, 32, substituted);
        const uint64_t left = half[0];
        half[0] = half[1];
        half[1] = left ^ right;
    }

    std::swap(half[0], half[1]);
    const uint64_t joined =
        ((half[1] << 32) & 0xFFFFFFFF00000000ULL) | (half[0] & 0xffffffffULL);
    return permute(kIpInverse, 64, joined);
}
} // namespace

QByteArray kwEncryptQuery(const QString& query)
{
    const auto plain = query.toUtf8();
    uint64_t key = 0;
    for (int i = 0; i < 8; ++i)
        key |= uint64_t(uint8_t(kKey[i])) << (i * 8);

    uint64_t keys[16] = {0};
    roundKeys(key, keys);

    // Whole blocks first, then whatever is left over as a zero-padded final block.
    const int whole = int(plain.size() / 8);
    std::vector<uint64_t> blocks(whole + 1, 0);
    for (int block = 0; block < whole; ++block)
        for (int i = 0; i < 8; ++i)
            blocks[block] |= uint64_t(uint8_t(plain.at(block * 8 + i))) << (i * 8);
    for (int i = 0; i < int(plain.size() % 8); ++i)
        blocks[whole] |= uint64_t(uint8_t(plain.at(whole * 8 + i))) << (i * 8);

    QByteArray out(int(blocks.size() * 8), '\0');
    for (size_t block = 0; block < blocks.size(); ++block) {
        const uint64_t encrypted = encryptBlock(keys, blocks[block]);
        for (int i = 0; i < 8; ++i)
            out[int(block * 8 + i)] = char((encrypted >> (i * 8)) & 255);
    }
    return out.toBase64();
}
} // namespace cirrus::thirdparty
