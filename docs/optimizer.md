# Optimization

Use `-O` to optimize for the selected target. Use `-march=znver3` for binaries that will run on Zen 3 or a compatible CPU.

```sh
rzc program.rz -O
rzc program.rz -march=znver3
```

The target is explicit. Building on a newer CPU does not change the default output.

## What changes

- **Locals and calls.** Eligible variables stay in registers. Short functions can be inlined and some tail calls reuse the current stack frame.
- **Loops.** The compiler can reuse invariant work, prove array indices in range, and process multiple elements together when the inputs allow it.
- **CPU instructions.** Portable vector loops use SSE2. Zen 3 can use AVX2, BMI2 shifts, and three-operand floating-point instructions.

ARM64 and x86-64 share the counted-loop range proof. The compiler keeps runtime bounds checks where it cannot prove the access is safe. Floating-point operations keep their separate rounding. Code that takes addresses, uses inline assembly, or calls external functions can limit which operations move.

## Benchmarks

[Published measurements](benchmarks.md) show compiler, project build, and library timings. To reproduce the CPU comparison from the development checkout, pass the path to your built compiler.

```sh
python3 benchmarks/run.py --rzc ../razum/build/rzc --compare c --compare cpp --compare rust --cpu znver3 -- -march=znver3
```
