# Echo Labs Studio 0.9.4 · private source recovery

Base branch release-0.9.3 at b6066d453b13ae8c0fb23a709227425f0e525965. Local development branch release-0.9.4. This tree is private and has no release authorization.

## Stage 1 · Exact resources

All six Qt payloads in EchoLabsStudio/packaging/accepted-resources.json were compared at their byte offsets against the accepted executable. The QML, HLSL, fonts and two icons are exact. The resource mapping matches 0.9.3. The runtime list, build version, operator README, third-party notices and FFmpeg build script come from the preserved 0.9.4 archives. accepted-runtime.sha256 records the reference package only.

This first checkpoint still has 0.9.3 C++ and build logic. It is not a working 0.9.4 rebuild. The original 0.9.4 C++ files were unavailable. Subsequent source changes are reconstructions and must be checked against the reference.

## Stage 2 · Scene, project and manual alignment

Local reconstruction of the picker surface, speed range, .studio settings, per-word highlighting, separate fractured disc with code particles and alignment for pasted lyrics. Added a single-phrase insertion path and preserved the original resource bytes. Began the isolated Vulkan build and added unmodified read-side MiniZip and zlib sources for the upcoming installer.

Linux Qt 6.8.2 passed the timeline, project, 100-look appearance, timing-and-orbit and alignment cases. A fresh Linux editor run opened a manual .studio document and produced the 720 by 1280 widget preview. Compared its fractured Orbit to the approved Windows EXE in offline Wine at 300 ms on the same synthetic audio and word intervals. Composition and the three revealed letters agree. Crack vertices, particle positions and motion are reconstructed. The original C++ is unavailable. Vulkan and CPU whisper libraries cross-compiled. The full worker, Turbo recognition, updater, packaging and final Windows executable are still pending.

## Stage 3 · Restore Turbo model selection (CPU)

Reconstructed the bundled Large-v3 Turbo Q5_0 default, exact known byte count and SHA-256 verification, import acceptance, truthful CPU label, and isolated cache version. The legacy multilingual model fallback remains. Added a model selection regression test; it failed on the previous tree and passed after the change. The timeline, project, timing-and-orbit and alignment tests also passed. A real Turbo CPU transcription on generated speech was started and reached inference. Vulkan worker integration, transcript accuracy assessment, updater and full Windows rebuild remain pending. The accepted binary package remains untouched.

## Stage 4 · Worker protocol and release metadata

Reconstructed isolated GPU worker with bounded JSON request/result, progress and cancellation; Windows editor tries Vulkan and falls back to CPU on worker failure. CPU and Vulkan builds use distinct compile settings. The native worker protocol regression test passed (including malformed PCM length/response rejection), and the Windows EchoSpeech target cross-compiled. Actual RTX execution is not verified. Release parser now requires an exact SHA-256 digest and bounded ZIP size from matching GitHub metadata; the red/green release test passed. Download/install, automatic scheduling, Windows editor integration and remaining full verification are still pending. No new binaries are published.
