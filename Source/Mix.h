#pragma once
#include <cmath>
namespace mix {
// x: 0 = solo Deck A, 1 = solo Deck B. Curva de potencia constante.
inline float gainA(float x) { return std::cos(x * 1.57079632679f); }
inline float gainB(float x) { return std::sin(x * 1.57079632679f); }
// Velocidad para que una pista de `bpm` suene a `target` BPM.
inline double syncRatio(double bpm, double target) { return bpm > 0 ? target / bpm : 1.0; }
}
