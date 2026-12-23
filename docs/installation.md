# Installing μZX Player

μZX Player plays AY-3-8910 / YM2149 chip music and shows what the chip plays. It is free: on macOS you drag it to Applications, on Windows you run an installer, and on Linux a script adds it to your applications menu. macOS is the supported platform. The Windows and Linux builds are previews: they are unsigned and less tested.

## Download

Download μZX Player from its [releases on GitHub](https://github.com/Pixel-Matter/uZX/releases?q=player-v&expanded=true). Player releases are tagged `player-v…`. Under **Assets** of the newest Player release, take the file for your system:

| System | File |
| --- | --- |
| macOS | `uZXPlayer-<version>-macOS.dmg` |
| Windows | `uZXPlayer-<version>-windows-x64-setup.exe`, or the `.zip` to run the app without installing it |
| Linux | `uZXPlayer-<version>-linux-x86_64.tar.gz` |

`SHA256SUMS.txt` beside them lists each file's checksum. To check a download, compare it with the output of `shasum -a 256 <file>` on macOS, `sha256sum <file>` on Linux, or `Get-FileHash <file>` in PowerShell on Windows.

## System Requirements

| | macOS | Windows (preview) | Linux (preview) |
| --- | --- | --- | --- |
| System | macOS 11 Big Sur or later | Windows 10 version 1607 or later | Built and tested on Ubuntu 24.04 |
| Processor | Apple Silicon or Intel: one universal app runs natively on both | 64-bit Intel or AMD (x64) | 64-bit Intel or AMD (x86_64) |
| Signature | Ad-hoc signed, not notarized by Apple | Unsigned | Unsigned |
| Disk space | 70 MB installed (27 MB download) | 32 MB unpacked (12 MB download) | 32 MB installed (11 MB download) |

All three need an audio output device that runs at 44.1 kHz or more.

Plan on 500 MB of free memory. The Player holds the whole tune in memory, so it needs more for a longer tune with more chips, and a little more for a bigger window. Measured with the macOS release on an Apple Silicon Mac, while playing:

- A 2-minute tune for one chip at 50 Hz, in a 1280 × 800 window: 225 MB.
- A 3-minute Turbo Sound tune for two chips at 200 Hz, 37,000 frames per chip: 280 to 330 MB in a 1280 × 800 window, and 360 MB full screen on a 2560 × 1440 display, up to 430 MB while the tune opens.

- **Windows**: the app has its runtime built in, so there is nothing else to install.
- **Linux**: the app draws through X11, so it needs an X11 desktop, or XWayland on a Wayland one, and plays through ALSA. **Check for Updates** needs libcurl, which the app loads only when you use it. The build is made on Ubuntu 24.04, so a distribution older than that may lack the library versions it needs.
- **Video export** needs FFmpeg, installed apart from the app: see [Installing FFmpeg](#installing-ffmpeg-for-video-export).

## Installing on macOS

1. Open the `.dmg` and drag **μZX Player** to **Applications**. The `.dmg` window repeats the next three steps.
2. Open the app from Applications. macOS says it can't verify that the app is free of malware, because Apple hasn't notarized it. Click **Done**.

   ![μZX Player Not Opened, with Done marked](images/installation/gatekeeper-not-opened.png)

3. Open **System Settings → Privacy & Security**, scroll down to **Security**, and click **Open Anyway** beside μZX Player.

   ![Open Anyway in Privacy & Security](images/installation/gatekeeper-open-anyway.png)

4. Click **Open Anyway** again in the dialog and enter your password.

   ![Open μZX Player, with Open Anyway marked](images/installation/gatekeeper-confirm.png)

The app is ad-hoc signed: the signature shows that the app hasn't changed since it was built, but it doesn't say who built it, and Apple hasn't checked it. That is why macOS asks before the first launch of each new version.

Later launches open the app directly. On macOS 12 and earlier, **Open Anyway** is in **System Preferences → Security & Privacy → General**.

μZX Player becomes the default app for `.psg` and [`.taym`](https://github.com/ruguevara/taym) files and tracker modules, so double-clicking one in Finder opens it. When another app already opens a file type, Finder may keep it; see [Open Tunes from the File Manager](user-guide.md#open-tunes-from-the-file-manager) to pick the Player.

## Installing on Windows

1. Double-click `uZXPlayer-<version>-windows-x64-setup.exe`. It isn't signed, so SmartScreen says **Windows protected your PC**, in a window of your Windows accent colour. Click **More info**.

   ![Windows protected your PC, with More info marked](images/installation/smartscreen-more-info.png)

2. Check that **App** names the file you downloaded, and click **Run anyway**. The picture shows the app from the `.zip`.

   ![The same window naming μZX Player.exe, with Run anyway marked](images/installation/smartscreen-run-anyway.png)

3. Follow the installer. It installs for you alone, so it doesn't ask for administrator rights, and adds **μZX Player** to the Start menu.

The installer also puts the Player under **Open with** for the files it opens, and makes it the app for those no other app opens: see [Open Tunes from the File Manager](user-guide.md#open-tunes-from-the-file-manager). To remove the app and its file types, uninstall it in **Settings → Apps**.

To use the app without installing it, take the `.zip`, choose **Extract All...**, and double-click `μZX Player.exe`. SmartScreen asks the same, and no file types are registered.

## Installing on Linux

1. Unpack the archive and go into the folder it makes:

   ```bash
   tar -xzf uZXPlayer-<version>-linux-x86_64.tar.gz
   cd uZXPlayer-<version>-linux-x86_64
   ```

2. Run `./install.sh`. It copies the app to `~/.local/bin/uzx-player` and adds it, with its icon and file types, to your applications menu. Nothing goes outside your home folder, so it doesn't ask for `sudo`.
3. Start **μZX Player** from the applications menu, or run `uzx-player` when `~/.local/bin` is on your `PATH`.

To try the app without installing it, run `./uzx-player` in the unpacked folder.

## First Launch

Drop a `.psg` file, a `.taym` file or a tracker module onto the window, or open one with **File → Open** (`Ctrl+O` on Windows and Linux), and press `Space` to play; the [Quick Start](user-guide.md#quick-start) goes on from there. If you hear nothing, μZX says what is wrong with the audio device: see [If Something Goes Wrong](user-guide.md#if-something-goes-wrong).

## Installing FFmpeg for Video Export

**File → Render Video...** encodes the video with [FFmpeg](https://ffmpeg.org), which doesn't come with μZX. The app looks for `ffmpeg` on the `PATH`, and on macOS and Linux in `/opt/homebrew/bin`, `/usr/local/bin` and `/usr/bin` too.

- **macOS**: with [Homebrew](https://brew.sh), run `brew install ffmpeg`.
- **Windows**: run `winget install Gyan.FFmpeg`, then close μZX and start it again: it reads the `PATH` only when it starts.
- **Linux**: install your distribution's `ffmpeg` package, such as `sudo apt install ffmpeg` on Debian or Ubuntu.

Or download a build from [ffmpeg.org](https://ffmpeg.org/download.html) and click **Choose...** in the Render Video dialog to point to it. Each codec needs its encoder in your FFmpeg: `libx264` for H.264, `libx265` for HEVC, `libsvtav1` for AV1 and `libopus` for Opus. The dialog greys out a codec your FFmpeg can't encode. See [Render a Video](user-guide.md#render-a-video) for the dialog's options.

## Updating

**Help → Check for Updates...** (on macOS, in the app menu under **About**) asks GitHub for the Player's releases and compares the newest with yours. When there is a newer one, the window links to its release page, where the notes and downloads are; when yours is the latest, it links to the list of all releases. Nothing is downloaded or installed for you, and the app looks only when you ask.

To update, quit μZX and install the new release over the old one:

- **macOS**: drag the app from the new `.dmg` to **Applications** and click **Replace**. If macOS asks again whether to open it, repeat the **Open Anyway** steps.
- **Windows**: run the new installer, or replace the `μZX Player.exe` you extracted with the one in the new `.zip`. SmartScreen may ask again for the new file.
- **Linux**: unpack the new archive and run its `./install.sh`.

Settings and the changes you made to each tune are kept outside the app, so an update keeps them. A project saved by a newer μZX doesn't open in an older one.
