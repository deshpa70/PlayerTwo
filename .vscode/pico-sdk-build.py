"""Use the Pico SDK's CMake build from PlatformIO on Apple Silicon."""

import os
import platform
import shutil
import subprocess
from hashlib import sha256
from pathlib import Path

from SCons.Script import COMMAND_LINE_TARGETS

Import("env")  # noqa: F821

TARGETS = {
    "proton": ("controller", "player_two_controller"),
    "controller_bench": ("controller", "controller_bench"),
    "controller_test": ("controller", "controller_test"),
    "console": ("console", "player_two_console"),
    "matrix_scan": ("console", "matrix_scan"),
    "matrix_gpio_test": ("console", "matrix_gpio_test"),
    "spi_bench": ("console", "spi_bench"),
}


def build_program(env):
    # Keep PlatformIO's normal firmware.elf, size check, UF2 and upload targets.
    env.PrintConfiguration()
    project_dir = Path(env.subst("$PROJECT_DIR")).resolve()
    pio_env = env.subst("$PIOENV")
    source_dir, name = TARGETS[pio_env]
    # PlatformIO scans the project tree for sources, including generated ones.
    # Keep CMake's intermediate files outside it to avoid triggering auto-clean.
    project_key = sha256(os.fsencode(project_dir)).hexdigest()[:16]
    cache_dir = Path.home() / "Library/Caches/PlayerTwo" / project_key
    build_dir = cache_dir / pio_env
    sdk_dir = env.PioPlatform().get_package_dir("framework-picosdk")

    def build(target, source, env):
        build_env = os.environ.copy()
        build_env.update(env["ENV"])
        build_env["PICO_SDK_PATH"] = sdk_dir
        build_env["PICO_TOOLCHAIN_PATH"] = str(toolchain)
        build_type = "Debug" if "debug" in env["BUILD_TYPE"] else "Release"
        subprocess.run([
            "cmake", "-S", str(project_dir / source_dir), "-B", str(build_dir),
            "-G", "Ninja", f"-DCMAKE_BUILD_TYPE={build_type}",
        ], env=build_env, check=True)
        subprocess.run([
            "cmake", "--build", str(build_dir), "--target", name, "--parallel",
            str(env.GetOption("num_jobs")),
        ], env=build_env, check=True)
        shutil.copyfile(build_dir / f"{name}.elf", target[0].get_abspath())

    # CMake tracks the source dependencies. Run its incremental build each time.
    program = env.Command("$PROGPATH", [], env.VerboseAction(build, f"Building {name} with Pico SDK CMake"))
    env.AlwaysBuild(program)
    env.Replace(PIOMAINPROG=program)
    env.AlwaysBuild(env.Alias("checkprogsize", program, env.CheckUploadSize))
    return program


if platform.system() == "Darwin" and platform.machine() == "arm64":
    toolchain = Path(os.environ.get("PICO_TOOLCHAIN_PATH") or (
        Path.home() / ".local/share/arm-gnu-toolchain-14.2.rel1-darwin-arm64-arm-none-eabi"
    )).expanduser()
    bin_dir = toolchain / "bin"
    if os.access(bin_dir / "arm-none-eabi-gcc", os.X_OK):
        env.PrependENVPath("PATH", [str(bin_dir), str(Path.home() / ".local/bin")])
        if env.subst("$PIOENV") in TARGETS and not {"idedata", "compiledb"}.intersection(COMMAND_LINE_TARGETS):
            # The PlatformIO Proton builder still uses RP2040 boot-stage rules.
            env.AddMethod(build_program, "BuildProgram")
