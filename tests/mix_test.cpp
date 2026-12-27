#include "../Source/Mix.h"
#include <cstdio>
#include <cstdlib>
static void check(bool ok, const char* m) { if (!ok) { std::puts(m); std::exit(1); } }
int main() {
    check(mix::gainA(0) > 0.999f && mix::gainB(0) < 0.001f, "extremo A");
    check(mix::gainB(1) > 0.999f && std::abs(mix::gainA(1)) < 0.001f, "extremo B");
    float a = mix::gainA(0.5f), b = mix::gainB(0.5f);
    check(std::abs(a * a + b * b - 1) < 0.001f, "potencia constante");
    check(std::abs(mix::syncRatio(120, 128) - 128.0 / 120) < 1e-9, "sync");
    std::puts("OK");
}
