# PS5 File Type 1.8 (31 Dec 2026)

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

It is made for personal use with your own files and has been run on one console, with firmware 14.20. It does not jailbreak anything, and it does not
unpack, decrypt or install files.

## What you need

| | |
|---|---|
| **Console** | A jailbroken PS5. **Tested firmware: 14.20 only.** Other versions may work, but nobody has tried |
| **ELF loader (required)** | [elfldr](https://github.com/ps5-payload-dev/elfldr) listening on **port 9021**; v0.28 or newer for firmware 14.xx. Another loader has to give the program the same kernel access as elfldr; none was tested |
| **To send it** | `send-filetype.ps1` (Windows PowerShell), any payload sender, or [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) on the console |
| **Ports it uses** | 9797 for its page; 9798 only while it asks whether to replace a running copy |

Nothing else has to be loaded.

None of these programs is included here. Please get them from their own pages.

## Details

`filetype.elf` for a jailbroken PS5 (made for firmware 14.20). It reads a file's header, says what the file really is,
whether its name fits, and what opens or installs it. It also shows whether elfldr is running and, under "All payload processes",
which of kstuff, nexHEN, etaHEN, ShadowMount+ and the web explorers are. It only reads files. The only things it writes are `launch.log`, `launch.old.log` and a small `running` mark beside them, and the icon for the Media bar
if you press its button. `filetype.elf` is all you need; nothing else has to be copied to the PS5.

**Ran on a PS5 with firmware 14.20 on 31 Dec 2026:** start test, page, files, folder check and stop (1.1); 1.2 asking, No, Yes and
replacing 1.1; 1.3 start test, page, file, folder check and stop. 1.4: start test, replacing 1.3, and its page answers. The icon was added on 31 Dec 2026
by a separate program with the same code (8 seconds; firmware 14.20 needs the way through all apps), and it opens the page. 1.5 replaced 1.4 and runs;
its icon button was not pressed there yet. 1.6 replaced 1.5, runs, and its layout was looked at on
the TV; the page's self-reload was only tested on a PC. 1.7 replaced 1.6, runs,
lists kstuff and ShadowMount+ as running, and its layout was looked at on the TV; nexHEN and etaHEN were only tried on a PC, with made-up processes. 1.8 replaced 1.7 and runs, and its table of packages came up for a picture; the links in it were not opened in the PS5's own browser yet. Not yet tried on a console: the crash report and the hang watchdog ending the program.
kstuff and ShadowMount+ happened to be loaded during these tests; File Type does not use them, but it has not been run without them yet.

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

- The table of packages is a fixed list (`src/packages.c`, 31 Dec 2026), made from what each project's own page says. File Type did not try those programs,
  and does not look for newer ones. They are only linked, not included. If none is known, it says "No handler package found".
- kstuff, nexHEN and etaHEN are found by their process names; File Type found no way to ask them for a version, so it says "Version not reported".
- elfldr tells no version number to anyone. Firmware 14.xx needs v0.28 or newer, so a running one is at least that, or patched.
- `.ucp`: no public description of its header is known, so it is recognised by name only; the first bytes go into the log.
- `.js`, `.lua` and raw `.bin` payloads have no header. Scripts are recognised by their words; a raw `.bin` cannot be proved.
- `.ffpfs` / `.ffpfsc` follow the layout in MkPFS's source, and were tested only on made-up files, not on a real image.
- A package's header does not prove whether it is fake-signed (FPKG).
- `.zst`, `.rar` and `.7z`: the archive type is certain, but what is packed inside is not looked at.

## Building

`./build.sh <zig.exe> <ps5-payload-sdk folder>` in Git Bash, with zig 0.17.1 (ziglang.org) and ps5-payload-sdk v0.50
(github.com/ps5-payload-dev/sdk). The icon's source is `icon/icon0.svg`. The build also runs the tests, among them `tests/test_life.py`, which forces crashes, hangs, lack of memory, a full drive and slow connections. A new file type goes into `identify()` in `src/detect.c`, its advice into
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

Built with assistance from Claude.
