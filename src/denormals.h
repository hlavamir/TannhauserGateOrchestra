// Tiny numbers in the ringing tails would otherwise cost a lot of processor time, on Intel and AMD most of all.
// Hold one of these while the engine works.
#pragma once
#include <cstdint>
#if defined(__SSE__) || defined(_M_X64)
#include <immintrin.h>
#endif

namespace fo {
struct FlushDenormals {
#if defined(__aarch64__)
    uint64_t old; FlushDenormals() { __asm__ volatile("mrs %0, fpcr" : "=r"(old)); uint64_t n = old | (1ull << 24); __asm__ volatile("msr fpcr, %0" : : "r"(n)); } ~FlushDenormals() { __asm__ volatile("msr fpcr, %0" : : "r"(old)); }
#elif defined(__SSE__) || defined(_M_X64)
    unsigned old; FlushDenormals() : old(_mm_getcsr()) { _mm_setcsr(old | 0x8040); } ~FlushDenormals() { _mm_setcsr(old); }
#endif
};
}  // namespace fo
