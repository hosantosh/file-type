/* PS5 File Type - the packages that handle each file type, at most 3, with the page of their source.
   What each can do is taken from its own page (31 Dec 2026); File Type did not try them. Order: programs for the PS5 first, then
   for a PC; the better known ones first. GPLv3 or later. */
#include "packages.h"
#include <string.h>

enum { P_NONE, P_SM, P_WFM, P_7ZH, P_PDM, P_BFP, P_PS4M, P_PLD, P_LDR, P_WSRV, P_ONIX, P_VLC5, P_PLAY, P_LUA, P_PKGT, P_MKPFS, P_PSMT, P_ORBIS, P_SFO, P_7Z, P_ZSTD, P_LZ4, P_VLC, P_VGM, P_GIMP, P_SQL, P_PDF, P_LO, P_COUNT };

static const struct { const char *name, *where, *repo; } pk[P_COUNT] = {
  [P_SM] = {"ShadowMount+", "PS5", "drakmor/ShadowMountPlus"},
  [P_WFM] = {"PS5 Web File Manager", "PS5", "owendswang/ps5-web-file-manager"},
  [P_7ZH] = {"WFM 7-Zip Helper, for PS5 Web File Manager", "PS5", "owendswang/wfm-7zip-helper"},
  [P_PDM] = {"PS5 Download Manager", "PS5", "jpemendonca/PS5-Download-Manager"},
  [P_BFP] = {"BFpilot", "PS5", "ItsBlurf/BFpilot"},
  [P_PS4M] = {"PS4Mount", "PS5", "gasb07/ps4mount"},
  [P_PLD] = {"Payload Manager", "PS5", "itsPLK/ps5-payload-manager"},
  [P_LDR] = {"elfldr", "PS5", "ps5-payload-dev/elfldr"},
  [P_WSRV] = {"websrv", "PS5", "ps5-payload-dev/websrv"},
  [P_ONIX] = {"Onix Hub", "PS5", "abasow/onix-hub"},
  [P_VLC5] = {"VLC for PS5", "PS5", "ZiZc3/VLC"},
  [P_PLAY] = {"PS Play", "PS5", "MounirHero/PS-Play"},
  [P_LUA] = {"remote_lua_loader", "PS5", "n0llptr/remote_lua_loader"},
  [P_PKGT] = {"PS5 PKG Tool", "PC", "pearlxcore/PS5PKGTool"},
  [P_MKPFS] = {"MkPFS", "PC", "PSBrew/MkPFS"},
  [P_PSMT] = {"PS Multi Tools", "PC", "SvenGDK/PS-Multi-Tools"},
  [P_ORBIS] = {"LibOrbisPkg (PkgEditor)", "PC", "maxton/LibOrbisPkg"},
  [P_SFO] = {"sfo", "PC", "hippie68/sfo"},
  [P_7Z] = {"7-Zip", "PC", "ip7z/7zip"},
  [P_ZSTD] = {"Zstandard", "PC", "meta/zstd"},
  [P_LZ4] = {"LZ4", "PC", "lz4/lz4"},
  [P_VLC] = {"VLC", "PC", "videolan/vlc"},
  [P_VGM] = {"vgmstream", "PC", "vgmstream/vgmstream"},
  [P_GIMP] = {"GIMP", "PC", "GNOME/gimp"},
  [P_SQL] = {"DB Browser for SQLite", "PC", "sqlitebrowser/sqlitebrowser"},
  [P_PDF] = {"SumatraPDF", "PC", "sumatrapdfreader/sumatrapdf"},
  [P_LO] = {"LibreOffice", "PC", "LibreOffice/core"},
};

