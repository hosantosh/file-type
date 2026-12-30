# PS5 File Type 1.0 (30 Dec 2026)

`filetype.elf` for a jailbroken PS5 (made for firmware 14.20). It reads a file's header, says what the file really is,
whether its name fits, and what opens or installs it. It also shows whether elfldr, ShadowMount+ and a web explorer are
running. It only reads files. The only things it writes are `launch.log` and a small `running` mark beside it.

**Not yet run on a console.** The detector and the pages were tested on a PC.

## Use

1. Jailbreak as usual, so that elfldr runs.
2. Send the ELF, either way:
   - `powershell -ExecutionPolicy Bypass -File send-filetype.ps1 <PS5 address>` (keeps `launch-pc.log` on the PC), or
   - UniversalPayloadSender, port 9021, file `FileType\filetype.elf`.
3. A message on the PS5 gives the address. Open `http://127.0.0.1:9797` in the PS5's browser, or
   `http://<PS5 address>:9797` on a PC or phone.
4. Choose a folder, then a file. "Check all files here" checks a whole folder.

**Choosing the file in a web explorer (websrv):** copy the folder `FileType` to `/data/homebrew/`, open websrv
(`http://<PS5 address>:8080`), start **File Type** and pick the file. The PS5 Web File Manager and PS5 File Explorer have no
way to pass a marked file to another program: choose it on this ELF's page, or paste its path there.

Anyone on your home network can open the page while it runs and see file names. "Stop this program" ends it.

## When something goes wrong

| What you see | Where to look |
|---|---|
| It started, then crashed or misbehaved | `/data/filetype/launch.log` (else `/mnt/usb0/filetype/launch.log`). A `CRASH` line names the kind of crash, the place in the code and the file being checked |
| It never started | `launch-pc.log` from `send-filetype.ps1`. An ELF that is not loaded cannot write a log itself |
| The whole console crashed | The last lines of `launch.log`; the next start adds a line that the run before did not end by itself |

Send the log along when asking for a fix. It holds file names and the console's local address.

## Limits

- elfldr tells no version number to anyone. Firmware 14.xx needs v0.28 or newer, so a running one is at least that, or patched.
- `.ucp`: no public description of its header is known, so it is recognised by name only; the first bytes go into the log.
- `.js`, `.lua` and raw `.bin` payloads have no header. Scripts are recognised by their words; a raw `.bin` cannot be proved.
- `.ffpfs` / `.ffpfsc` follow the layout in MkPFS's source, and were tested only on made-up files, not on a real image.
- A package's header does not prove whether it is fake-signed (FPKG).
- `.zst`, `.rar` and `.7z`: the archive type is certain, but what is packed inside is not looked at.

## Building

`./build.sh <zig.exe> <ps5-payload-sdk folder>` in Git Bash, with zig 0.17.1 (ziglang.org) and ps5-payload-sdk v0.50
(github.com/ps5-payload-dev/sdk). It also runs the tests. A new file type goes into `identify()` in `src/detect.c`, its advice into
`src/advice.c`, a sample into `tests/make_samples.py`. Licence: GPLv3 or later, as the SDK.
