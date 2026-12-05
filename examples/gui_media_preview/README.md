# Media preview

This example streams a local video into a Razum GUI or plays a local audio file from the same player controls. It uses FFmpeg for video decoding and FFplay for audio output. Put the tools on PATH before launching the example. The GUI library itself draws the frames and has no FFmpeg dependency.

```sh
rzc -O examples/gui_media_preview/main.rz -o build/razum-media-preview
build/razum-media-preview video clip.mp4
build/razum-media-preview audio music.wav
```

Video uses a 320 × 180 viewport at up to 30 frames per second, with the original aspect ratio retained. It has a separate audio mode. The player runs one media process at a time, keeps two video frame buffers and stops the process when you click Stop or close the window.

Use `--check-video` in place of `video` to verify that decoded frames reach an offscreen GUI without opening a desktop window.
