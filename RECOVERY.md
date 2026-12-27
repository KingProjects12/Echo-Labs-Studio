# Echo Labs Studio 0.9.4 · private source recovery

Base branch release-0.9.3 at b6066d453b13ae8c0fb23a709227425f0e525965. Local development branch release-0.9.4. This tree is private and has no release authorization.

## Stage 1 · Exact resources

All six Qt payloads in EchoLabsStudio/packaging/accepted-resources.json were compared at their byte offsets against the accepted executable. The QML, HLSL, fonts and two icons are exact. The resource mapping matches 0.9.3. The runtime list, build version, operator README, third-party notices and FFmpeg build script come from the preserved 0.9.4 archives. accepted-runtime.sha256 records the reference package only.

This first checkpoint still has 0.9.3 C++ and build logic. It is not a working 0.9.4 rebuild. The original 0.9.4 C++ files were unavailable. Subsequent source changes are reconstructions and must be checked against the reference.
