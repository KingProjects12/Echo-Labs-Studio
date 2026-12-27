# Echo Labs Studio 0.9.5 — source-only independent build

This branch is based on the verified rebuilt 0.9.4 source. The accepted
0.9.4 Windows package supplies only the exact, separately verified runtime
dependencies (not the old editor or worker). See `../RECOVERY.md` and the
0.9.5 plan. Keep source, SDKs, models and compilation outputs separate; no
downloaded models, DLLs, executables, song files or build outputs belong
in the Git branch.

## Windows 10/11 x64 developer build — one command

Use the already installed Python 3.10+ and the local toolchain from 0.9.4.
In PowerShell **from the `EchoLabsStudio` source folder**, run:

```powershell
& 'C:\Python313\python.exe' -B .\packaging\build-native.py
```

If Python is available on PATH, `python -B .\packaging\build-native.py`
works as well. This standard-library helper does not require PowerShell
hash commands, a VS developer prompt, pip, package-manager installs or a
new Qt/Vulkan download.

On the accepted Windows workstation it automatically finds:

- `$env:USERPROFILE\Desktop\Echo Labs Studio 0.9.4 - Source\BuildTools`
  with Qt 6.8.3 MinGW x64, MinGW 13.1.0, Vulkan-MSYS2 headers/import
  library/glslc and the existing Visual Studio Community CMake/Ninja;
