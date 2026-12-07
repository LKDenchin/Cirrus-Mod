#pragma once
#include <QByteArray>
#include <QString>

namespace cirrus::thirdparty
{
// Kuwo's mobile API takes its query DES-encrypted with a fixed key. The cipher is plain
// DES in ECB mode with zero padding, but its bit order is the reverse of the usual one
// (bit 0 is the least significant bit of a little-endian word), so the tables below are
// the standard DES ones with every index lowered by one and the round function written
// out longhand. OpenSSL's DES cannot be used here: it would produce different bytes for
// the same key and plaintext, and the server rejects those.
//
// The output is verified byte for byte against the reference implementation this was
// ported from.
[[nodiscard]] QByteArray kwEncryptQuery(const QString& query);
} // namespace cirrus::thirdparty
