import os
import re
import subprocess
import sys
import tempfile

TEST_SOURCE = """import (
    "stdio"
    "crypt"
)

func main() {
    var a [32]byte
    var b [32]byte
    for i := 0; i < 32; i++ {
        a[i] = byte(i + 1)
        b[i] = byte(i + 1)
    }
    if compare_digest_mask(&a[0], 32, &b[0], 32) != byte(1) { panic("ct eq 1") }
    b[31] ^= byte(1)
    if compare_digest_mask(&a[0], 32, &b[0], 32) != byte(0) { panic("ct eq 0") }

    var ek [1184]byte
    var dk [2400]byte
    var ct [1088]byte
    var ss1 [32]byte
    var ss2 [32]byte
    var ss3 [32]byte
    if !ml_kem_768_keygen(&ek[0], &dk[0]) { panic("mlkem kg") }
    if !ml_kem_768_encaps(&ct[0], &ss1[0], &ek[0]) { panic("mlkem enc") }
    if !ml_kem_768_decaps(&ss2[0], &ct[0], &dk[0]) { panic("mlkem dec") }
    if compare_digest_mask(&ss1[0], 32, &ss2[0], 32) != byte(1) { panic("mlkem ss mismatch") }
    ct[0] ^= byte(1)
    if !ml_kem_768_decaps(&ss3[0], &ct[0], &dk[0]) { panic("mlkem implicit rej") }
    if compare_digest_mask(&ss1[0], 32, &ss3[0], 32) != byte(0) { panic("mlkem rej leaked") }

    var sk1 [32]byte
    var sk2 [32]byte
    var pk1 [32]byte
    var pk2 [32]byte
    var sh1 [32]byte
    var sh2 [32]byte
    for i := 0; i < 32; i++ {
        sk1[i] = byte(i * 3 + 7)
        sk2[i] = byte(i * 5 + 11)
    }
    x25519_public(&pk1[0], &sk1[0])
    x25519_public(&pk2[0], &sk2[0])
    x25519(&sh1[0], &sk1[0], &pk2[0])
    x25519(&sh2[0], &sk2[0], &pk1[0])
    if compare_digest_mask(&sh1[0], 32, &sh2[0], 32) != byte(1) { panic("x25519 mismatch") }

    var ed_pub [32]byte
    var ed_sig [64]byte
    var msg [32]byte
    for i := 0; i < 32; i++ { msg[i] = byte(65 + i) }
    ed25519_public_from_seed(&ed_pub[0], &sk1[0])
    ed25519_sign(&ed_sig[0], &msg[0], 32, &sk1[0])
    if !ed25519_verify(ed_pub, ed_sig, &msg[0], 32) { panic("ed25519 verify") }

    var p256_pub [65]byte
    var p256_sig [80]byte
    if !p256_public(&p256_pub[0], &sk1[0]) { panic("p256 pub") }
    sig_len := ecdsa_p256_sign(p256_sig, &sk1[0], &msg[0])
    if sig_len <= 0 { panic("p256 sign") }

    var gval [2]u64
    var gkey [2]u64
    gval[0] = u64(0x0123456789abcdef)
    gval[1] = u64(0xfedcba9876543210)
    gkey[0] = u64(0x66e94bd4ef8a2c3b)
    gkey[1] = u64(0x884cfa59ca342b2e)
    gcm_multiply(gval, gkey, false)
    if gval[0] == u64(0) && gval[1] == u64(0) { panic("gcm zero") }

    print("CT_CRYPTO_OK")
}
"""

BRANCHLESS_FUNCS = {
    "mlkem_cond_sub_q": 0,
    "mlkem_mod_pos": 0,
    "mlkem_cselect": 0,
    "field_select": 0,
    "ed25519_limbs_select": 0,
    "ed25519_point_multiply": 0,
    "x25519": 0,
    "number_subtract": 0,
    "number_compare": 0,
    "number_is_zero_mask": 0,
    "modular_add": 0,
    "modular_subtract": 0,
    "modular_multiply": 0,
    "modular_power": 0,
    "p256_point_select": 0,
    "p256_double": 0,
    "p256_add": 0,
    "p256_multiply": 0,
    "compare_digest_mask": 1,
    "gcm_multiply": 1,
}


