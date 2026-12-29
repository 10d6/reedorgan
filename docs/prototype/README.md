# Free-reed prototype

Feasibility code behind the reed organ development plan. Not production code.

- `reed.h`: the lumped free reed of instrument-research (`free_reed_modal.py`, shape=rigid). `ref()` is RK4; `fast()` is the closed-form solver. `lam` is the proposed plate-length term.
- Build each program with `g++ -O3 -march=native -std=c++20 <file> -o run && ./run`.
- `5_aliasing` writes `al_*.bin` to the current folder; then `python3 5_aliasing_analyse.py <folder>` (needs numpy).
- `6_simd_benchmark_wasm.cpp` builds with `clang++-18 --target=wasm32 -msimd128 -O2 -std=c++20 -nostdlib -fno-exceptions -Wl,--no-entry -Wl,--allow-undefined` and imports `cosf`, `sinf` and `expf` from JavaScript.
