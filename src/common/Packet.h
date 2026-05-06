#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace testquest {

// Упаковка/распаковка 8-байтового UDP-пакета (4 слова по 2 байта).
//
// Формат 16-битных слов (большой порядок байтов внутри слова выбираем через network byte order):
// 1 word: [15..14]=0, [13..8]=Y (6 бит, знаковое в доп. коде), [7..6]=0, [5..0]=X (6 бит)
// 2 word: [15..14]=0, [13..12]=S (2 бит), [11..10]=0, [9..8]=M (2 бит), [7..0]=V (8 бит)
// 3 word: [15..8]=P (8 бит), [7..0]=A (8 бит со знаком, шаг 0.1)
// 4 word: [15..0]=R (16 бит)
//
// A: храним как signed int8, где encoded = round(a * 10).
// decoded = encoded / 10.0

constexpr double A_SCALE = 0.1;

struct ClientInputs {
  int x = 0;          // 0..63
  int y = 0;          // -32..31 (6-bit signed)
  int v = 0;          // 0..255
  int m = 0;          // 0..3
  int s = 0;          // 0..3
  double a = 0.0;     // -12.8..12.7 (с учетом int8)
  int p = 0;          // 0..255 (в задании 0..130)
  uint16_t r = 0;     // резерв
};

struct DecodedValues {
  int x = 0;
  int y = 0;
  int v = 0;
  int m = 0;
  int s = 0;
  double a = 0.0;
  int p = 0;
  uint16_t r = 0;
};

// Возвращает упакованный пакет на 8 байт, либо std::nullopt если значения нельзя упаковать
// (не помещаются в отведенные биты).
std::optional<std::array<uint8_t, 8>> serializeClientInputs(const ClientInputs& in);

// Десериализация пакета из 8 байт. Формат фиксированный, поэтому ошибки упаковки не ожидаем;
// возвращаем всегда распакованные значения.
DecodedValues deserializePacket(const uint8_t bytes[8]);

} // namespace testquest

