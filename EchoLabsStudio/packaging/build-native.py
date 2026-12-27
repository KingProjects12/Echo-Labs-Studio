#!/usr/bin/env python3
"""Build the native Windows x64 editor and Vulkan worker from this source tree.

Standard library only. Never installs tools or downloads runtime dependencies.
A reproducible, previously verified local runtime is the input, not a prior EXE.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from datetime import datetime
import hashlib
import locale
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import struct
import subprocess
import sys
import tempfile


SOURCE = Path(__file__).resolve().parents[1]
APP_EXES = ("Echo Labs Studio.exe", "EchoSpeech.exe")
MEDIA = ("tools/ffmpeg.exe", "tools/ffprobe.exe")
MODELS = ("models/ggml-large-v3-turbo-q5_0.bin", "models/ggml-silero-v5.1.2.bin")
QT_VERSION = "6.8.3"
MINGW_VERSION = "13.1.0"
REQUIRED_QT_COMPONENTS = ("Core", "Gui", "Network", "Multimedia", "Qml", "Quick", "QuickControls2", "Svg")


class BuildError(RuntimeError):
    def __init__(self, message, returncode=1):
        super().__init__(message)
        self.returncode = returncode


def sha256(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def checked_relative(name):
    """Runtime manifests are a relative POSIX-style inventory, even on Windows."""
    relative = PurePosixPath(name)
    if (not name or name.startswith("/") or "\\" in name or ":" in name
            or any(part in ("", ".", "..") or part[-1] in ". "
                   or any(ord(char) < 32 or char in '<>"|?*' for char in part)
                   for part in name.split("/"))
            or relative.is_absolute()):
        raise BuildError(f"Unsafe runtime manifest path: {name!r}")
    for part in name.split("/"):
        if part.split(".")[0].upper() in (
                "CON", "PRN", "AUX", "NUL",
                *(f"COM{i}" for i in range(1, 10)), *(f"LPT{i}" for i in range(1, 10))):
            raise BuildError(f"Reserved Windows runtime path: {name!r}")
    return name


def inside(path, parent):
    try:
        path.relative_to(parent)
        return True
    except ValueError:
        return False


def check_output_dir(path, repo, runtime):
    result = Path(path).expanduser().resolve()
    for protected in (Path(repo).resolve(), Path(runtime).resolve()):
        if inside(result, protected) or inside(protected, result):
            raise BuildError(f"Choose an output outside the source and reference folders: {result}")
    return result


def require_x64_pe(path):
    try:
        with Path(path).open("rb") as stream:
            dos = stream.read(64)
            if len(dos) < 64 or dos[:2] != b"MZ":
                raise ValueError("missing DOS header")
            offset, = struct.unpack_from("<I", dos, 0x3c)
            if offset < 64 or offset > 1024 * 1024:
                raise ValueError("invalid NT header offset")
            stream.seek(offset)
            header = stream.read(26)
            if (len(header) < 26 or header[:4] != b"PE\0\0"
                    or struct.unpack_from("<H", header, 4)[0] != 0x8664
                    or struct.unpack_from("<H", header, 24)[0] != 0x20b):
                raise ValueError("not a Windows x64 PE executable")
    except (OSError, ValueError, struct.error) as error:
        raise BuildError(f"Invalid fresh executable {path}: {error}") from error


@dataclass(frozen=True)
class RuntimeInventory:
    runtime: Path
    files: tuple[str, ...]
    hashes: dict[str, str]

    @classmethod
    def load(cls, packaging, runtime):
        packaging = Path(packaging)
        runtime = Path(runtime).resolve()
        hashes = {}
        hashed_names = set()
        names = set()
        files = []
        try:
            for line in (packaging / "accepted-runtime.sha256").read_text(
                    encoding="utf-8-sig").splitlines():
                if not line:
                    continue
                match = re.fullmatch(r"([0-9a-fA-F]{64})  (.+)", line)
                if not match:
                    raise BuildError(f"Invalid SHA-256 manifest line: {line!r}")
                digest, name = match.groups()
                checked_relative(name)
                if name.casefold() in hashed_names:
                    raise BuildError(f"Duplicate SHA-256 manifest path: {name}")
                hashed_names.add(name.casefold())
                hashes[name] = digest.lower()
            for name in (packaging / "runtime.txt").read_text(
                    encoding="utf-8-sig").splitlines():
                if not name:
                    continue
                checked_relative(name)
                folded = name.casefold()
                if folded in names:
                    raise BuildError(f"Duplicate runtime path: {name}")
                names.add(folded)
                # The manifest may list reference worker/editor hashes; never
                # treat the accepted EXEs as dependencies.
                if folded in (exe.casefold() for exe in APP_EXES):
                    continue
                if name not in hashes:
                    raise BuildError(f"No accepted SHA-256 for runtime dependency: {name}")
                files.append(name)
        except OSError as error:
            raise BuildError(f"Cannot read the runtime manifests: {error}") from error
        for required in ("Qt6Core.dll", "qt.conf", *MEDIA, *MODELS):
            if required not in files:
                raise BuildError(f"Runtime inventory must include {required}")
        return cls(runtime, tuple(files), hashes)

    def verify_file(self, root, name):
        path = root / name
        if not path.is_file() or not inside(path.resolve(), root.resolve()):
            raise BuildError(f"Missing dependency or outside runtime folder: {name}")
        actual = sha256(path)
        if actual != self.hashes[name]:
            raise BuildError(f"SHA-256 mismatch: {name} (expected {self.hashes[name]}, got {actual})")

    def verify(self, root=None):
        root = self.runtime if root is None else Path(root).resolve()
        errors = []
        for name in self.files:
            try:
                self.verify_file(root, name)
            except (BuildError, OSError) as error:
                errors.append(str(error))
        if errors:
            raise BuildError(f"Runtime dependency preflight failed in {root}:\n  "
                             + "\n  ".join(errors)
                             + "\nRestore only missing/corrupted files from the verified runtime. "
                             "No download was attempted.")
        return len(self.files)

    def stage_media(self, release):
        release = Path(release)
        for name in MEDIA:
            self.verify_file(self.runtime, name)
            target = release / name
            if not inside(target.resolve(), release.resolve()):
                raise BuildError(f"Media output escapes the build folder: {target}")
            target.parent.mkdir(parents=True, exist_ok=True)
            if target.is_file() and sha256(target) == self.hashes[name]:
                continue
            shutil.copy2(self.runtime / name, target)
            self.verify_file(release, name)

    def stage_portable(self, source, editor, worker, destination, version):
        source = Path(source).resolve()
        destination = check_output_dir(destination, source.parent, self.runtime)
        if destination.exists():
            raise BuildError(f"Portable destination already exists; choose a fresh folder: {destination}")
        for executable in (editor, worker):
            if inside(Path(executable).resolve(), self.runtime):
                raise BuildError("Reference application executables are not valid build outputs.")
            require_x64_pe(executable)
        # Revalidate dependencies at the point of use; staging below is all
        # or nothing, so a failed copy never exposes a half-populated output.
        self.verify()
        destination.parent.mkdir(parents=True, exist_ok=True)
        temporary = Path(tempfile.mkdtemp(prefix=".echo-stage-", dir=destination.parent))
        try:
            for name in self.files:
                target = temporary / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(self.runtime / name, target)
            for fresh, name in zip((editor, worker), APP_EXES):
                shutil.copy2(fresh, temporary / name)
                require_x64_pe(temporary / name)
                if sha256(fresh) != sha256(temporary / name):
                    raise BuildError(f"Copy did not preserve the newly compiled {name}")
            shutil.copy2(source / "README.txt", temporary / "README.txt")
            shutil.copytree(source / "licenses", temporary / "licenses")
            shutil.copy2(source / "packaging" / "runtime.txt", temporary / "runtime.txt")
            (temporary / "build-version.txt").write_text(version + "\n", encoding="utf-8")
            self.verify(temporary)
            if destination.exists():
                raise BuildError(f"Portable destination appeared during staging: {destination}")
            temporary.rename(destination)
        finally:
            if temporary.exists():
                shutil.rmtree(temporary)


def explicit_or(path, *candidates):
    if path:
        return Path(path).expanduser().resolve()
    for candidate in candidates:
        if candidate and Path(candidate).exists():
            return Path(candidate).resolve()
    return None


def located_bin(explicit, program, *candidates):
    if explicit:
        return Path(explicit).expanduser().resolve()
    for candidate in candidates:
        if candidate and (Path(candidate) / program).is_file():
            return Path(candidate).resolve()
    match = shutil.which(program)
    return Path(match).resolve().parent if match else None


def vs_tool_dirs(tail):
    for environment in ("ProgramFiles", "ProgramFiles(x86)"):
        root = os.environ.get(environment)
        if root:
            directory = Path(root) / "Microsoft Visual Studio"
            for kit in sorted(directory.glob("*/*"), reverse=True):
                yield kit / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake" / tail


@dataclass(frozen=True)
class Toolchain:
    qt: Path
    mingw: Path
    vulkan_include: Path
    vulkan_library: Path
    glslc: Path
    cmake: Path
    ctest: Path
    ninja: Path

    @classmethod
    def resolve(cls, tools_root=None, qt_root=None, mingw_bin=None,
                vulkan_root=None, cmake_bin=None, ninja_bin=None):
        desktop = Path.home() / "Desktop"
        root = explicit_or(
            tools_root,
            os.environ.get("ECHO_BUILD_TOOLS"),
            desktop / "Echo Labs Studio 0.9.4 - Source" / "BuildTools",
        )
        qt = explicit_or(qt_root, os.environ.get("QT_ROOT"),
                         root / "Qt" / QT_VERSION / "mingw_64" if root else None,
                         Path("C:/Qt") / QT_VERSION / "mingw_64")
        mingw = explicit_or(mingw_bin,
                            root / "Qt" / "Tools" / "mingw1310_64" / "bin" if root else None,
                            Path("C:/Qt/Tools/mingw1310_64/bin"))
        vulkan = explicit_or(vulkan_root,
                             root / "Vulkan-MSYS2" / "mingw64" if root else None,
                             os.environ.get("VULKAN_SDK"))
        cmake = located_bin(cmake_bin, "cmake.exe",
                            root / "CMake" / "bin" if root else None,
                            *vs_tool_dirs("CMake/bin"))
        ninja = located_bin(ninja_bin, "ninja.exe",
                            root / "Ninja" if root else None,
                            root / "Qt" / "Tools" / "Ninja" if root else None,
                            *vs_tool_dirs("Ninja"))
        missing = []
        if not qt:
            missing.append("Qt 6.8.3 MinGW x64 (--qt-root)")
        if not mingw:
            missing.append("MinGW 13.1.0 x64 (--mingw-bin)")
        if not vulkan:
            missing.append("Vulkan headers, MinGW loader import library and glslc (--vulkan-root)")
        if not cmake:
            missing.append("CMake/CTest 3.24+ (--cmake-bin)")
        if not ninja:
            missing.append("Ninja (--ninja-bin)")
        if missing:
            raise BuildError("Toolchain not found:\n  " + "\n  ".join(missing)
                             + "\nPoint to already installed tools; see --help. No download was attempted.")
        library = next((p for p in (vulkan / "lib" / "libvulkan-1.dll.a",
                                    vulkan / "lib" / "libvulkan-1.a",
                                    vulkan / "Lib" / "vulkan-1.lib") if p.is_file()), None)
        glslc = vulkan / "bin" / "glslc.exe"
        required = [
            qt / "bin" / "qmake.exe", qt / "bin" / "moc.exe", qt / "bin" / "rcc.exe",
            qt / "lib" / "cmake" / "Qt6" / "Qt6Config.cmake",
            mingw / "gcc.exe", mingw / "g++.exe", mingw / "windres.exe",
            vulkan / "include" / "vulkan" / "vulkan.h",
            vulkan / "include" / "vulkan" / "vulkan_core.h",
            glslc, cmake / "cmake.exe", cmake / "ctest.exe", ninja / "ninja.exe",
        ]
        for component in REQUIRED_QT_COMPONENTS:
            name = "Qt6" + component
            required.append(qt / "lib" / "cmake" / name / (name + "Config.cmake"))
        missing = [str(path) for path in required if not path.is_file()]
        if not library:
            missing.append(str(vulkan / "lib" / "libvulkan-1.dll.a"))
        if missing:
            raise BuildError("Missing selected toolchain components:\n  " + "\n  ".join(missing)
                             + "\nInstall/restore only those components or use explicit paths. "
                             "No download was attempted.")
        return cls(qt, mingw, vulkan / "include", library, glslc,
                   cmake / "cmake.exe", cmake / "ctest.exe", ninja / "ninja.exe")

    def environment(self, inherited=None):
        env = dict(os.environ if inherited is None else inherited)
        # MinGW/Qt must take precedence, without MSYS2 Vulkan's GCC DLLs.
        # glslc's private directory is used only via its full executable path;
        # Windows loads glslc's own DLLs from that executable directory.
        private_shader_bin = os.path.normcase(os.path.normpath(str(self.glslc.parent)))
        inherited_paths = [
            entry for entry in env.get("PATH", "").split(os.pathsep)
            if entry and os.path.normcase(os.path.normpath(entry.strip('"'))) != private_shader_bin
        ]
        env["PATH"] = os.pathsep.join(
            [str(self.mingw), str(self.qt / "bin"), str(self.cmake.parent),
             str(self.ninja.parent)] + inherited_paths)
        env["QT_ROOT"] = str(self.qt)
        # Don't inherit a conflicting QML/Qt plugin search path.
        for key in ("QT_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH"):
            env.pop(key, None)
        return env

    def configure_args(self, source, binary, vulkan=False):
        args = [
            self.cmake, "-S", source, "-B", binary, "-G", "Ninja",
            "-DCMAKE_BUILD_TYPE=Release",
            f"-DCMAKE_PREFIX_PATH={self.qt.as_posix()}",
            f"-DQt6_DIR={(self.qt / 'lib/cmake/Qt6').as_posix()}",
            f"-DCMAKE_MAKE_PROGRAM={self.ninja.as_posix()}",
            f"-DCMAKE_C_COMPILER={(self.mingw / 'gcc.exe').as_posix()}",
            f"-DCMAKE_CXX_COMPILER={(self.mingw / 'g++.exe').as_posix()}",
            f"-DCMAKE_RC_COMPILER={(self.mingw / 'windres.exe').as_posix()}",
            f"-DCLS_VULKAN_WORKER={'ON' if vulkan else 'OFF'}",
            f"-DBUILD_TESTING={'OFF' if vulkan else 'ON'}",
        ]
        if vulkan:
            args += [
                f"-DVulkan_INCLUDE_DIR={self.vulkan_include.as_posix()}",
                f"-DVulkan_LIBRARY={self.vulkan_library.as_posix()}",
                f"-DVulkan_GLSLC_EXECUTABLE={self.glslc.as_posix()}",
            ]
        return [str(arg) for arg in args]

    def preflight(self, log, env):
        def probe(args, label):
            return log.run(args, label, env=env)
        qt = probe([self.qt / "bin" / "qmake.exe", "-query", "QT_VERSION"], "Qt version").strip()
        require_equal(qt, QT_VERSION, "Qt kit")
        for compiler in ("gcc.exe", "g++.exe"):
            binary = self.mingw / compiler
            version = probe([binary, "-dumpfullversion"], compiler + " version").strip()
            require_equal(version, MINGW_VERSION, compiler)
            target = probe([binary, "-dumpmachine"], compiler + " target").strip()
            if target != "x86_64-w64-mingw32":
                raise BuildError(f"{compiler} target {target!r} is not x86_64 Windows MinGW")
        check_min_version(probe([self.cmake, "--version"], "CMake version"), (3, 24), "CMake")
        check_min_version(probe([self.ctest, "--version"], "CTest version"), (3, 24), "CTest")
        check_min_version(probe([self.ninja, "--version"], "Ninja version"), (1, 10), "Ninja")
        shaderc = probe([self.glslc, "--version"], "Vulkan shader compiler")
        if "shaderc" not in shaderc.lower():
            raise BuildError("glslc did not report shaderc; recheck --vulkan-root")
        header = self.vulkan_include / "vulkan" / "vulkan_core.h"
        header_text = header.read_text(encoding="utf-8", errors="replace")
        version = re.search(
            r"#define\s+VK_HEADER_VERSION_COMPLETE\s+VK_MAKE_API_VERSION\(\s*\d+\s*,\s*(\d+)\s*,\s*(\d+)\s*,", header_text)
        patch = re.search(r"#define\s+VK_HEADER_VERSION\s+(\d+)", header_text)
        if not version or not patch or (int(version[1]), int(version[2])) < (1, 3):
            raise BuildError("Choose Vulkan headers for Vulkan 1.3 or later (verified reference: 1.4.370).")
        log.note(f"Vulkan headers {version[1]}.{version[2]}.{patch[1]}")

        # A tiny real shader compile checks that glslc can load its own DLLs
        # and target Vulkan 1.3 before building hundreds of generated shaders.
        with tempfile.TemporaryDirectory(prefix="echo-vulkan-preflight-") as directory:
            shader = Path(directory) / "probe.comp"
            spirv = Path(directory) / "probe.spv"
            shader.write_text("#version 450\nlayout(local_size_x=1) in;\nvoid main(){}\n", encoding="ascii")
            probe([self.glslc, "--target-env=vulkan1.3", "-o", spirv, shader], "Vulkan shader probe")
            if not spirv.is_file() or spirv.read_bytes()[:4] != b"\x03\x02\x23\x07":
                raise BuildError("Vulkan shader compiler did not produce valid SPIR-V")
            # Verify the selected headers and exact loader import library
            # actually compile and link with MinGW. Do not execute the probe:
            # building the worker must not require a physical GPU/driver.
            cpp = Path(directory) / "probe.cpp"
            executable = Path(directory) / "probe.exe"
            cpp.write_text("#include <vulkan/vulkan.h>\n"
                           "int main() { unsigned int n=0; return "
                           "vkEnumerateInstanceExtensionProperties(nullptr,&n,nullptr); }\n",
                           encoding="ascii")
            probe([self.mingw / "g++.exe", "-std=c++20", "-I", self.vulkan_include,
                   cpp, self.vulkan_library, "-o", executable], "Vulkan MinGW link probe")
            require_x64_pe(executable)


def require_equal(actual, expected, label):
    if actual != expected:
        raise BuildError(f"{label} version {actual!r}; required {expected}")


def check_min_version(output, minimum, label):
    version = re.search(r"(\d+)\.(\d+)(?:\.(\d+))?", output)
    if version is None or tuple(map(int, version.group(1, 2))) < minimum:
        raise BuildError(f"{label} must be {'.'.join(map(str, minimum))} or newer: {output.strip()!r}")


class BuildLog:
    def __init__(self, path, console=None):
        self.path = Path(path)
        self.path.parent.mkdir(parents=True, exist_ok=True)
        # Exclusive creation prevents simultaneous runs from sharing a log.
        self.log = self.path.open("x", encoding="utf-8")
        self.console = sys.stdout if console is None else console

    def note(self, message):
        line = str(message) + "\n"
        self.log.write(line)
        self.log.flush()
        try:
            self.console.write(line)
        except UnicodeEncodeError:
            # Keep complete UTF-8 logs even if a redirected legacy Windows
            # console cannot represent a character from the compiler.
            encoding = getattr(self.console, "encoding", None) or "ascii"
            self.console.write(line.encode(encoding, "backslashreplace").decode(encoding))
        self.console.flush()

    def run(self, args, label, env=None, capture=True):
        args = [str(arg) for arg in args]
        self.note(f"\n[{label}] {subprocess.list2cmdline(args)}")
        captured = []
        encoding = locale.getpreferredencoding(False)
        try:
            # Combine stderr and stdout. Native stderr frequently contains
            # warnings; neither Python nor PowerShell's warning policy
            # substitutes for the process's actual return code.
            with subprocess.Popen(args, env=env, shell=False,
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                  text=True, encoding=encoding, errors="replace") as process:
                try:
                    for line in process.stdout:
                        self.note(line.rstrip("\r\n"))
                        if capture:
                            captured.append(line)
                    code = process.wait()
                except KeyboardInterrupt:
                    process.terminate()
                    process.wait()
                    raise
        except OSError as error:
            raise BuildError(f"Could not run {label}: {error}") from error
        self.note(f"[{label}] exit {code}")
        if code:
            raise BuildError(f"{label} failed, native exit {code}. See {self.path}", code)
        return "".join(captured)

    def close(self):
        self.log.close()


def source_version(source):
    text = (source / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"project\(\s*CodeLyricsStudio\s+VERSION\s+(\d+\.\d+\.\d+)\b", text)
    if not match:
        raise BuildError("Could not read the Studio version from CMakeLists.txt")
    version = match[1]
    marker = (source / "packaging" / "build-version.txt").read_text(
        encoding="utf-8-sig").strip()
    if marker != version:
        raise BuildError(f"Version mismatch: CMake says {version}, package metadata says {marker!r}")
    return version


def select_runtime(explicit):
    desktop = Path.home() / "Desktop"
    candidates = (
        os.environ.get("ECHO_RUNTIME_DIR"),
        desktop / "Echo Labs Studio 0.9.4",
        desktop / "Echo Labs Studio 0.9.4 - Source" / "Echo-Labs-Studio-0.9.4" / "Built",
    )
    if explicit:
        result = Path(explicit).expanduser().resolve()
    else:
        result = next((Path(p).resolve() for p in candidates if p and
                       all((Path(p) / f).is_file() for f in ("qt.conf", *MEDIA, *MODELS))), None)
    if result is None or not result.is_dir():
        raise BuildError("Point --runtime-dir to the verified standalone 0.9.4 dependency folder "
                         "with Qt, tools and BOTH local models. No download was attempted.")
    return result


def check_cache(binary, source, toolchain):
    cache = binary / "CMakeCache.txt"
    if not cache.is_file():
        return
    entries = {}
    for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
        match = re.fullmatch(r"([^#/:][^:]*):[^=]+=(.*)", line)
        if match:
            entries[match[1]] = match[2]
    expected = {
        "CMAKE_HOME_DIRECTORY": source,
        "CMAKE_C_COMPILER": toolchain.mingw / "gcc.exe",
        "CMAKE_CXX_COMPILER": toolchain.mingw / "g++.exe",
        "CMAKE_MAKE_PROGRAM": toolchain.ninja,
        "Qt6_DIR": toolchain.qt / "lib/cmake/Qt6",
    }
    for key in entries:
        if key.startswith("Qt6") and key.endswith("_DIR") and key != "Qt6_DIR":
            # Qt component packages are cached independently of Qt6_DIR.
            name = key[:-4]
            expected[key] = toolchain.qt / "lib" / "cmake" / name
    for key, path in expected.items():
        existing = entries.get(key)
        if existing and Path(existing).resolve() != Path(path).resolve():
            raise BuildError(f"{binary} was configured with a different {key}. "
                             "Use a fresh --build-root; this script never deletes a prior build.")
    if entries.get("CMAKE_GENERATOR", "Ninja") != "Ninja":
        raise BuildError(f"{binary} used a different CMake generator. Choose a fresh --build-root.")


def arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tools-root", type=Path, help="Reuse the 0.9.4 desktop BuildTools folder")
    parser.add_argument("--qt-root", type=Path, help="Qt %s mingw_64 kit root" % QT_VERSION)
    parser.add_argument("--mingw-bin", type=Path, help="MinGW %s bin with gcc/g++/windres" % MINGW_VERSION)
    parser.add_argument("--vulkan-root", type=Path, help="Vulkan-MSYS2/mingw64 or compatible SDK root")
    parser.add_argument("--cmake-bin", type=Path, help="Directory containing cmake.exe and ctest.exe")
    parser.add_argument("--ninja-bin", type=Path, help="Directory containing ninja.exe")
    parser.add_argument("--runtime-dir", type=Path, help="Verified existing Qt/FFmpeg/model runtime folder")
    parser.add_argument("--build-root", type=Path, help="External build and log root; defaults to sibling folder")
    parser.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    parser.add_argument("--preflight", action="store_true", help="Validate exact dependencies and toolchain then stop")
    parser.add_argument("--stage", type=Path, help="After successful tests, stage local portable build in NEW folder")
    parser.add_argument("--stage-existing", action="store_true", help="Manual staging of already compiled outputs; does not run CTest")
    parser.add_argument("--editor-exe", type=Path, help="Manual staging CPU editor input")
    parser.add_argument("--worker-exe", type=Path, help="Manual staging Vulkan worker input")
    return parser.parse_args(argv)


def main(argv=None):
    args = arguments(argv)
    log = None
    try:
        if args.stage_existing:
            if args.preflight or not all((args.stage, args.editor_exe, args.worker_exe)):
                raise BuildError("--stage-existing requires --stage, --editor-exe, --worker-exe (no --preflight)")
            version = source_version(SOURCE)
            runtime = select_runtime(args.runtime_dir)
            inventory = RuntimeInventory.load(SOURCE / "packaging", runtime)
            inventory.stage_portable(SOURCE, args.editor_exe, args.worker_exe, args.stage, version)
            print(f"Staged verified runtime and fresh outputs at {args.stage}. "
                  "Manual staging does not rerun tests.")
            return 0
        if args.editor_exe or args.worker_exe:
            raise BuildError("--editor-exe and --worker-exe are for manual --stage-existing only")
        if os.name != "nt":
            raise BuildError("This source-build command requires native Windows x64. See BUILD.md for Linux/cross builds.")
        if args.jobs < 1:
            raise BuildError("--jobs must be positive")
        if args.preflight and args.stage:
            raise BuildError("--preflight and --stage are mutually exclusive")
        source = SOURCE
        version = source_version(source)
        runtime = select_runtime(args.runtime_dir)
        build_root = check_output_dir(
            args.build_root or source.parent.parent / f"Echo Labs Studio Build {version}",
            source.parent, runtime)
        destination = None
        if args.stage:
            destination = check_output_dir(args.stage, source.parent, runtime)
            if destination.exists() or inside(build_root, destination):
                raise BuildError(f"Choose a new, empty portable destination: {destination}")
        # No symlink/junction may redirect generated files into source or
        # the accepted installation, even inside a reused build directory.
        children = [check_output_dir(build_root / name, source.parent, runtime)
                    for name in ("release", "vulkan", "logs")]
        if not all(inside(child, build_root) for child in children) or len(set(children)) != 3:
            raise BuildError("Build directories must remain separate, inside --build-root.")
        cpu, gpu, logs = children
        timestamp = datetime.now().strftime("%Y%m%d-%H%M%S-%f")
        log = BuildLog(logs / f"native-{timestamp}.log")
        log.note(f"Echo Labs Studio {version} native Windows build\nSource: {source}\n"
                 f"Runtime: {runtime}\nOutput: {build_root}\nLog: {log.path}")
        tools = Toolchain.resolve(args.tools_root, args.qt_root, args.mingw_bin, args.vulkan_root,
                                  args.cmake_bin, args.ninja_bin)
        env = tools.environment()
        tools.preflight(log, env)
        inventory = RuntimeInventory.load(source / "packaging", runtime)
        log.note(f"Verified {inventory.verify()} runtime files by SHA-256. No old application EXE required.")
        check_cache(cpu, source, tools)
        check_cache(gpu, source, tools)
        log.note("Preflight passed. No dependency download or installation was needed.")
        if args.preflight:
            return 0
        log.run(tools.configure_args(source, cpu), "Configure CPU editor + tests", env, capture=False)
        log.run([tools.cmake, "--build", cpu, "--parallel", args.jobs], "Build CPU editor + tests",
                env, capture=False)
        inventory.stage_media(cpu)
        log.run([tools.ctest, "--test-dir", cpu, "--output-on-failure"], "Native regression tests",
                env, capture=False)
        log.run(tools.configure_args(source, gpu, vulkan=True), "Configure Vulkan worker", env, capture=False)
        log.run([tools.cmake, "--build", gpu, "--target", "EchoSpeech", "--parallel", args.jobs],
                "Build Vulkan worker", env, capture=False)
        editor = cpu / APP_EXES[0]
        worker = gpu / APP_EXES[1]
        for executable in (editor, worker):
            require_x64_pe(executable)
            log.note(f"Fresh x64 output {executable}\nSHA-256: {sha256(executable)}")
        if destination:
            inventory.stage_portable(source, editor, worker, destination, version)
            log.note(f"Local standalone folder: {destination} (reference untouched)")
        log.note("Build and CTest passed. Real GPU, UI, and end-to-end export remain native acceptance checks.")
        return 0
    except (BuildError, OSError) as error:
        message = f"ERROR: {error}"
        if log:
            log.note(message)
        else:
            print(message, file=sys.stderr)
        code = getattr(error, "returncode", 1)
        return code if code > 0 else 1
    except KeyboardInterrupt:
        if log:
            log.note("Interrupted; build outputs retained for an incremental retry.")
        return 130
    finally:
        if log:
            log.close()


if __name__ == "__main__":
    sys.exit(main())
