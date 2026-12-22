Echo Labs Studio 0.9.3   |   Windows x64
Local update for an existing 0.9.2 installation

1. Extract the entire ZIP into a new folder. Keep your 0.9.2 folder in place.
2. Drag the old folder containing CodeLyricsStudio.exe onto Prepare.cmd in
   the new folder. Select the folder itself, not the EXE or a ZIP.
3. When the copy finishes, open Echo Labs Studio.exe in the new folder.

You can also open Command Prompt in the extracted 0.9.3 folder and run
    Prepare.cmd "D:\Apps\Echo Labs Studio"

Allow about 600 MB for the local runtime copy. Prepare.cmd copies only the
files listed in runtime.txt. It leaves the old files, projects, audio and
settings in place. It makes no network requests. If interrupted, extract
the update again to an empty folder before retrying.

Using the editor
- Drop an MP3, WAV, .studio or .clsproj file into the window.
- New tracks start at 00:00 and use the whole song. Drag the two round
  handles to select a clip, or set Start and Duration. Click the waveform
  to seek within the clip. The white cursor shows the current position.
- Press Space to preview. Use Transcribe, import SRT or LRC, or paste lyrics.
  Edit a line to correct its text or timing. Word times can be approximate.
- Choose a template and a palette in Appearance. Create exports the current
  selection as a 1080 x 1920, 60 fps MP4. The original audio stays unchanged.
- Ctrl+S saves the project. Use Save as to create a new .studio copy of an
  older project. Keep the audio with your project. The file refers to it.

The executable uses the Qt, MinGW, FFmpeg and model files from your previous
installation. Those files are not included in this update. See licenses
for the third-party notices. No test audio or user material is included.
