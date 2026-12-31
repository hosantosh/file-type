# PS5 File Type 1.9 (31 Dec 2026)

**Find out what a file on your PS5 really is, and which program opens it.**

Downloads for a jailbroken PS5 often have a wrong or unclear ending: is it an FFPKG game image, an exFAT image, a PKG, a payload or just an
archive? PS5 File Type looks inside the file instead of trusting its name.

- **Real type from the header:** game images (FFPKG, exFAT, FFPFS, FFPFSC), PS4 and PS5 packages, signed programs and payloads, archives, pictures,
  sound and scripts, with the proof it found.
- **Name check:** says when the ending is wrong and which one fits.
- **What to do with it:** names the tool that opens or installs it, such as ShadowMount+.
- **Packages for it:** a table of up to three programs that handle this type, on the PS5 or a PC, each with a link to its source.
- **Its own page** on the PS5, a phone or a PC: choose a folder and a file, or check a whole folder at once.
- **Icon in the Media bar,** added with one button.
- **One file, about 4 MB of memory,** needs only elfldr. Only one copy runs, and a watchdog ends it if it gets stuck.

**Download:** `filetype.elf` from the [latest release](https://github.com/hosantosh/file-type/releases/latest), or [straight from the repository](https://github.com/hosantosh/file-type/raw/main/filetype.elf).

It is made for personal use with your own files and has been run on one console only, with firmware 14.20. It does not jailbreak anything, and it does not
unpack, decrypt or install files.

## What you need

| | |
|---|---|
| **Console** | A jailbroken PS5. Made to start on firmware **1.00 to 14.42**; **tested on 14.20 only**, see [Firmware](#firmware) |
| **ELF loader (required)** | [elfldr](https://github.com/ps5-payload-dev/elfldr) listening on **port 9021**, in a build made for your firmware, see [Firmware](#firmware). Another loader has to give the program the same kernel access as elfldr; none was tested |
| **To send it** | `send-filetype.ps1` (Windows PowerShell), any payload sender, or [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) on the console |
| **Ports it uses** | 9797 for its page; 9798 only while it asks whether to replace a running copy |

Nothing else has to be loaded.

None of these programs is included here. Please get them from their own pages.

## Firmware

A program for the PS5 has to know the console's firmware version: at its start, the SDK's code sets the rights of the program in the kernel, and the places
for that differ by version. On a version it does not know, the program ends at once, without a message. File Type 1.9 knows these:

1.00-1.02, 1.05, 1.10-1.14, 2.00, 2.20-2.30, 2.50, 2.70, 3.00-3.21, 4.00-4.03, 4.50, 4.51, 5.00-5.10, 5.50, 6.00, 6.02, 6.50, 7.00-7.61, 8.00-8.60,
9.00-9.60, 10.00-10.60, 11.00-11.60, 12.00-12.70, 13.00-13.60, 14.00, 14.10, 14.20, 14.22, **14.23, 14.40, 14.42** (the last three since 1.9).

| Firmware | ELF loader | File Type |
|---|---|---|
| 1.00 to 13.60 | elfldr, any recent release | Should start; not tried |
| 14.00 to 14.22 | elfldr v0.28 or newer | 14.20 tested; the others should start |
| 14.23, 14.40, 14.42 | The one that comes with your jailbreak. elfldr's own release v0.28 does not know these versions | Should start from 1.9 on; not tried |

Whatever the firmware, send the small start test first (`filetype-test.elf`, see [Use](#use)). If nothing appears on the screen, the loader or the firmware
does not fit. Please report what you see, with the firmware version.

## Details

`filetype.elf` for a jailbroken PS5. It reads a file's header, says what the file really is,
whether its name fits, what opens or installs it, and which packages handle its type. It also shows whether elfldr is running and, under "All payload processes",
which of kstuff, nexHEN, etaHEN, ShadowMount+ and the web explorers are. It only reads files. The only things it writes are `launch.log`, `launch.old.log` and a small `running` mark beside them, and the icon for the Media bar
if you press its button. `filetype.elf` is all you need; nothing else has to be copied to the PS5.

**Ran on one PS5 with firmware 14.20, on 31 Dec 2026:**

| Version | Tried on the console |
|---|---|
| 1.1 | Start test, page, files, folder check, stop |
| 1.2 | Replacing 1.1: the question, No and Yes |
| 1.3 | Start test, page, file, folder check, stop |
| 1.4 | Start test, replacing 1.3, the page answers |
| Icon | Added by a separate program with the same code (8 seconds; firmware 14.20 needs the way through all apps); it opens the page |
| 1.5 | Replaced 1.4 and runs |
| 1.6, 1.7 | Each replaced the one before and runs; the layout was looked at on the TV. 1.7 lists kstuff and ShadowMount+ as running |
| 1.8 | Replaced 1.7 and runs; the table of packages came up, and its links open in the PS5's own browser. An open page loaded the new version by itself |
| 1.9 | Start test (8 checks passed) with the newer start-up code; starts, finds elfldr, and its page opens in the PS5's browser |

**Not tried on a console yet,** only on a PC: the button that adds the icon, showing nexHEN and etaHEN, the crash report, and the watchdog ending a hang. kstuff and ShadowMount+ happened to be loaded during these tests;
File Type does not use them, but it has not been run without them yet.

## Use

1. Jailbreak as usual, so that elfldr runs.
2. The first time, send the start test: `powershell -ExecutionPolicy Bypass -File send-filetype.ps1 <PS5 address> -Test`. It opens no
   page, takes about 4 seconds, shows "all 8 checks passed" on the PS5 and ends. Go on only if it passed. Close games before.
3. Send the ELF, either way:
   - `powershell -ExecutionPolicy Bypass -File send-filetype.ps1 <PS5 address>` (keeps `launch-pc.log` on the PC), or
   - UniversalPayloadSender, port 9021, file `filetype.elf`.
4. A message on the PS5 gives the address. Open `http://127.0.0.1:9797` in the PS5's browser, or
   `http://<PS5 address>:9797` on a PC or phone.
5. Choose a place, a folder, then a file. **Back** goes to the page before, **Up** to the folder above, **Home** to the first page; the path
   at the top has a link for each folder. "Check all files" checks a whole folder, 20 seconds at a time, with a Continue button.

**It needs nothing but elfldr**, which loads it. Files are chosen on its own page; no web explorer is needed. "All payload processes" on the first page lists
kstuff, nexHEN, etaHEN, ShadowMount+, PS5 Web File Manager, PS5 File Explorer and websrv while they run; none is needed. websrv 0.35 and older does not start on firmware 14.xx (its issue #60).

Anyone on your home network can open the page while it runs and see file names. The red "Stop File Type" at the top right of every page ends it.
Otherwise it waits in the background (about 4 MB, no work) until the console is switched off or jailbroken anew.

## The packages it names

Up to three for each type: programs for the PS5 first, then for a PC. All other types, such as system updates or game libraries, show
"No handler package found".

| File type | Packages |
|---|---|
| FFPKG, exFAT, FFPFSC image | [ShadowMount+](https://github.com/drakmor/ShadowMountPlus), [PS5 PKG Tool](https://github.com/pearlxcore/PS5PKGTool) (PC), [MkPFS](https://github.com/PSBrew/MkPFS) (PC) |
| FFPFS image | [ShadowMount+](https://github.com/drakmor/ShadowMountPlus), [Onix Hub](https://github.com/abasow/onix-hub), [MkPFS](https://github.com/PSBrew/MkPFS) (PC) |
| PS5 package (PKG) | [ShadowMount+](https://github.com/drakmor/ShadowMountPlus), [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [PS5 Download Manager](https://github.com/jpemendonca/PS5-Download-Manager) |
| PS4 package (PKG) | [ShadowMount+](https://github.com/drakmor/ShadowMountPlus), [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [PS4Mount](https://github.com/gasb07/ps4mount) |
| App folder | [ShadowMount+](https://github.com/drakmor/ShadowMountPlus), [MkPFS](https://github.com/PSBrew/MkPFS) (PC) |
| ELF payload | [Payload Manager](https://github.com/itsPLK/ps5-payload-manager), [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [elfldr](https://github.com/ps5-payload-dev/elfldr) |
| 7z, RAR, ZIP, tar, tar.gz | [WFM 7-Zip Helper](https://github.com/owendswang/wfm-7zip-helper), [PS5 Download Manager](https://github.com/jpemendonca/PS5-Download-Manager), [BFpilot](https://github.com/ItsBlurf/BFpilot) |
| gz, xz, bz2 | [WFM 7-Zip Helper](https://github.com/owendswang/wfm-7zip-helper), [BFpilot](https://github.com/ItsBlurf/BFpilot), [7-Zip](https://github.com/ip7z/7zip) (PC) |
| zst | [WFM 7-Zip Helper](https://github.com/owendswang/wfm-7zip-helper), [BFpilot](https://github.com/ItsBlurf/BFpilot), [Zstandard](https://github.com/meta/zstd) (PC) |
| lz4 | [LZ4](https://github.com/lz4/lz4) (PC) |
| ISO, JAR | [7-Zip](https://github.com/ip7z/7zip) (PC) |
| Text, JSON, XML, HTML, JS, scripts | [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [BFpilot](https://github.com/ItsBlurf/BFpilot) |
| `homebrew.js` | [websrv](https://github.com/ps5-payload-dev/websrv), [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [BFpilot](https://github.com/ItsBlurf/BFpilot) |
| Lua | [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [remote_lua_loader](https://github.com/n0llptr/remote_lua_loader), [BFpilot](https://github.com/ItsBlurf/BFpilot) |
| `autoload.txt` | [Payload Manager](https://github.com/itsPLK/ps5-payload-manager), [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [BFpilot](https://github.com/ItsBlurf/BFpilot) |
| param.sfo | [PS Multi Tools](https://github.com/SvenGDK/PS-Multi-Tools) (PC), [LibOrbisPkg](https://github.com/maxton/LibOrbisPkg) (PC), [sfo](https://github.com/hippie68/sfo) (PC) |
| GP4 project | [LibOrbisPkg](https://github.com/maxton/LibOrbisPkg) (PC) |
| PNG, JPG | [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [BFpilot](https://github.com/ItsBlurf/BFpilot), [GIMP](https://github.com/GNOME/gimp) (PC) |
| GIF, BMP, WebP | [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager), [GIMP](https://github.com/GNOME/gimp) (PC) |
| DDS | [GIMP](https://github.com/GNOME/gimp) (PC) |
| MP4, MKV | [VLC for PS5](https://github.com/ZiZc3/VLC), [PS Play](https://github.com/MounirHero/PS-Play), [VLC](https://github.com/videolan/vlc) (PC) |
| MP3, OGG, WAV | [VLC for PS5](https://github.com/ZiZc3/VLC), [VLC](https://github.com/videolan/vlc) (PC) |
| AT9 | [vgmstream](https://github.com/vgmstream/vgmstream) (PC) |
| SQLite, PDF, Office | [DB Browser for SQLite](https://github.com/sqlitebrowser/sqlitebrowser), [SumatraPDF](https://github.com/sumatrapdfreader/sumatrapdf), [LibreOffice](https://github.com/LibreOffice/core) (PC), one each |

These programs belong to their authors. They are only linked, not included, and File Type did not try them: the table comes from what each project's own
page said on 31 Dec 2026. Before you use one on the PS5, check that its page lists your firmware.

## An open page after an update

An open page asks every 5 seconds which version runs (`/ping`, not logged; not while the page is hidden). If another version took over, it loads
itself again in the same folder, but not while a path is being typed. If File Type is not running, it says so and goes on by itself when it is
back. A page that was opened by 1.5 or older cannot do this: reload it once by hand (triangle button).

## The icon in the Media bar

1. On the Home page press **Add icon to Media bar**. It takes about 10 seconds. The button is there only while the icon is missing. File Type
   goes by the icon's files in `/user/app/FTYP09797`: while they are there, the button is not shown.
2. The icon opens the page. **It cannot start `filetype.elf`**: a PS5 icon of this kind only opens an address. So `filetype.elf` has to run already.
   Let it start by itself after each jailbreak: open Payload Manager, upload `filetype.elf`, and add it to its Autoload list after elfldr.
   If the icon shows "cannot connect", `filetype.elf` is not running.
3. To remove the icon: Options button on it, Delete. It does not come back by itself.

The button writes `param.json` and `icon0.png` into `/user/app/FTYP09797/sce_sys` and asks the console's own installer to show them, as Payload
Manager does for its icon. On a firmware without the installer's call for a single app it asks it to go through all apps in `/user/app`, as
ShadowMount+ does from firmware 12 on. If the installer refuses, both files are taken away again. The installer's libraries are loaded only when the
button is pressed. If the installer hangs, the watchdog ends File Type after 80 seconds (30 while loading); start it again then. Only the page itself
can press the button, not another web site.

## Only one copy at a time

A new start looks for a running copy, by its page and in the process list. If there is one, it says which version runs and asks: on the
PS5's screen, on `http://<PS5 address>:9798`, and in the window of `send-filetype.ps1` (`-Replace` answers yes at once). No, or no answer
in 2 minutes: the running copy stays and the new one ends. Yes: the running copy is stopped the normal way (by a signal after 8 seconds, by
force after 25, only if it does not react), and the new one goes on when it is really gone. While the question is open the new one only waits
(about 4 MB).

## How it protects the console

- It runs as a process of its own. Apart from the icon button it changes no files, settings or other programs. It opens no devices.
- One start and one end (`src/life.c`): every normal end closes and frees everything, and the `END` line in the log counts what is left (0).
- A crash is logged and shown on the screen, then the program is gone. The system takes back what it held.
- A watchdog ends it when nothing moves for 30 seconds, for example a drive that does not answer, and says at which step.
- Limits: 5 s for a request, 20 s to send a page, 10 s to read a folder, 20 s per folder check, 4 MB per page, 2 MB of log per run.
- After rest mode, or when the network was gone, it opens its page's port again by itself.
- Not in its power: a drive that hangs inside the system can hold the process until the drive answers or is unplugged; and at the
  start the SDK sets the rights of this one process in the kernel, as every payload made with it does.

## When something goes wrong

| What you see | Where to look |
|---|---|
| It started, then crashed or misbehaved | `/data/filetype/launch.log` (else `/mnt/usb0/filetype/launch.log`). A `CRASH` line names the kind of crash, the place in the code and the file being checked |
| It never started | `launch-pc.log` from `send-filetype.ps1`. An ELF that is not loaded cannot write a log itself |
| The whole console crashed | The last lines of `launch.log`; the next start adds a line that the run before did not end by itself |

Send the log along when asking for a fix. It holds file names and the console's local address.

## Limits

- The table of packages is a fixed list (`src/packages.c`): a new or moved project needs an update of File Type.
- kstuff, nexHEN and etaHEN are found by their process names; File Type found no way to ask them for a version, so it says "Version not reported".
- elfldr tells no version number to anyone.
- `.ucp`: no public description of its header is known, so it is recognised by name only; the first bytes go into the log.
- `.js`, `.lua` and raw `.bin` payloads have no header. Scripts are recognised by their words; a raw `.bin` cannot be proved.
- `.ffpfs` / `.ffpfsc` follow the layout in MkPFS's source, and were tested only on made-up files, not on a real image.
- A package's header does not prove whether it is fake-signed (FPKG).
- `.zst`, `.rar` and `.7z`: the archive type is certain, but what is packed inside is not looked at.

## Building

`./build.sh <zig.exe> <ps5-payload-sdk folder>` in Git Bash, with zig 0.17.1 (ziglang.org) and ps5-payload-sdk
(github.com/ps5-payload-dev/sdk): release v0.50, with `target/lib/crt1.o` built from the SDK's source at commit `ca939c8` (folder `crt`), because v0.50 does not know
firmware 14.23, 14.40 and 14.42. `tests/check_elf.py` stops the build if the SDK is too old for them. The icon's source is `icon/icon0.svg`. The build also runs the tests, among them `tests/test_life.py`, which forces crashes, hangs, lack of memory, a full drive and slow connections. A new file type goes into `identify()` in `src/detect.c`, its advice into
`src/advice.c`, its packages into `src/packages.c`, a sample into `tests/make_samples.py`. Licence: GPLv3 or later, as the SDK.

## Credits

- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) and [elfldr](https://github.com/ps5-payload-dev/elfldr) by John Törnblom: the SDK this is
  built with, and the loader that starts it. The process list, its offsets and the message format come from elfldr.
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) by itsPLK, after [ftpsrv](https://github.com/ps5-payload-dev/ftpsrv) by John Törnblom:
  how to install an icon in the Media bar.
- [ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus) by drakmor: game image formats, its version API, and registering apps from firmware 12 on.
- [kstuff-ng](https://github.com/EchoStretch/kstuff-ng), [nexHEN](https://github.com/ItsJokerZz/nexHEN) and [etaHEN](https://github.com/etaHEN/etaHEN): the names of their processes.
- [MkPFS](https://github.com/PSBrew/MkPFS) by PSBrew: the PFS, FFPFS and FFPFSC layouts.
- [PS5 Web File Manager](https://github.com/owendswang/ps5-web-file-manager) by owendswang: the package (PKG) header, and the settings of a web icon.
- [PS5 Developer wiki](https://www.psdevwiki.com/ps5/): SELF and SLB2 headers. [FreeBSD](https://www.freebsd.org): UFS2 layout.
  [Microsoft](https://learn.microsoft.com/windows/win32/fileio/exfat-specification): the exFAT specification.
- [zig](https://ziglang.org): the compiler.

Licence texts and notices: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). PlayStation and PS5 are trademarks of Sony Interactive Entertainment;
this project has no connection with Sony.

## Licence

Copyright (C) 2026 hosantosh. Free software under the GNU General Public License, version 3 or later; see [LICENSE](LICENSE). It comes without any warranty.
This also covers the files that carry no notice of their own: `src/look.css`, `src/look.js`, `src/look.svg` and the files in `icon/`.

Built with assistance from Claude.
