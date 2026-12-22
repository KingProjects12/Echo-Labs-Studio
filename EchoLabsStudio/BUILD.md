# Echo Labs Studio 0.9.3

Echo Labs Studio is a local Windows x64 editor. The GUI is in English. Speech recognition still follows the language selected for each project. See `README.txt` for the local update instructions.

## Windows developer build

Use C++20, CMake 3.31.6, Ninja and the Qt 6.8.3 MinGW x64 kit. Install Qt Base, Qt Declarative, Qt Quick Controls, Qt Multimedia and Qt SVG. Run PowerShell with the Qt MinGW 13.1 toolchain and Ninja on PATH. From the directory containing this file, adjust QT_ROOT and run the following commands.

```powershell
$env:QT_ROOT = "C:\Qt\6.8.3\mingw_64"
$env:Path = "$env:QT_ROOT\bin;$env:Path"
cmake --preset release
cmake --build --preset release --parallel 6
windeployqt --release --qmldir app --compiler-runtime "out/release/Echo Labs Studio.exe"
```

Provide compatible local `tools/ffmpeg.exe` and `tools/ffprobe.exe` beside the executable. The CPU export path requires libx264, AAC and MP4 support. NVENC is optional. The local models below belong in `models/` beside the executable. Without a model, the editor still supports manual lyrics and subtitle import. Run `ctest --preset release` after staging the runtime. The PowerShell instructions are for native development. The Windows executable was cross-compiled on Linux.

## Cross-build and local packaging

For the cross-build, use the Qt 6.8.3 Windows headers and import libraries, Linux Qt 6.8.2 host tools (moc and rcc), x86_64-w64-mingw32 GCC 14 POSIX, binutils, Ninja and CMake. Set QTW to the Windows Qt kit. Run from the directory containing EchoLabsStudio.

```sh
cmake -S EchoLabsStudio -B build/win -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/EchoLabsStudio/packaging/mingw.cmake" \
  -DCLS_QT_INCLUDE="$QTW/include" -DCLS_QT_LIB="$QTW/lib"
cmake --build build/win --target CodeLyricsStudio --parallel 4
bash EchoLabsStudio/packaging/cross-package.sh
node EchoLabsStudio/tests/verify-update.mjs "build/update/Echo Labs Studio 0.9.3"
```

The internal target name and the CodeLyrics/CodeLyricsStudio settings keys retain compatibility. The output filename is **Echo Labs Studio.exe**. The icon in `assets/studio.ico` is embedded in both Qt and Windows resources. The fonts, the QML editor and the shader are inside the executable.

The packaging script creates an update for an existing 0.9.2 runtime. It stages the new EXE, instructions, notices, Prepare.cmd and a list of runtime files. It includes no example projects, songs, downloaded tools, models or DLLs. Run Prepare.cmd with the original extracted 0.9.2 folder as its argument. The script only copies the files in runtime.txt into the new directory and refuses to overwrite an existing installation. A second copy of the runtime needs about 504 MiB. Do not redistribute the resulting combined directory without satisfying all third-party requirements.

## Dependency versions and provenance

* Qt 6.8.3, win64_mingw, shared. See the LGPLv3 and GPLv3 texts and attribution files in `licenses/`.
* whisper.cpp 1.8.2 and ggml 0.9.4 are built from the bundled source. See `licenses/Whisper-MIT.txt`. DejaVu Sans Mono is covered by `licenses/DejaVu.txt`.
* FFmpeg and ffprobe 9.1 Essentials, https://www.gyan.dev/ffmpeg/builds/packages/ffmpeg-9.1-essentials_build.zip SHA-256 b9bbbb3acece000cbeec994f856649354e52c773807841e78908374b24d658fd.
* whisper.cpp 1.8.2 from pywhispercpp 1.4.0, archive SHA-256 b8fdd3c6ee92e6d8890da54a070442a77b15caf5c7ffb5dd8f9c426751ea922f. Only the native C/C++ engine is linked.
* Whisper Base Q5_1, https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base-q5_1.bin SHA-256 422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898.
* Whisper Small.en Q5_1 for English, https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.en-q5_1.bin SHA-256 bfdff4894dcb76bbf647d56263ea2a96645423f1669176f4844a1bf8e478ad30.
* Silero VAD 5.1.2, https://huggingface.co/ggml-org/whisper-vad/resolve/main/ggml-silero-v5.1.2.bin SHA-256 29940d98d42b91fbd05ce489f3ecf7c72f0a42f027e4875919a28fb4c04ea2cf.
* Optional multilingual Whisper Small Q5_1 can be imported from a local file. SHA-256 ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb.

The FFmpeg archive above identifies the separately installed tools in the prior test environment. That build uses static GPLv3 components including x264 and x265. The FFmpeg commit reference alone does not identify all matching dependency sources and build instructions. The update omits this runtime. The third-party notices do not set a license for the application.

## Project compatibility

New projects and Save as use `.studio`. Existing `.clsproj` files open directly. Ctrl+S can save an existing document in place. Both use UTF-8 JSON schema 1 with a relative audio path, a content hash, absolute word and line times, locks, appearance and clip boundaries. A track opens with the full duration selected. The two waveform handles and the Start and Duration fields share those bounds. The playhead and highlighted lyric follow the source time.

* Template IDs are `terminal`, `highlight`, `timeline`, `orbit`, `stack`, `pulse`, `split`, `ribbon`, `echo` and `meter`.
* Palette IDs are `coal`, `graphite`, `wine`, `violet`, `blood`, `lagoon`, `ember`, `cobalt`, `rose` and `lime`.

Documents predating the appearance fields restore Classic Red and Terminal. The preview and export use the same scene and source-time calculations. Preview gain is separate from `output.gainDb`. The release check remains disabled by default.

## Local verification

On Linux, use a C++20 toolchain, Qt 6.8, CMake, FFmpeg with the flite filter, ffprobe and Node.js for developer tests. Set MODELS to the directory containing the three expected model files. Use a fresh output directory. No test audio is bundled.

```sh
cmake -S . -B out/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build out/linux --parallel 4
ctest --test-dir out/linux --output-on-failure
export CLS_MODEL="$MODELS/ggml-base-q5_1.bin"
bash tests/known-track.sh qa/fixture
bash tests/check-looks.sh qa "out/linux/Echo Labs Studio"
```

The appearance test checks all 100 combinations, with save and restore, silent intervals and contrast. The integration suite opens a synthetic English track with four known phrase onsets, checks legacy and new projects, seeks and trims in QML, exercises both lists, verifies a full export and a late interval, and measures gain and synchronization. Ten sample cuts compare decoded frames against the preview and decoded sound against the selected source interval. These checks can be repeated on existing outputs.

```sh
node tests/verify-track.mjs qa
node tests/verify-looks.mjs qa
node tests/verify-templates.mjs qa/looks
```

A Wine run can exercise the Windows executable and software renderer. Native Windows 10 shell behavior, physical sound devices, D3D11 and NVENC require separate tests on the target machine.
