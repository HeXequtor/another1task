#include "Packet.h"

#include <cmath>
#include <limits>

namespace testquest {

namespace {
// Знаковое 6-битное значение в доп. коде.
int decodeSigned6(uint16_t bits6) {
  bits6 &= 0x3Fu;
  // Проверяем sign bit: 0x20
  if (bits6 & 0x20u) {
    return static_cast<int>(bits6) - 0x40; // 64
  }
  return static_cast<int>(bits6);
}

int8_t packSigned8(double a) {
  // округляем в целое с шагом 0.1
  long long scaled = llround(a * 10.0);
  if (scaled < std::numeric_limits<int8_t>::min() || scaled > std::numeric_limits<int8_t>::max()) {
    return 0;
  }
  return static_cast<int8_t>(scaled);
}
} // namespace

std::optional<std::array<uint8_t, 8>> serializeClientInputs(const ClientInputs& in) {
  // Проверки на помещаемость в отведенные биты.
  if (in.x < 0 || in.x > 63) return std::nullopt;
  if (in.y < -32 || in.y > 31) return std::nullopt;
  if (in.v < 0 || in.v > 255) return std::nullopt;
  if (in.m < 0 || in.m > 3) return std::nullopt;
  if (in.s < 0 || in.s > 3) return std::nullopt;
  if (in.p < 0 || in.p > 255) return std::nullopt;

  long long scaled = llround(in.a * 10.0);
  if (scaled < std::numeric_limits<int8_t>::min() || scaled > std::numeric_limits<int8_t>::max()) return std::nullopt;
  const int8_t a_enc = static_cast<int8_t>(scaled);

  // Y: 6-bit signed, pack в доп. коде (mask).
  const uint16_t y_bits = static_cast<uint16_t>(in.y) & 0x3Fu;
  const uint16_t x_bits = static_cast<uint16_t>(in.x) & 0x3Fu;

  const uint16_t s_bits = static_cast<uint16_t>(in.s) & 0x3u;
  const uint16_t m_bits = static_cast<uint16_t>(in.m) & 0x3u;

  const uint16_t v_bits = static_cast<uint16_t>(in.v) & 0xFFu;
  const uint16_t p_bits = static_cast<uint16_t>(in.p) & 0xFFu;
  const uint16_t a_bits = static_cast<uint16_t>(static_cast<uint8_t>(a_enc));

  // word1: [13..8]=Y (6 бит), [5..0]=X (6 бит)
  const uint16_t word1 = static_cast<uint16_t>((y_bits << 8) | x_bits);
  const uint16_t word2 = static_cast<uint16_t>((s_bits << 12) | (m_bits << 8) | v_bits);
  const uint16_t word3 = static_cast<uint16_t>((p_bits << 8) | a_bits);
  const uint16_t word4 = in.r;

  // Формируем 8 байт: big-endian по каждому 16-битному слову.
  std::array<uint8_t, 8> out{};
  out[0] = static_cast<uint8_t>((word1 >> 8) & 0xFFu);
  out[1] = static_cast<uint8_t>(word1 & 0xFFu);
  out[2] = static_cast<uint8_t>((word2 >> 8) & 0xFFu);
  out[3] = static_cast<uint8_t>(word2 & 0xFFu);
  out[4] = static_cast<uint8_t>((word3 >> 8) & 0xFFu);
  out[5] = static_cast<uint8_t>(word3 & 0xFFu);
  out[6] = static_cast<uint8_t>((word4 >> 8) & 0xFFu);
  out[7] = static_cast<uint8_t>(word4 & 0xFFu);
  return out;
}

DecodedValues deserializePacket(const uint8_t bytes[8]) {
  const uint16_t word1 = static_cast<uint16_t>(bytes[0] << 8 | bytes[1]);
  const uint16_t word2 = static_cast<uint16_t>(bytes[2] << 8 | bytes[3]);
  const uint16_t word3 = static_cast<uint16_t>(bytes[4] << 8 | bytes[5]);
  const uint16_t word4 = static_cast<uint16_t>(bytes[6] << 8 | bytes[7]);

  // word1: [13..8]=Y (6 бит), [5..0]=X (6 бит)
  const uint16_t y_bits = (word1 >> 8) & 0x3Fu;
  const uint16_t x_bits = word1 & 0x3Fu;

  // word2: s bits13..12 => bits12..13, m bits9..8, v bits7..0
  const uint16_t s_bits = (word2 >> 12) & 0x3u;
  const uint16_t m_bits = (word2 >> 8) & 0x3u;
  const uint16_t v_bits = word2 & 0xFFu;

  // word3: p bits15..8, a bits7..0
  const uint16_t p_bits = (word3 >> 8) & 0xFFu;
  const uint8_t a_u = static_cast<uint8_t>(word3 & 0xFFu);
  const int8_t a_enc = static_cast<int8_t>(a_u);

  DecodedValues out{};
  out.y = decodeSigned6(y_bits);
  out.x = static_cast<int>(x_bits);
  out.s = static_cast<int>(s_bits);
  out.m = static_cast<int>(m_bits);
  out.v = static_cast<int>(v_bits);
  out.p = static_cast<int>(p_bits);
  out.a = static_cast<double>(a_enc) / 10.0;
  out.r = word4;
  return out;
}

} // namespace testquest

