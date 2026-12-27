"""Portable regression tests for the Windows source-build helper (no SDK needed)."""
import contextlib
import hashlib
import importlib.util
import io
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "packaging" / "build-native.py"


def write_pe(path, payload=b"fresh", machine=0x8664):
    image = bytearray(128)
    image[0:2] = b"MZ"
    struct.pack_into("<I", image, 0x3c, 64)
    image[64:68] = b"PE\x00\x00"
    struct.pack_into("<H", image, 68, machine)
    struct.pack_into("<H", image, 84, 40)
    struct.pack_into("<H", image, 88, 0x20b)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(image + payload)


class NativeBuildTests(unittest.TestCase):
    def setUp(self):
        self.assertTrue(SCRIPT.is_file(), "Native Windows build helper is missing")
        spec = importlib.util.spec_from_file_location("build_native", SCRIPT)
        self.native = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = self.native
        spec.loader.exec_module(self.native)
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name)
        self.repo = self.base / "source repo"
        self.src = self.repo / "EchoLabsStudio"
        self.packaging = self.src / "packaging"
        self.packaging.mkdir(parents=True)
        self.runtime = self.base / "Reference original"
        self.runtime.mkdir()
        self.dependencies = {
            "Qt6Core.dll": b"qt",
            "qt.conf": b"config",
            "tools/ffmpeg.exe": b"ffmpeg",
            "tools/ffprobe.exe": b"ffprobe",
            "models/ggml-large-v3-turbo-q5_0.bin": b"model",
            "models/ggml-silero-v5.1.2.bin": b"vad",
        }
        for name, data in self.dependencies.items():
            f = self.runtime / name
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(data)
        # Old application and worker must never enter staged output.
        for name in ("Echo Labs Studio.exe", "EchoSpeech.exe"):
            write_pe(self.runtime / name, b"old")
        (self.src / "CMakeLists.txt").write_text("project(CodeLyricsStudio VERSION 0.9.5 LANGUAGES C CXX)\n")
        (self.src / "README.txt").write_text("Echo Labs Studio\n")
        (self.src / "licenses").mkdir()
        (self.src / "licenses" / "Notices.txt").write_text("Notices\n")
        self.inventory_files()

    def inventory_files(self):
        names = [*self.dependencies, "Echo Labs Studio.exe", "EchoSpeech.exe"]
        (self.packaging / "runtime.txt").write_text("\n".join(names) + "\n")
        lines = [
            hashlib.sha256((self.runtime / name).read_bytes()).hexdigest() + "  " + name
            for name in names
        ]
        (self.packaging / "accepted-runtime.sha256").write_text("\n".join(lines) + "\n")

    def inventory(self):
        return self.native.RuntimeInventory.load(self.packaging, self.runtime)

    def test_hash_preflight_reports_all_missing_and_bad_dependencies(self):
        (self.runtime / "tools/ffprobe.exe").unlink()
        (self.runtime / "models/ggml-silero-v5.1.2.bin").write_bytes(b"corrupted")
        with self.assertRaises(self.native.BuildError) as err:
            self.inventory().verify()
        self.assertIn("tools/ffprobe.exe", str(err.exception))
        self.assertIn("models/ggml-silero-v5.1.2.bin", str(err.exception))
        self.assertNotIn("EchoSpeech.exe", str(err.exception))

    def test_inventory_rejects_traversal_and_casefolded_duplicates(self):
        runtime_list = self.packaging / "runtime.txt"
        before = runtime_list.read_text()
        for bad in ("../escape.dll", "C:/escape.dll", "Tools/FFMPEG.EXE"):
            runtime_list.write_text(before + bad + "\n")
            with self.subTest(path=bad), self.assertRaises(self.native.BuildError):
                self.inventory()

    def test_media_tools_are_staged_next_to_test_executable(self):
        inventory = self.inventory()
        inventory.verify()
        release = self.base / "native build" / "release"
        inventory.stage_media(release)
        for name in ("tools/ffmpeg.exe", "tools/ffprobe.exe"):
            self.assertEqual((release / name).read_bytes(), self.dependencies[name])

    def test_portable_stage_uses_fresh_x64_binaries_and_verified_runtime(self):
        inventory = self.inventory()
        inventory.verify()
        editor = self.base / "CPU" / "Echo Labs Studio.exe"
        worker = self.base / "GPU" / "EchoSpeech.exe"
        write_pe(editor, b"new editor")
        write_pe(worker, b"new worker")
        dest = self.base / "portable folder"
        inventory.stage_portable(self.src, editor, worker, dest, "0.9.5")
        self.assertEqual((dest / "Echo Labs Studio.exe").read_bytes(), editor.read_bytes())
        self.assertEqual((dest / "EchoSpeech.exe").read_bytes(), worker.read_bytes())
        self.assertEqual((dest / "build-version.txt").read_text().strip(), "0.9.5")
        self.assertEqual((dest / "licenses" / "Notices.txt").read_text(), "Notices\n")
        for name, data in self.dependencies.items():
            self.assertEqual((dest / name).read_bytes(), data)
        with self.assertRaises(self.native.BuildError):
            inventory.stage_portable(self.src, editor, worker, dest, "0.9.5")

    def test_manual_stage_command_reuses_same_verified_inventory(self):
        (self.packaging / "build-version.txt").write_text("0.9.5\n")
        editor = self.base / "new editor.exe"
        worker = self.base / "new worker.exe"
        write_pe(editor, b"new editor")
        write_pe(worker, b"new worker")
        self.native.SOURCE = self.src
        dest = self.base / "manual staged folder"
        with contextlib.redirect_stdout(io.StringIO()):
            status = self.native.main([
                "--stage-existing", "--runtime-dir", str(self.runtime),
                "--editor-exe", str(editor), "--worker-exe", str(worker),
                "--stage", str(dest),
            ])
        self.assertEqual(status, 0)
        self.assertEqual((dest / "Echo Labs Studio.exe").read_bytes(), editor.read_bytes())
        self.assertEqual((dest / "EchoSpeech.exe").read_bytes(), worker.read_bytes())

    def test_bad_worker_architecture_never_creates_package(self):
        inventory = self.inventory()
        editor = self.base / "new.exe"
        worker = self.base / "wrong-arch.exe"
        write_pe(editor)
        write_pe(worker, machine=0x14c)
        dest = self.base / "never-created"
        with self.assertRaises(self.native.BuildError):
            inventory.stage_portable(self.src, editor, worker, dest, "0.9.5")
        self.assertFalse(dest.exists())

    def test_runner_accepts_native_stderr_and_checks_exit_status(self):
        runner = self.native.BuildLog(self.base / "build.log", console=io.StringIO())
        try:
            output = runner.run([sys.executable, "-c", "import sys; sys.stderr.write('warning!\\n')"], "okay")
            self.assertIn("warning!", output)
            with self.assertRaises(self.native.BuildError) as err:
                runner.run([sys.executable, "-c", "raise SystemExit(7)"], "bad")
            self.assertEqual(err.exception.returncode, 7)
        finally:
            runner.close()
        log = (self.base / "build.log").read_text()
        self.assertIn("warning!", log)
        self.assertIn("exit 7", log)

    def test_source_version_must_match_package_version(self):
        marker = self.packaging / "build-version.txt"
        marker.write_text("0.9.4\n")
        with self.assertRaises(self.native.BuildError):
            self.native.source_version(self.src)
        marker.write_text("0.9.5\n")
        self.assertEqual(self.native.source_version(self.src), "0.9.5")

    def test_build_paths_exclude_the_source_and_reference(self):
        for bad in [self.repo, self.src / "out", self.runtime, self.runtime / "subdir"]:
            with self.subTest(path=bad), self.assertRaises(self.native.BuildError):
                self.native.check_output_dir(bad, self.repo, self.runtime)
        good = self.base / "build space"
        self.assertEqual(self.native.check_output_dir(good, self.repo, self.runtime), good.resolve())

    def test_toolchain_selects_exact_paths_without_msys_dll_pollution(self):
        tools = self.base / "Existing BuildTools"
        qt = tools / "Qt" / "6.8.3" / "mingw_64"
        mingw = tools / "Qt" / "Tools" / "mingw1310_64" / "bin"
        vulkan = tools / "Vulkan-MSYS2" / "mingw64"
        cmake = self.base / "CMake" / "bin"
        ninja = self.base / "Ninja"
        files = [
            qt / "bin/qmake.exe", qt / "bin/moc.exe", qt / "bin/rcc.exe",
            qt / "lib/cmake/Qt6/Qt6Config.cmake",
            mingw / "gcc.exe", mingw / "g++.exe", mingw / "windres.exe",
            vulkan / "include/vulkan/vulkan.h",
            vulkan / "include/vulkan/vulkan_core.h",
            vulkan / "lib/libvulkan-1.dll.a", vulkan / "bin/glslc.exe",
            cmake / "cmake.exe", cmake / "ctest.exe", ninja / "ninja.exe",
        ]
        for component in ("Core", "Gui", "Network", "Multimedia", "Qml", "Quick", "QuickControls2", "Svg"):
            files.append(qt / f"lib/cmake/Qt6{component}/Qt6{component}Config.cmake")
        for path in files:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        toolchain = self.native.Toolchain.resolve(tools_root=tools, cmake_bin=cmake, ninja_bin=ninja)
        self.assertEqual(toolchain.vulkan_library, vulkan / "lib/libvulkan-1.dll.a")
        env = toolchain.environment({"PATH": os.pathsep.join([str(vulkan / "bin"), "old-path"])})
        self.assertEqual(env["PATH"].split(os.pathsep)[:2], [str(mingw), str(qt / "bin")])
        self.assertNotIn(str(vulkan / "bin"), env["PATH"].split(os.pathsep))
        command = toolchain.configure_args(self.src, self.base / "GPU folder", vulkan=True)
        self.assertIn(f"-DVulkan_GLSLC_EXECUTABLE={(vulkan / 'bin/glslc.exe').as_posix()}", command)
        self.assertIn(f"-DCMAKE_CXX_COMPILER={(mingw / 'g++.exe').as_posix()}", command)
        self.assertIn(f"-DQt6_DIR={(qt / 'lib/cmake/Qt6').as_posix()}", command)
        old_cache = self.base / "old cache"
        old_cache.mkdir()
        (old_cache / "CMakeCache.txt").write_text(
            f"Qt6_DIR:PATH={(self.base / 'different Qt').as_posix()}\n")
        with self.assertRaises(self.native.BuildError):
            self.native.check_cache(old_cache, self.src, toolchain)
        self.assertIn("-DCLS_VULKAN_WORKER=ON", command)
        self.assertIn("-DBUILD_TESTING=OFF", command)
        cpu = toolchain.configure_args(self.src, self.base / "CPU folder", vulkan=False)
        self.assertIn("-DCLS_VULKAN_WORKER=OFF", cpu)
        self.assertIn("-DBUILD_TESTING=ON", cpu)
        self.assertFalse(any(arg.startswith("-DVulkan_") for arg in cpu))


if __name__ == "__main__":
    unittest.main()
