Echo Labs Studio 0.9.6  |  Windows x64 beta

1. Extract the whole Windows ZIP to a writable local folder. Keep the
   folders next to Echo Labs Studio.exe. No earlier installation, setup
   script, IDE or model download is required.
2. Launch Echo Labs Studio.exe. Drop an MP3 or WAV, or use Choose File.
   The default selection covers the whole song. Drag the round endpoints
   to trim. The white playhead moves independently.
3. Press Create to transcribe locally and export. For English songs, try
   English if Auto gets the language wrong. CPU transcription of a full
   song can take several minutes. The original file is never rewritten.
4. Review Check timing flags. Import an SRT or LRC with the correct time
   origin, paste lyrics, or use the line editor. Manual line and word
   intervals are protected. A line may start where the previous one ends.
   Paste a single extra line in a gap or at the beginning to append it.
   For manual work without recognition, use + or import subtitles.
5. Preview with Space outside text fields. Preview volume and MP4 gain
   are independent. Typing speed changes how quickly each word appears
   without moving its start. Choose one of ten templates and ten palettes.
   Orbit has an optional fractured record variation.
6. Save your work as .studio. Existing .clsproj projects can be opened.
   Keep the original track beside the project where possible.
   Create saves a new 1080 x 1920, 60 fps H.264 MP4 with stereo AAC.
   The result window offers Play, Show in folder and Save as.

Settings (gear)
Open the Settings center to manage projects, the export folder, local
transcription, updates and workspace layouts. Studio is the original
arrangement; Assembly Desk and Signal Matrix change panel placement
without changing the project or video style. Automatic update checks
can be disabled. If enabled, Studio checks the official GitHub release
metadata 20 seconds after startup and then every six hours. Manual
checks remain available. Manual checking and results now replace the track
name briefly in the animated header island instead of the bottom toast.
Click the update island when a new release is available, or the available
version in Settings to begin a verified install. The island displays
download, verification and extraction progress; the record fills as
installation proceeds. Existing files are retained. An offline computer
can still edit, recognize and export. Audio, lyrics,
file paths and projects are not uploaded.

Only an explicit installation click downloads a release. The ZIP size
and SHA-256 must match the official GitHub Releases response over HTTPS.
This is GitHub provenance, not a separate publisher signature. Studio
saves your current project and extracts the new build alongside this one.
Use the new folder after a successful restart. This folder remains usable.

Keep the full ZIP structure intact. For offline use, the Windows audio
device must be enabled. Vulkan recognition, Direct3D rendering and NVENC
depend on compatible drivers. The CPU fallback needs no CUDA installation.
If vocals are buried in the mix, words can be missing or mistimed. Review
the preview before sharing. See licenses/Notices.txt for third-party terms.

