/* PS5 File Type - which program opens or installs a file. GPLv3 or later. */
#include "env.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static void say(char *o, size_t cap, const char *fmt, ...) {
  size_t n = strlen(o); va_list a;
  if (n + 1 >= cap) return;
  va_start(a, fmt); vsnprintf(o + n, cap - n, fmt, a); va_end(a);
}
#define S(...) say(out, cap, __VA_ARGS__)

static void sm_state(const env_t *e, char *out, size_t cap) {
  if (!e->sm.pid) S("ShadowMount+ is not running now: load kstuff.elf, wait for its message, then shadowmountplus.elf.\n");
  else if (e->sm.compat == C_NO) S("Your ShadowMount+ %s is too old for this firmware: update it first.\n", e->sm.version);
  else S("ShadowMount+ %s is running%s.\n", e->sm.version, e->sm.compat == C_YES ? " and fits this firmware" : "");
}

static void inner(const result_t *r, char *out, size_t cap) {
  if (r->inner & IN_IMAGE) S("Copy the game image that comes out to /data/homebrew/ (or a USB drive's homebrew folder): ShadowMount+ mounts it.\n");
  if (r->inner & IN_PKG) S("Install the .pkg that comes out with ShadowMount+'s Installation page.\n");
  if (r->inner & IN_APP) S("Copy the unpacked app folder to /data/homebrew/<title id>/: ShadowMount+ registers it.\n");
  if (r->inner & IN_ELF) S("Send the .elf that comes out to elfldr (port 9021).\n");
}

