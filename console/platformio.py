# Select console sources and generate the matrix PIO header with the lab tool.
from pathlib import Path
import platform
import subprocess

Import("env")
source = Path(env.subst("$PROJECT_DIR")) / "console"
env.Replace(PROJECT_SRC_DIR=str(source))
assembler_name = {
    "Darwin": "macos-pioasm",
    "Windows": "pioasm.exe",
    "Linux": "pioasm.appimage",
}[platform.system()]
assembler = Path(env.subst("$PROJECT_PACKAGES_DIR")) / "tool-pioasm-norandomtechie" / assembler_name
header = source / "hub75.pio.h"
program = source / "hub75.pio"
if not header.exists() or program.stat().st_mtime > header.stat().st_mtime:
    subprocess.run([str(assembler), "-o", "c-sdk", str(program), str(header)], check=True)
