# GestArt Ultimate

**English** · [Русский](README.ru.md)

GestArt is a timer for figure drawing. Choose a folder of photos or a downloaded set, then set the time per sketch. GestArt advances to the next pose automatically.

**Windows x64** · [Download EXE](https://github.com/LeonWGal/GestArt/releases/download/ultimate-v2.1.2/GestArt-Ultimate-2.1.2-windows-x64-portable.exe) · [Download ZIP](https://github.com/LeonWGal/GestArt/releases/download/ultimate-v2.1.2/GestArt-Ultimate-2.1.2-windows-x64-portable.zip) · [What's new in 2.1.2](https://github.com/LeonWGal/GestArt/releases/tag/ultimate-v2.1.2)

https://github.com/user-attachments/assets/4bcab5a0-ab27-4c39-af9e-6cbf271194e1

[Full HD video](https://github.com/LeonWGal/GestArt/releases/download/ultimate-v2.1.2/GestArt-Ultimate-2.1.2-Promo.mp4) · 40 seconds · English captions · Photography by Grafit Studio

## First launch

Both portable builds run on Windows 10 (1809 or later) and Windows 11. Neither needs installation.

- **EXE** — Save the file in a writable folder and open it. The launcher requires .NET Framework 4.8 or later.
- **ZIP** — Extract the entire archive and run `Start.cmd`. Choose this build if you don't have .NET.

When updating, keep the folder that holds your settings, history and downloads. The EXE uses `GestArtUltimate-data` beside the executable. The ZIP uses `data` inside the extracted folder.

[SHA-256 checksums](https://github.com/LeonWGal/GestArt/releases/download/ultimate-v2.1.2/SHA256SUMS.txt) · [Portable setup and updates (Russian)](docs/portable.md)

## Ten sketches in five minutes

1. On the home screen, click **Add folder** and choose a folder of references.
2. Set the timer to **30 seconds** per image and the session length to **10 studies**.
3. Click **Start session**. The countdown begins when the first photo appears.

Press **Space** to spend more time on a pose. Use **G** to check proportions against a grid, **H** to mirror the pose, or **B** to study light and shadow in grayscale.

| Collections | Grid and grayscale |
| --- | --- |
| ![Choosing references from a collection](assets/screenshots/collections.jpg) | ![A grid over a grayscale reference](assets/screenshots/session-tools.jpg) |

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

If a transfer stalls, GestArt waits and retries. If Proko returns HTTP 403, wait and retry the same pack in the same folder. GestArt keeps completed files.

Use **Online viewing** to practice with a website's timer or watch YouTube videos. To use GestArt's grid, mirroring and practice history, download a set and start it from **Saved sets**.

[More about websites and downloads (Russian)](docs/online-sources.md)

</details>

<details>
<summary>Image formats and archive limits</summary>

GestArt reads JPEG, PNG, BMP, GIF, WebP, TIFF, ICO, SVG and HEIC/HEIF with HEVC. GIFs appear as still images. AVIF support depends on the available decoder.

The limit is 250,000 entries per archive. GestArt skips nested archives, encrypted entries and images larger than 128 MiB before decoding. Going back in a solid RAR archive can take longer.

</details>

## Appearance

In **Settings → Appearance**, choose a light or dark theme, a background tone and an accent color. You can adjust the opacity and blur of the panels over your reference or turn off the glass effect.

| Dark · Cool slate | Light · Ivory |
| --- | --- |
| ![Controls over the reference · Cool slate · Lime](assets/screenshots/studio-en-dark.png) | ![Controls over the reference · Ivory · Blue](assets/screenshots/studio-en-light.png) |
| ![Appearance settings · Cool slate · Lime](assets/screenshots/glass-en-dark.png) | ![Appearance settings · Ivory · Blue](assets/screenshots/glass-en-light.png) |

<details>
<summary>All 22 interface languages</summary>

Arabic, Chinese (Simplified), Chinese (Traditional), Czech, Dutch, English,
French, German, Hungarian, Indonesian, Italian, Japanese, Korean, Polish,
Portuguese (Brazil), Romanian, Russian, Spanish, Thai, Turkish, Ukrainian,
and Vietnamese.

Some translations are machine-generated. Missing translations appear in English.

</details>

## Documentation

[Session controls (Russian)](docs/interface.md) · [Changelog](CHANGELOG.md) · [Build from source](docs/build.md) · [Architecture](docs/architecture.md) · [Contributing](CONTRIBUTING.md)

GestArt Ultimate uses C++20 and Qt Quick. The earlier Python version is available on the [old branch](https://github.com/LeonWGal/GestArt/tree/old).

The [MIT license](LICENSE) covers the application code. [Libraries and fonts](THIRD_PARTY_NOTICES.md) have their own licenses. Reference images belong to their creators. GestArt saves source credits in `sources.json` alongside the images.