void advise(const char *path, const result_t *r, const env_t *e, char *out, size_t cap) {
  char fw[24], need[24]; const char *base = path_base(path);
  int port = e->sm.port ? e->sm.port : 10101;
  out[0] = 0;
  switch (r->kind) {
  case K_FFPKG: case K_EXFAT: case K_FFPFS: case K_FFPFSC:
    S("Open with: ShadowMount+.\nCopy the image to /data/homebrew/ (or a USB drive's homebrew folder); it is mounted and shown on the home screen by itself. Do not unpack or \"install\" it.\n");
    sm_state(e, out, cap); S("On a PC: MkPFS makes and converts these images.\n"); break;
  case K_PFSC: S("This is only the inner, compressed part of an .ffpfsc. Make the image again with MkPFS on a PC.\n"); break;
  case K_UFS1: case K_DISK: S("ShadowMount+ cannot use this as it is. On a PC, take the game folder out of it and make an .ffpkg, .exfat (64 KB clusters) or .ffpfsc from it.\n"); break;
  case K_ISO: S("Not used by the PS5's homebrew tools directly. On a PC: burn it (a BD-J jailbreak disc) or open it with 7-Zip.\n"); break;
  case K_PKG5: case K_PKG5L: case K_PKG4:
    S("Install with: ShadowMount+, page http://<PS5 address>:%d, Installation. Or the PS5 Web File Manager's Install, or Settings > Debug Settings > Package Installer if you have it.\n", port);
    sm_state(e, out, cap);
    S("A fake-signed package (FPKG) also needs kstuff loaded, to install and each time it is started.\nOn a PC: PS5PKGTool shows what is in it.\n");
    if (r->kind == K_PKG4) S("It is a PS4 package: it runs in the PS5's PS4 mode, if the game works there.\n");
    break;
  case K_PUP: S("Do not open or install it. It is Sony's system update; installing it raises the firmware and ends the jailbreak. Delete it from USB drives you use with this console.\n"); break;
  case K_SELF_EXE: S("Not started on its own: it belongs in an app folder with sce_sys/param.json. Put the whole folder in /data/homebrew/<title id>/ and let ShadowMount+ register it.\n"); sm_state(e, out, cap); break;
  case K_SELF_LIB: S("A library that a game loads: keep it in the game's folder (often sce_module or fakelib). It cannot be opened or installed alone.\n"); break;
  case K_SELF_OTHER: S("A signed or encrypted system file. No homebrew tool opens it directly.\n"); break;
  case K_ELF_PAYLOAD:
    S("Run with: elfldr. Send the file to port 9021 of the PS5 (UniversalPayloadSender on a PC), or start it in the PS5 Web File Manager or Payload Manager.\nOnly if its release page lists firmware %s.\n", fw_text(e->fw, fw, sizeof fw));
    if (!e->elfldr.pid) S("elfldr was not found running now.\n");
    break;
  case K_ELF_OTHER: S("Not a payload that elfldr can start as it is. A decrypted eboot or library has to be made into an fSELF (the app dumper's FSELF setting does it).\n"); break;
  case K_ELF_LINUX: case K_EXE: S("For a PC, not for the PS5.\n"); break;
  case K_ZIP: case K_RAR: case K_7Z: case K_TARGZ: case K_TAR: case K_GZ: case K_ZST: case K_XZ: case K_BZ2: case K_LZ4:
    S("Unpack it first, on a PC: %s.\n", r->kind == K_RAR ? "WinRAR or 7-Zip" : r->kind == K_ZST ? "7-Zip ZS or \"zstd -d\"" : r->kind == K_LZ4 ? "7-Zip ZS or lz4" : "7-Zip");
    if (r->kind == K_ZIP || r->kind == K_RAR) S("Small ones can be unpacked on the console with the PS5 File Explorer or a similar web file manager.\n");
    S("If there are several parts (part1, .001 ...), put all in one folder and open the first.\n");
    inner(r, out, cap);
    if (!(r->inner & 47)) S("Then check the files that come out with this page.\n");
    break;
  case K_JAR: S("Java code for a Blu-ray disc (BD-J) or a PC. On the PS5 it only runs from a BD-J disc or a BD-J loader; open it on a PC with 7-Zip.\n"); break;
  case K_APK: S("For Android phones, not for the PS5.\n"); break;
  case K_PARAMJSON:
    S("Read it with any text editor (the PS5 Web File Manager has one). It belongs in the app's sce_sys folder.\n");
    if (r->need_fw && e->fw) S(r->need_fw > e->fw ? "This app wants system software %s, and the console has %s: it needs a backport.\n" : "The app wants system software %s; the console has %s, so that fits.\n", fw_text(r->need_fw, need, sizeof need), fw_text(e->fw, fw, sizeof fw));
    break;
  case K_SFO: S("Read it on a PC with a param.sfo viewer. It belongs in a PS4 app's sce_sys folder.\n"); break;
  case K_GP5: case K_GP4: S("A project for making a package on a PC: open it with the %s package builder. The console does not use it.\n", r->kind == K_GP5 ? "PS5" : "PS4"); break;
  case K_JS:
    S(!strcmp(base, "homebrew.js") ? "A start script for websrv: its folder goes into /data/homebrew/, then open http://<PS5 address>:8080.\nwebsrv 0.35 and older does not start on firmware 14.xx.\n" : "Read it with a text editor. It is a part of a web page or of an exploit host, and does nothing alone.\n"); break;
  case K_LUA: case K_LUAC: S("Runs only inside a program that reads Lua, such as a game with a Lua jailbreak loader (remote_lua_loader) or an emulator. %s\n", r->kind == K_LUA ? "Read it with a text editor." : "Compiled: a text editor cannot show it."); break;
  case K_AUTOLOAD: S("The list an autoloader follows. It has to lie next to the .elf files it names (folder ps5_autoloader on USB or in /data).\n"); break;
  case K_HTML: case K_XML: case K_JSON: case K_TEXT: case K_SCRIPT: S("Read it with a text editor or browser.\n"); break;
  case K_AT9: S("Game sound. On a PC: foobar2000 or VLC with an ATRAC9 (vgmstream) add-on; for homebrew, snd0.at9 in sce_sys is the home-screen music.\n"); break;
  case K_DDS: S("A texture. On a PC: GIMP, Paint.NET or XnView. The console uses it as an app's sce_sys picture.\n"); break;
  case K_PNG: case K_JPG: case K_GIF: case K_BMP: case K_WEBP: S("A picture: any viewer, also the PS5 browser.\n"); break;
  case K_WAV: case K_OGG: case K_MP3: case K_MP4: case K_MKV: case K_RIFF: S("Sound or video: VLC on a PC.\n"); break;
  case K_TROPHY4: case K_NPBIND: case K_UCP_NAME: S("A part of a game's sce_sys folder. Leave it there; nothing has to open it.\n"); break;
  case K_FONT: S("A font used by an app; nothing to install.\n"); break;
  case K_DUMPDONE: S("Nothing to open. It only marks that the file or folder of the same name was finished.\n"); break;
  case K_PDF: case K_OFFICE: case K_SQLITE: case K_CLASS: S("Open it on a PC.\n"); break;
  case K_FOLDER_APP: S("Copy the whole folder to /data/homebrew/<title id>/: ShadowMount+ registers it as it is. Or make an .ffpkg or .ffpfsc from it on a PC.\n"); sm_state(e, out, cap); break;
  case K_FOLDER: S("Open the folder and choose a file.\n"); break;
  case K_EMPTY: case K_ZEROS: S("Do not install it. Compare its size with the source and copy it again.\n"); break;
  case K_UNKNOWN: S("No program can be named. Check where it came from; its first bytes are in launch.log, so the type can be added in an update.\n"); break;
  }
}
