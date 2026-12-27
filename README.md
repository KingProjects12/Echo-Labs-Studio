<p align="center">
  <img src="docs/carbon/hero.svg" alt="Echo Labs Studio — Signal Bar edition" width="100%">
</p>

<h3 align="center">Turn music into motion.</h3>

<p align="center">A local Windows studio for code-inspired, animated lyric videos.<br>
Import a track, decode the vocals, shape the visuals, and export a vertical video.</p>

<p align="center">
  <a href="https://github.com/KingProjects12/Echo-Labs-Studio/releases/tag/0.9.6"><strong>Download 0.9.6 for Windows x64</strong></a>
  · <a href="https://github.com/KingProjects12/Echo-Labs-Studio/releases">Release notes</a>
  · <a href="https://github.com/KingProjects12/Echo-Labs-Studio/tree/release-0.9.6">Source code</a>
</p>

---

## See it in motion

<p align="center">
  <img src="docs/carbon/fracture-demo.gif" alt="Silent excerpt of DEVLOG.002 FRACTURE showing the Studio in motion" width="320">
</p>

<p align="center"><sub>DEVLOG.002 / FRACTURE · Silent looping product preview</sub></p>

## From a track to a vertical video

![Import, decode, design, export](docs/carbon/workflow.svg)

- **Import** MP3 or WAV audio; generate locally transcribed lyrics or import SRT/LRC subtitles.
- **Edit** timed lyric lines with a waveform, live preview, and manual timing controls.
- **Style** the video with 10 templates, 10 palettes, and the experimental Fractured Orbit visual.
- **Export** the whole track or a selected fragment as a vertical 1080 × 1920, 60 FPS MP4.

## What's new in 0.9.6

![Signal Bar update notification concept](docs/carbon/signal-bar.svg)

**Signal Bar** replaces bottom update notifications with an animated capsule in the track-title area. Check availability, start an update, and follow download, verification and extraction progress. The track title returns when the notification closes.

The release also retains the Settings Center and three workspace layouts from 0.9.5: Studio, Assembly Desk, and Signal Matrix.

## Get started

1. Download the Windows x64 portable ZIP from the [0.9.6 release](https://github.com/KingProjects12/Echo-Labs-Studio/releases/tag/0.9.6).
2. Extract the entire archive into a folder.
3. Launch **Echo Labs Studio.exe**. Import a track and choose a template.

Vocals are processed locally. Automatic recognition is a starting point: singing, dense instrumentation, and overlapping vocals can require manual corrections.

## Development

Built with C++20, Qt/QML, FFmpeg and whisper.cpp. Current release sources are maintained in [release-0.9.6](https://github.com/KingProjects12/Echo-Labs-Studio/tree/release-0.9.6); see that branch's build instructions. The main branch retains the earlier source baseline and this product overview.

<p align="center"><img src="docs/carbon/mark.svg" width="64" alt="Echo Labs Carbon mark"><br><sub>ECHO LABS / CREATE IN YOUR OWN FREQUENCY</sub></p>