- the verified 0.9.4 reference folder on the Desktop (or its verified
  rebuilt `Built` folder, if the original isn't present).

For relocated toolchain or reference folders, use explicit switches:

```powershell
$python = 'C:\Python313\python.exe'
$tools = "$env:USERPROFILE\Desktop\Echo Labs Studio 0.9.4 - Source\BuildTools"
$runtime = "$env:USERPROFILE\Desktop\Echo Labs Studio 0.9.4"
& $python -B .\packaging\build-native.py --tools-root $tools --runtime-dir $runtime
```

Run the same command with `--preflight` to validate all selected tools and
184 accepted runtime dependency files by SHA-256 without starting Studio's
compilation. The helper checks compiler target/version, Qt 6.8.3, CMake
and CTest 3.24+, Ninja 1.10+, Vulkan headers and shader compiler, and runs
small real shader and MinGW link probes. It prints each missing tool or
file and a clear error for wrong versions/hashes. Restore only the named
component from the existing verified runtime/SDK or specify its correct
path; nothing is automatically downloaded or installed. Use
`--help` for `--qt-root`, `--mingw-bin`, `--vulkan-root`, `--cmake-bin`
and `--ninja-bin` overrides. The Vulkan shader compiler is invoked by its
absolute path; its MSYS2 DLL directory is not added to Qt's application PATH.

After preflight, one invocation configures and builds the CPU editor and
tests, places verified `tools/ffmpeg.exe` and `tools/ffprobe.exe` **beside
the test executable**, runs all registered native CTest tests, then builds
the separately configured Vulkan worker. Native process exit codes, not
PowerShell's stderr-warning behavior, determine success. Output and
a timestamped UTF-8 log are under a sibling **Echo Labs Studio Build 0.9.5**
folder by default (or an external `--build-root`); the source and 0.9.4
runtime are not modified. Re-run the command for incremental compilation;
if the kit/source moved, specify a fresh build root instead of deleting a
previous build. `--jobs 4` is the conservative parallel-build default
(on a machine with at least four logical CPUs).

Successful outputs:

- `release/Echo Labs Studio.exe` — the CPU-safe editor.
- `vulkan/EchoSpeech.exe` — the separate Vulkan transcription worker.

Both must come from this same commit. The editor will fall back to CPU if
there is no compatible Vulkan device. For targeted tests, `CLS_ASR=cpu`
forces CPU recognition; `CLS_RENDER=cpu` and `CLS_ENCODER=cpu` select
software render/export. CTest is not physical GPU validation: afterward
check a real user-supplied local track on RTX 3060, UI, project save/reopen,
and an MP4 with sound.

### Optional: stage a local standalone folder after a successful build

Do this only when ready for local acceptance, not to publish binaries.
Append `--stage` with a **new destination outside the source and reference**:

```powershell
& $python -B .\packaging\build-native.py --tools-root $tools --runtime-dir $runtime --stage "$env:USERPROFILE\Desktop\Echo Labs Studio 0.9.5 - Test"
```

This checks the runtime inventory again, stages into a temporary sibling
directory, verifies copied dependency hashes and newly compiled x64 EXEs,
then renames the finished folder into place without overwriting an
existing installation. The accepted 0.9.4 editor and worker are **never
copied**. No earlier application executable, Prepare.cmd, IDE or model
download is needed by the staged application. A clean runtime includes
Qt's dynamically linked DLLs and plugins, FFmpeg and ffprobe with MP3/WAV,
H.264, AAC, libx264 and optional NVENC, and the two local models below.

For developers who built the two outputs manually with the CMake presets,
`packaging/stage-portable.ps1` remains a compatibility wrapper around
the same verified Python staging code; specify `-RuntimeDir`, `-EditorExe`,
`-WorkerExe`, `-Destination` (and `-PythonExe` if Python is elsewhere).
It does not rerun tests. Use `node tests/verify-update.mjs <portable-folder>`
to independently check the staged update inventory, executable x64 headers,
version resource and icon.

The Python helper's regression tests require no SDK or models:
```powershell
& $python -B -m unittest discover -s tests -p test_native_build.py -v
```
For Linux run the same tests with `python3 -B`.

## Cross-build from Linux

Use Qt 6.8.3 Windows headers/import libraries, Qt 6.8 host moc/rcc, MinGW-w64 POSIX, Ninja, CMake and Vulkan headers/import library plus host glslc. Set `QTW` to the Windows Qt kit. From `EchoLabsStudio`:

```sh
cmake -S . -B out/win -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/packaging/mingw.cmake" \
  -DCLS_QT_INCLUDE="$QTW/include" -DCLS_QT_LIB="$QTW/lib"
cmake --build out/win --target CodeLyricsStudio --parallel 4
cmake -S . -B out/vulkan -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/packaging/mingw.cmake" \
  -DCLS_QT_INCLUDE="$QTW/include" -DCLS_QT_LIB="$QTW/lib" -DCLS_VULKAN_WORKER=ON -DBUILD_TESTING=OFF
cmake --build out/vulkan --target EchoSpeech --parallel 4
bash packaging/cross-package.sh /path/reference-runtime 'out/portable/Echo Labs Studio 0.9.5' 'out/win/Echo Labs Studio.exe' out/vulkan/EchoSpeech.exe
node tests/verify-update.mjs 'out/portable/Echo Labs Studio 0.9.5'
```

Point CMake at the target Vulkan headers, import library and host shader compiler if they are not discovered (`Vulkan_INCLUDE_DIR`, `Vulkan_LIBRARY`, `Vulkan_GLSLC_EXECUTABLE`). The project includes `packaging/compile-spirv.sh` for large generated shaders under cross-compilation.

## Dependency provenance

* Qt 6.8.3 MinGW x64, shared, LGPL/GPL notices in `licenses/`.
* whisper.cpp 1.8.2 and ggml are bundled source with MIT notices. The verified Turbo model is `ggml-large-v3-turbo-q5_0.bin` (574041195 bytes, SHA-256 `394221709cd5ad1f40c46e6031ca61bce88931e6e088c188294c6d5a55ffa7e2`); source https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin.
* Silero VAD 5.1.2: SHA-256 `29940d98d42b91fbd05ce489f3ecf7c72f0a42f027e4875919a28fb4c04ea2cf`. https://huggingface.co/ggml-org/whisper-vad/resolve/main/ggml-silero-v5.1.2.bin.
* `packaging/build-media.sh` pins FFmpeg 7.1.6, x264 and NV codec headers to the exact source archive checksums. The separate Dependency-Sources archive holds matching tarballs and the build instructions. See the licensing files.
* The source-only Git branch is not a public binary release. Do not redistribute FFmpeg/Qt or other runtime files without satisfying their license obligations.

## Verification

Build and run CTest on Linux with Qt 6.8 or in your native Windows kit. Tests include 100 template/palette combinations, project round-trip, timing, manual alignment, Orbit, Turbo selection, worker protocol, release digest, update path and extraction, audio and MP4 export. Use synthetic speech or user-supplied local tracks for recognition; no audio is bundled in this source tree.

Compare the rebuilt version with the accepted 0.9.4 on the same input/clip, especially Matilda, the chosen settings, Fracture Orbit, precise timing, MP4 with sound, project save/reopen, and manual/automatic update behavior. A Wine test is not a physical Windows/RTX test. Native RTX 3060, NVENC and actual public GitHub update installation remain separately verifiable. See `../RECOVERY.md` for stage-specific limitations, including the 0.9.5 backlog.
