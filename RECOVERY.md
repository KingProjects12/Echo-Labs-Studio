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

## Stage 5 · Safe updater, independent build instructions and speech regression

Reconstructed secure download against official GitHub asset length/SHA-256, restricted HTTPS redirects, bounded ZIP entries, CRC and path traversal/duplicate/symlink rejection, adjacent staging, preservation of the old application and ready-marker restart. The UI offers installation only after a user action; metadata checks occur on startup and every six hours. Offline update path/ZIP fixtures and release parser passed. No public release was used for a live installation.

Actual Turbo CPU inference on the generated 36.744 s fixture completed with all 25 expected words and seven rapid low-confidence repeated tail words. Added a narrow regression filter for compressed repeated phrases; the red/green regression test passes without suppressing a normal-duration repetition. The long speech inference was not rerun after this filter. The full **16-test** Linux CTest suite passed, including appearance, export, worker protocol, update fixtures, timing/Orbit and alignment. The editor built natively on Linux. BUILD.md, CMake presets and portable staging scripts now describe rebuilding directly from source, verifying dependency hashes and never copying either accepted EXE. Full Windows editor and worker rebuild/smoke tests are still pending. Native RTX and real singing equivalence are not verified. The accepted binary package remains untouched.

## Stage 6 · Windows verification and dense-mix coverage

Stage 5 Windows x64 editor and isolated Vulkan worker both cross-compiled. The rebuilt executables were staged with independently hash-verified reference dependencies (no copied old EXE). In a fresh offline Wine VM, all 16 Windows unit/functional tests passed: timeline, subtitles, project, cancellation, scene, audio, export, release, appearance, Turbo selection, worker protocol, update path, update archive, recognition echo, RecoveryTests and AlignmentTests. Three GUI checks (fractured Orbit, plain Orbit, and legacy project save/reopen) passed with zero errors. The plain Orbit preview at 300 ms was pixel-identical to the accepted EXE; the fractured Orbit mean absolute RGB differences were 1.86/1.58/1.12 out of 255, matching composition but not exact crack/particle geometry. The user accepted that small visual difference. The Windows application icon, PE architecture and portable dependency inventory also passed verification.

Reconstructed the Turbo coverage fallback for a continuous dense mix with sparse Silero detections, without changing the quiet/sparse speech path; uncovered low-confidence or compressed words are rejected or marked for review. The new red/green coverage regression test passed. The full **17-test** Linux suite passed. Updated the source-only build guide and portable inventory verification and removed the obsolete 0.9.3 Prepare.cmd. Actual singing quality and Vulkan execution on Danila’s RTX remain to be verified against the accepted executable on Windows 10. The final targeted Windows rebuild is in progress. This is a reconstructed source candidate, not an identical recovery of the missing C++ bytes or a public binary release.
