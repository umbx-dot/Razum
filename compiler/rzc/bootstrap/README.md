# Encoder bootstrap

The checked-in objects are the Razum encoder compiled from the `compiler/rasm` source tree `3400954ab7b9174d5211ea455cd5da3256d19c71`. The bridge exports the same ABI on Linux and Windows. Each file and the common generated header is pinned in `SHA256SUMS`.

A fresh source build links the matching object with the C compiler sources to make a local seed. The seed then rebuilds the encoder from the current Razum sources. The final compiler links the rebuilt object. The source build keeps NASM disabled during encoder-object generation.

To refresh the snapshot, start with a verified encoder-enabled `rzc` and recreate both formats on x86-64. From the repository root on Linux:

```sh
mkdir -p build/encoder-refresh/linux build/encoder-refresh/windows
RZ_NASM=/missing rzc compiler/rasm/bridge/native.rz -I compiler/rasm \
    --target linux -O --object -o build/encoder-refresh/linux/internal_encoder.o
RZ_NASM=/missing rzc compiler/rasm/bridge/native.rz -I compiler/rasm \
    --target windows -O --object -o build/encoder-refresh/windows/internal_encoder.obj
cmp build/encoder-refresh/linux/internal_encoder.h build/encoder-refresh/windows/internal_encoder.h
```

Verify that each object builds a compiler for its destination platform and that the resulting compilers reproduce the objects byte for byte. Copy both objects and the common header into this directory, regenerate `SHA256SUMS`, and update the recorded source tree hash.

The Linux ARM64 and RISC-V64 snapshots live in their own directories. The RISC-V64 object comes from the Rasm source tree `02f401fabd5f271ceec91189c7afb69872d25fb4`. Refresh it with the same Linux command using `--target linux-riscv64`, then build on a RISC-V Linux system and compare the rebuilt object and header with the snapshot.
