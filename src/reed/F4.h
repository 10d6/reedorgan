// Four floats at once: SSE2, NEON, WebAssembly SIMD, or plain C++.
// Only +, -, *, /, sqrt, max and min: all exactly rounded, so every build gives
// the same samples (no fused multiply-add).
#pragma once
#include <cmath>
#if defined(__wasm_simd128__)
#include <wasm_simd128.h>
#define REED_F4_WASM 1
#elif defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define REED_F4_SSE 1
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#define REED_F4_NEON 1
#endif

namespace reed {

#if REED_F4_WASM
struct F4 { v128_t v; };
inline F4 set1(float a) { return {wasm_f32x4_splat(a)}; }
inline F4 load(const float* p) { return {wasm_v128_load(p)}; }
inline void store(float* p, F4 a) { wasm_v128_store(p, a.v); }
inline F4 operator+(F4 a, F4 b) { return {wasm_f32x4_add(a.v, b.v)}; }
inline F4 operator-(F4 a, F4 b) { return {wasm_f32x4_sub(a.v, b.v)}; }
inline F4 operator*(F4 a, F4 b) { return {wasm_f32x4_mul(a.v, b.v)}; }
inline F4 operator/(F4 a, F4 b) { return {wasm_f32x4_div(a.v, b.v)}; }
inline F4 sqrt(F4 a) { return {wasm_f32x4_sqrt(a.v)}; }
// pmax with its arguments turned round is SSE's max exactly, and one instruction there; wasm's own
// max has rules for NaN and -0 that cost a PC nine.
inline F4 max(F4 a, F4 b) { return {wasm_f32x4_pmax(b.v, a.v)}; }
#elif REED_F4_SSE
struct F4 { __m128 v; };
inline F4 set1(float a) { return {_mm_set1_ps(a)}; }
inline F4 load(const float* p) { return {_mm_loadu_ps(p)}; }
inline void store(float* p, F4 a) { _mm_storeu_ps(p, a.v); }
inline F4 operator+(F4 a, F4 b) { return {_mm_add_ps(a.v, b.v)}; }
inline F4 operator-(F4 a, F4 b) { return {_mm_sub_ps(a.v, b.v)}; }
inline F4 operator*(F4 a, F4 b) { return {_mm_mul_ps(a.v, b.v)}; }
inline F4 operator/(F4 a, F4 b) { return {_mm_div_ps(a.v, b.v)}; }
inline F4 sqrt(F4 a) { return {_mm_sqrt_ps(a.v)}; }
inline F4 max(F4 a, F4 b) { return {_mm_max_ps(a.v, b.v)}; }
#elif REED_F4_NEON
struct F4 { float32x4_t v; };
inline F4 set1(float a) { return {vdupq_n_f32(a)}; }
inline F4 load(const float* p) { return {vld1q_f32(p)}; }
inline void store(float* p, F4 a) { vst1q_f32(p, a.v); }
inline F4 operator+(F4 a, F4 b) { return {vaddq_f32(a.v, b.v)}; }
inline F4 operator-(F4 a, F4 b) { return {vsubq_f32(a.v, b.v)}; }
inline F4 operator*(F4 a, F4 b) { return {vmulq_f32(a.v, b.v)}; }
inline F4 operator/(F4 a, F4 b) { return {vdivq_f32(a.v, b.v)}; }
inline F4 sqrt(F4 a) { return {vsqrtq_f32(a.v)}; }
inline F4 max(F4 a, F4 b) { return {vmaxq_f32(a.v, b.v)}; }
#else
struct F4 { float v[4]; };
inline F4 set1(float a) { return {{a, a, a, a}}; }
inline F4 load(const float* p) { return {{p[0], p[1], p[2], p[3]}}; }
inline void store(float* p, F4 a) { for (int i = 0; i < 4; ++i) p[i] = a.v[i]; }
#define REED_F4_OP(op) inline F4 operator op(F4 a, F4 b) { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] op b.v[i]; return r; }
REED_F4_OP(+) REED_F4_OP(-) REED_F4_OP(*) REED_F4_OP(/)
#undef REED_F4_OP
inline F4 sqrt(F4 a) { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = std::sqrt(a.v[i]); return r; }
inline F4 max(F4 a, F4 b) { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] > b.v[i] ? a.v[i] : b.v[i]; return r; }
#endif

inline F4 abs(F4 a) { return max(a, set1(0) - a); }
inline float sum(F4 a) { float t[4]; store(t, a); return (t[0] + t[1]) + (t[2] + t[3]); }

}  // namespace reed
