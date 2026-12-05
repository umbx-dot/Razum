import os
from pathlib import Path
import subprocess


def assemble_legacy(command, *, check=True, input=None, cwd=None, env=None, capture_output=False, timeout=60):
    flags = [str(argument) for argument in command]
    target = "windows" if os.name == "nt" else "linux"
    for index, flag in enumerate(flags):
        if flag == "--target":
            target = flags[index + 1]
        elif flag.startswith("--target="):
            target = flag.split("=", 1)[1]
    output = Path(flags[flags.index("-o") + 1])
    assembly = output.with_suffix(".asm")
    shared_elf = "--shared" in flags and target == "linux"
    object_code = shared_elf or "--object" in flags
    object_path = output.with_name(output.name + ".legacy.o") if shared_elf else output
    listing = [*flags, "-S"]
    settings = dict(cwd=cwd, env=env, check=check, capture_output=capture_output, timeout=timeout)
    result = subprocess.run(listing, input=input, **settings)
    if result.returncode:
        return result
    environment = os.environ if env is None else env
    format = ("win64" if target == "windows" else "elf64") if object_code else "bin"
    nasm = environment.get("RZ_NASM") or "nasm"
    reproducible = ["--reproducible"] if format == "win64" else []
    result = subprocess.run([nasm, "-f", format, assembly, "-o", object_path, *reproducible], **settings)
    if result.returncode:
        return result
    if shared_elf:
        cc = environment.get("RZ_CC") or "cc"
        result = subprocess.run([cc, "-shared", "-nostdlib", "-Wl,-Bsymbolic", "-Wl,--no-undefined",
                                 "-Xlinker", "-soname", "-Xlinker", output.name, "-o", output, object_path], **settings)
        ((Path.cwd() if cwd is None else Path(cwd)) / object_path).unlink()
    elif not object_code and os.name != "nt":
        image = (Path.cwd() if cwd is None else Path(cwd)) / output
        image.chmod(image.stat().st_mode | 0o111)
    return result