int packages(const char *path, const result_t *r, package_t out[PACKAGES_MAX]) {
  int n = 0;
#define P(id, text) (n < PACKAGES_MAX ? (void)(out[n++] = (package_t){pk[id].name, pk[id].where, pk[id].repo, text}) : (void)0)
  switch (r->kind) {
  case K_FFPKG: case K_EXFAT: case K_FFPFSC: P(P_SM, "Mounts it and shows the game"); P(P_PKGT, "Reads and converts it"); P(P_MKPFS, "Packs it into an .ffpfsc, or unpacks one"); break;
  case K_FFPFS: P(P_SM, "Mounts it and shows the game"); P(P_ONIX, "Unpacks and converts it"); P(P_MKPFS, "Makes, checks and unpacks it"); break;
  case K_PFSC: P(P_MKPFS, "Makes the whole .ffpfsc again"); break;
  case K_PKG5: case K_PKG5L: P(P_SM, "Installs it"); P(P_WFM, "Shows what it is and installs it"); P(P_PDM, "Installs it"); break;
  case K_PKG4: P(P_SM, "Installs it"); P(P_WFM, "Shows what it is and installs it"); P(P_PS4M, "Plays a fake-signed PS4 package from USB, not installed"); break;
  case K_SELF_EXE: P(P_SM, "Registers the app folder it belongs in"); break;
  case K_FOLDER_APP: P(P_SM, "Registers the folder as it is"); P(P_MKPFS, "Makes an image from the folder"); break;
  case K_ELF_PAYLOAD: P(P_PLD, "Starts it, also after each jailbreak"); P(P_WFM, "Sends it to the ELF loader"); P(P_LDR, "Loads what is sent to port 9021"); break;
  case K_ZIP: case K_RAR: case K_7Z: P(P_7ZH, "Unpacks it, also in parts or with a password"); P(P_PDM, "Unpacks it, also in parts or with a password"); P(P_BFP, "Unpacks it, also in parts"); break;
  case K_TAR: case K_TARGZ: P(P_7ZH, "Unpacks it"); P(P_PDM, "Unpacks it"); P(P_BFP, "Unpacks it"); break;
  case K_GZ: case K_XZ: case K_BZ2: P(P_7ZH, "Unpacks it"); P(P_BFP, "Unpacks it"); P(P_7Z, "Unpacks it"); break;
  case K_ZST: P(P_7ZH, "Unpacks it"); P(P_BFP, "Unpacks it"); P(P_ZSTD, "Unpacks it: zstd -d"); break;
  case K_LZ4: P(P_LZ4, "Unpacks it: lz4 -d"); break;
  case K_JAR: case K_ISO: P(P_7Z, "Shows and unpacks what is in it"); break;
  case K_SFO: P(P_PSMT, "Shows and edits it"); P(P_ORBIS, "Shows and edits it"); P(P_SFO, "Shows and edits it, as a command"); break;
  case K_GP4: P(P_ORBIS, "Edits the project and builds the package"); break;
  case K_AUTOLOAD: P(P_PLD, "Keeps its own list of payloads to start"); P(P_WFM, "Edits it as text"); P(P_BFP, "Edits it as text"); break;
  case K_LUA: P(P_WFM, "Edits it as text"); P(P_LUA, "Runs Lua scripts inside certain games"); P(P_BFP, "Edits it as text"); break;
  case K_JS: if (!strcmp(path_base(path), "homebrew.js")) P(P_WSRV, "Starts the homebrew it belongs to"); P(P_WFM, "Edits it as text"); P(P_BFP, "Edits it as text"); break;
  case K_PARAMJSON: case K_JSON: case K_XML: case K_HTML: case K_SCRIPT: case K_TEXT: P(P_WFM, "Edits it as text"); P(P_BFP, "Edits it as text"); break;
  case K_PNG: case K_JPG: P(P_WFM, "Shows it"); P(P_BFP, "Shows it"); P(P_GIMP, "Shows and edits it"); break;
  case K_GIF: case K_BMP: case K_WEBP: P(P_WFM, "Shows it"); P(P_GIMP, "Shows and edits it"); break;
  case K_DDS: P(P_GIMP, "Shows and edits it"); break;
  case K_MP4: case K_MKV: P(P_VLC5, "Plays it"); P(P_PLAY, "Plays it"); P(P_VLC, "Plays it"); break;
  case K_MP3: case K_OGG: case K_WAV: P(P_VLC5, "Plays it"); P(P_VLC, "Plays it"); break;
  case K_AT9: P(P_VGM, "Plays it, or turns it into WAV"); break;
  case K_SQLITE: P(P_SQL, "Shows and edits it"); break;
  case K_PDF: P(P_PDF, "Shows it"); break;
  case K_OFFICE: P(P_LO, "Shows and edits it"); break;
  /* nothing handles these on their own, or nothing should */
  case K_UNKNOWN: case K_EMPTY: case K_ZEROS: case K_FOLDER: case K_UFS1: case K_DISK: case K_PUP: case K_SELF_LIB: case K_SELF_OTHER: case K_ELF_OTHER: case K_ELF_LINUX:
  case K_APK: case K_GP5: case K_LUAC: case K_RIFF: case K_TROPHY4: case K_NPBIND: case K_FONT: case K_EXE: case K_CLASS: case K_DUMPDONE: case K_UCP_NAME: break;
  }
  return n;
}