def extract_function(asm_text, name):
    pattern = re.compile(rf"^\$?{re.escape(name)}:\n(.*?)(?=^\$?[A-Za-z_@][A-Za-z0-9_@]*:|\Z)", re.M | re.S)
    match = pattern.search(asm_text)
    return match.group(1) if match else None


def audit_function(name, body, allowed_public_ifs):
    errors = []
    if_jumps = []
    for raw in body.splitlines():
        line = raw.strip()
        if not line or line.startswith(";") or line.endswith(":"):
            continue
        parts = line.split()
        op = parts[0]
        if op in ("div", "idiv"):
            errors.append(f"{name}: forbidden variable-latency division '{line}'")
        elif op.startswith("j") and op != "jmp":
            target = parts[1] if len(parts) > 1 else ""
            if target.startswith((".@for", ".@endfor", ".@while", ".@endwhile", ".@step", ".@bounds_failure", ".@copy", ".@vector", ".@scalar")):
                continue
            if_jumps.append(line)
    if len(if_jumps) > allowed_public_ifs:
        errors.append(f"{name}: {len(if_jumps)} non-loop conditional branches (max {allowed_public_ifs}): {if_jumps}")
    return errors


def main():
    rzc = sys.argv[1] if len(sys.argv) > 1 else "build/rzc"
    with tempfile.TemporaryDirectory() as tmp:
        src = os.path.join(tmp, "ct_audit.rz")
        asm = os.path.join(tmp, "ct_audit.asm")
        exe = os.path.join(tmp, "ct_audit")
        with open(src, "w", encoding="utf-8") as f:
            f.write(TEST_SOURCE)
        subprocess.run([rzc, src, "-O", "-S", "-o", asm], check=True)
        subprocess.run([rzc, src, "-O", "-o", exe], check=True)
        run = subprocess.run([exe], check=True, capture_output=True, text=True)
        if "CT_CRYPTO_OK" not in run.stdout:
            print(f"FAIL: runtime check output={run.stdout!r}", file=sys.stderr)
            sys.exit(1)
        with open(asm, "r", encoding="utf-8") as f:
            asm_text = f.read()
        failures = []
        checked = 0
        for name, max_ifs in BRANCHLESS_FUNCS.items():
            body = extract_function(asm_text, name)
            if body is None:
                continue
            checked += 1
            failures.extend(audit_function(name, body, max_ifs))
        if checked < 14:
            failures.append(f"only checked {checked} constant-time functions; expected >= 14")
        decaps = extract_function(asm_text, "ml_kem_768_decaps")
        if decaps is None:
            failures.append("ml_kem_768_decaps missing from assembly")
        else:
            checked += 1
            decaps_lines = [l.strip() for l in decaps.splitlines()]
            enc_idx = next((i for i, l in enumerate(decaps_lines) if "call $mlkem_pke_encrypt" in l), -1)
            zero_idx = next((i for i, l in enumerate(decaps_lines) if i > enc_idx and ("zero_bytes(" in l or "call $zero_bytes" in l)), -1)
            if enc_idx < 0 or zero_idx < 0 or zero_idx <= enc_idx:
                failures.append("ml_kem_768_decaps missing mlkem_pke_encrypt -> zero_bytes FO rejection region")
            else:
                fo_body = "\n".join(decaps_lines[enc_idx:zero_idx])
                failures.extend(audit_function("ml_kem_768_decaps[FO]", fo_body, 0))
            zero_stores = sum(1 for l in decaps_lines[zero_idx:] if "mov byte [" in l and ", 0" in l)
            zero_calls = sum(1 for l in decaps_lines[zero_idx:] if "call $zero_bytes" in l)
            if zero_stores + zero_calls < 5:
                failures.append("ml_kem_768_decaps secret zero_bytes wiping was eliminated or missing")
        if failures:
            for err in failures:
                print("CT AUDIT FAIL:", err, file=sys.stderr)
            sys.exit(1)
        print(f"CT AUDIT PASS: {checked} constant-time primitives verified under -O (0 secret branches, 0 div/idiv, runtime tests OK)")


if __name__ == "__main__":
    main()
