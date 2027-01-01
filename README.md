<h1 align="center">GestArt Ultimate</h1>
<p align="center">Timed drawing practice for Windows. Choose your references and set the time for each sketch.</p>
<p align="center">
  <a href="https://github.com/LeonWGal/GestArt/releases/download/ultimate-v2.1.3/GestArt-Ultimate-2.1.3-windows-x64-portable.exe"><img src="assets/readme/exe-en.svg" height="42" alt="Download EXE"></a>
  <a href="https://github.com/LeonWGal/GestArt/releases/download/ultimate-v2.1.3/GestArt-Ultimate-2.1.3-windows-x64-portable.zip"><img src="assets/readme/zip-en.svg" height="42" alt="Download ZIP"></a>
  <a href="https://github.com/LeonWGal/GestArt/releases/tag/ultimate-v2.1.3"><img src="assets/readme/version.svg" height="42" alt="Release notes 2.1.3"></a>
  <a href="https://github.com/LeonWGal/GestArt/releases/download/ultimate-v2.1.3/SHA256SUMS.txt"><img src="assets/readme/checksums.svg" height="42" alt="SHA-256"></a>
</p>
<p align="center">Windows x64 &nbsp;·&nbsp; <strong>English</strong> &nbsp;·&nbsp; <a href="README.ru.md">Русский</a></p>

https://github.com/user-attachments/assets/33101459-1ab2-4c20-86c8-7ea8b00d103d

<p align="center"><a href="https://github.com/LeonWGal/GestArt/releases/download/ultimate-v2.1.2/GestArt-Ultimate-2.1.2-Tour.mp4">Download in Full HD</a> &nbsp;·&nbsp; 1:12 &nbsp;·&nbsp; English captions &nbsp;·&nbsp; Photos by Grafit Studio</p>


## Getting started

Both builds run without installation on Windows 10 (1809 or later) and Windows 11.

| Build | How to start | Settings and downloads |
| --- | --- | --- |
| **EXE** | Run the downloaded file. Requires .NET Framework 4.8 or later. | `GestArtUltimate-data` beside the EXE |
| **ZIP** | Extract the whole archive and run `Start.cmd`. | `data` inside the extracted folder |

Keep your data folder when updating to preserve your history and saved sets. [Moving your data (Russian)](docs/portable.md)

## Ten sketches in five minutes

1. On the home screen, click **Add folder** and choose a folder of references.
2. Set the timer to **30 seconds** per image and the session length to **10 studies**.
3. Click **Start session**. The countdown begins when the first photo appears.

Press <kbd>Space</kbd> to pause. Check proportions with the grid (<kbd>G</kbd>), mirror the pose (<kbd>H</kbd>) or study light and shadow in grayscale (<kbd>B</kbd>). Combine tools freely and press <kbd>Backspace</kbd> to reset the view.

| Collections | Grid and grayscale |
| --- | --- |
| ![Choosing references from a collection](assets/readme/library-en.jpg) | ![A grid over a grayscale reference](assets/readme/grid.jpg) |

For longer sessions, you can schedule breaks. The **Practice** page tracks time spent drawing and studies completed each day. Set a daily goal in minutes or sketches.

<details>
<summary>Session shortcuts</summary>

| Action | Keys |
| --- | --- |
| Pause / resume | Space |
| Previous / next reference | ← / → |
| Skip without marking complete | S |
| Black-and-white mode | B |
| Flip horizontally / vertically | H / V |
| Rotate 90° | R |
| Grid | G |
| Reset effects | Backspace |
| Fit / 100% zoom | Ctrl+0 / Ctrl+1 |
| Full screen | F11 |
| Settings | Ctrl+, |
| Always on top | A |

</details>

## Choosing references

**Folders and archives.** Drop a ZIP or RAR into the window to browse its images and draw from them without extracting files to disk. GestArt opens archives read-only and also finds them in subfolders.

**Online sets.** Open **Download references**. Quickposes, Proko and Pose Library offer full packs or a selection of images. SketchDaily serves random poses, so choose an image count instead.

**Offline practice.** Open **Saved sets**, choose a set and click **Set up session**. Only images from that set appear in the session.

<details>
<summary>Downloads, filters and saved sets</summary>

| Download filters | Choosing a saved set |
| --- | --- |
| ![SketchDaily filters](assets/screenshots/downloads.png) | ![Saved sets](assets/screenshots/saved-sets.png) |

**Resuming a Proko download.** If the connection drops, select the same pack and folder again. GestArt keeps completed photos and resumes partial files when it can verify them. Temporary rate limits trigger an automatic pause and retry. If Proko denies access, the download stops.

Use **Online viewing** to practice with a website's timer or watch YouTube videos. To use GestArt's grid, mirroring and practice history, download a set and start it from **Saved sets**.

[More about websites and downloads (Russian)](docs/online-sources.md)

</details>

<details>
<summary>Image formats and archive limits</summary>

GestArt reads JPEG, PNG, BMP, GIF, WebP, TIFF, ICO, SVG and HEIC/HEIF with HEVC. GIFs appear as still images. AVIF support depends on the available decoder.

The limit is 250,000 entries per archive. GestArt skips nested archives, encrypted entries and images larger than 128 MiB before decoding. Going back in a solid RAR archive can take longer.

</details>

## Appearance and languages

GestArt opens in dark mode with a **Lime** accent. In **Settings → Appearance**, choose a language, switch themes, adjust the background tone or change the blur and opacity of the session controls. Arabic uses a right-to-left layout.

| Dark | Light |
| --- | --- |
| ![Dark · Lime](assets/readme/dark-en.jpg) | ![Light · Lime](assets/readme/light-en.jpg) |

<details>
<summary>All 22 interface languages</summary>

Arabic, Chinese (Simplified), Chinese (Traditional), Czech, Dutch, English,
French, German, Hungarian, Indonesian, Italian, Japanese, Korean, Polish,
Portuguese (Brazil), Romanian, Russian, Spanish, Thai, Turkish, Ukrainian,
and Vietnamese.

Some translations are machine-generated. Missing translations appear in English.

</details>

## Project

[Session controls (Russian)](docs/interface.md) · [Changelog](CHANGELOG.md) · [Build from source](docs/build.md) · [Architecture](docs/architecture.md) · [Contributing](CONTRIBUTING.md)

GestArt Ultimate uses C++20 and Qt Quick. The earlier Python version is available on the [old branch](https://github.com/LeonWGal/GestArt/tree/old).

The [MIT license](LICENSE) covers the application code. [Libraries and fonts](THIRD_PARTY_NOTICES.md) have their own licenses. Reference images belong to their creators. GestArt saves source credits in `sources.json` alongside the images.
