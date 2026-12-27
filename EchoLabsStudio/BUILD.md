# Echo Labs Studio 0.9.4 — source recovery and independent build

The accepted 0.9.4 Windows package remains the reference, not a source archive. This tree reconstructs the original 0.9.4 changes over release-0.9.3. See `../RECOVERY.md` for verified and reconstructed parts. The exact resources recovered from the accepted EXE are retained; reconstructed C++ need not be byte-for-byte identical. No downloaded models, DLLs, executables, song files or build outputs belong in this Git branch.

## Windows 10 x64 developer build

Install CMake 3.24+, Ninja, C++20-compatible Qt MinGW x64 (Qt 6.8.3), Qt Base, Declarative, Quick Controls, Multimedia, SVG, and the Vulkan SDK (headers, linker import library, `glslc`). In PowerShell, from `EchoLabsStudio`:

```powershell
$env:QT_ROOT = 'C:\Qt\6.8.3\mingw_64'
$env:Path = "$env:QT_ROOT\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;$env:VULKAN_SDK\Bin;$env:Path"
cmake --preset release
cmake --build --preset release --parallel 4
ctest --preset release
cmake --preset vulkan
cmake --build --preset vulkan --parallel 4
```

Adjust toolchain paths for your installation. `out/release/Echo Labs Studio.exe` is the CPU-safe editor. `out/vulkan/EchoSpeech.exe` is the separate Vulkan transcription worker. Build both from the same commit. The editor will fall back to CPU if no compatible Vulkan hardware is available. To force a CPU-only test, set `CLS_ASR=cpu`. Set `CLS_RENDER=cpu` and `CLS_ENCODER=cpu` to separately test software render/export. Running tests may require FFmpeg and deployed Qt DLLs on PATH.

### Stage the portable folder using verified dependencies

Extract the already accepted App and Whisper Turbo ZIPs into one reference folder (or use your existing 0.9.4 installation unmodified). The script copies only runtime dependencies from that folder; it verifies each against the reference SHA-256 manifest. It **does not copy either old EXE**. All new binaries come from your own source compilation. This is not the obsolete Prepare.cmd workflow.

```powershell
.\packaging\stage-portable.ps1 -RuntimeDir 'C:\EchoLabs\Reference-0.9.4' -Destination 'out\portable\Echo Labs Studio 0.9.4'
& '.\out\portable\Echo Labs Studio 0.9.4\Echo Labs Studio.exe'
```

Use a new empty destination. Alternatively deploy Qt from the installed kit using `windeployqt --release --qmldir app --compiler-runtime`, copy the freshly built worker next to the editor, and stage `tools`, `models`, `qt.conf` and licensing notices. The application does not need an earlier EXE or installation. A clean runtime needs Qt's dynamically linked DLLs and plugins, FFmpeg and ffprobe with MP3/WAV, H.264, AAC, libx264 and optional NVENC, and the model files below. The source branch stores the exact dependency manifest and build scripts, not the binaries.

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
bash packaging/cross-package.sh /path/reference-runtime 'out/portable/Echo Labs Studio 0.9.4' 'out/win/Echo Labs Studio.exe' out/vulkan/EchoSpeech.exe
node tests/verify-update.mjs 'out/portable/Echo Labs Studio 0.9.4'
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
