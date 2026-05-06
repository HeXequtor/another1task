#pragma once

#include <string>

namespace testquest {

struct FieldLimit {
  double min = 0.0;
  double max = 0.0;
};

struct Limits {
  FieldLimit x;
  FieldLimit y;
  FieldLimit v;
  FieldLimit m;
  FieldLimit s;
  FieldLimit a;
  FieldLimit p;
};

// Загружает допустимые диапазоны из limits.json.
// Ожидается JSON с полями X,Y,V,M,S,A,P, у каждого поля должна быть пара min/max.
// Поддерживаются две формы:
//   "X": {"min": 0, "max": 63}
//   "X": [0, 63]
// Для A min/max допускаются вещественные числа.
//
// При ошибке (файл не найден/не распарсился/нет нужных полей) выбрасывает std::runtime_error.
Limits loadLimitsJson(const std::string& path);

} // namespace testquest

