#!/usr/bin/env python3
"""Fixes of the game code that every platform needs (Android, Linux, Windows).

usage: fix_engine.py <engine-source-root>   (the folder that contains code/)
"""
import os, re, shutil, sys

engine = os.path.abspath(sys.argv[1])


def edit(path, old, new):
    p = os.path.join(engine, path)
    src = open(p, encoding="latin-1").read()
    src, n = re.subn(old, lambda m: new, src, count=1, flags=re.M)
    if n != 1:
        sys.exit("%s: patch point not found" % path)
    open(p, "w", encoding="latin-1").write(src)


# "G_Alloc: failed on allocation of 1025728 bytes": on 64-bit every character model takes about 1 MB of the game
# memory pool, and up to 32 of them can be loaded. The pool was 4 MB (SP, MP) or 12 MB (co-op).
edit("code/game/g_mem.c", r"^#define POOLSIZE\s+\(.*?\* 1024 \)", "#define POOLSIZE    ( 65536 * 1024 )")

# one line in engine.log that tells whether a build has the bigger pool
edit("code/game/g_mem.c", r"^void G_InitMemory\( void \) \{",
     'void G_InitMemory( void ) {\n\tG_Printf( "WolfCore game memory: %i MB\\n", POOLSIZE / ( 1024 * 1024 ) );')

# rtcwcoop: the weapon fire sound and the brass only play in the GT_COOP_CLASSES game type, so in normal co-op the
# guns are silent. Only rtcwcoop has this line.
cg = os.path.join(engine, "code/cgame/cg_weapons.c")
if "cg_gameType.integer == GT_COOP_CLASSES ) {" in open(cg, encoding="latin-1").read():
    edit("code/cgame/cg_weapons.c",
         r"if \( !\( cent->currentState\.eFlags & EF_ZOOMING \) && cg_gameType\.integer == GT_COOP_CLASSES \) \{",
         "if ( !( cent->currentState.eFlags & EF_ZOOMING ) ) {")

# Desktop (multiplayer and co-op): the servers menu drawn by the engine itself, F10 (scripts/desktop/wc_menu.c).
def read(path):
    return open(os.path.join(engine, path), encoding="latin-1").read()


if '"iowolfsp"' not in read("code/qcommon/q_shared.h"):
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "desktop")
    coop = 0 if "void CL_startSingleplayer_f" in read("code/client/cl_main.c") else 1
    with open(os.path.join(engine, "code/client/wc_menu.c"), "w", encoding="latin-1") as out:
        out.write("#define WC_COOP %d\n" % coop + open(os.path.join(here, "wc_menu.c"), encoding="latin-1").read())
    shutil.copy(os.path.join(here, "wc_font.h"), os.path.join(engine, "code/client"))
    edit("Makefile", r"^  \$\(B\)/client/cl_main\.o \\$", "  $(B)/client/cl_main.o \\\n  $(B)/client/wc_menu.o \\")

    def hook(path, function, line, declaration):
        edit(path, r"^%s ?\([^)]*\) ?\{" % function,
             "#ifndef __ANDROID__\n%s\n#endif\n%s {\n#ifndef __ANDROID__\n\t%s\n#endif"
             % (declaration, re.search(r"^%s ?\([^)]*\)" % function, read(path), re.M).group(0), line))

    hook("code/client/cl_keys.c", "void CL_KeyEvent", "if ( WC_MenuKey( key, down ) ) return;",
         "qboolean WC_MenuKey( int key, qboolean down );")
    hook("code/client/cl_keys.c", "void CL_CharEvent", "if ( WC_MenuChar( key ) ) return;", "qboolean WC_MenuChar( int ch );")
    hook("code/client/cl_input.c", "void CL_MouseEvent", "if ( WC_MenuMouse( dx, dy ) ) return;",
         "qboolean WC_MenuMouse( int dx, int dy );")
    edit("code/client/cl_scrn.c", r"^\t\tif \( com_speeds->integer \) \{\n\t\t\tre\.EndFrame",
         "#ifndef __ANDROID__\n\t\t{ void WC_MenuDraw( void ); WC_MenuDraw( ); }\n#endif\n"
         "\t\tif ( com_speeds->integer ) {\n\t\t\tre.EndFrame")
    edit("code/client/cl_main.c", r'^\tCmd_AddCommand ?\( ?"localservers", CL_LocalServers_f ?\);',
         '\tCmd_AddCommand( "localservers", CL_LocalServers_f );\n'
         '#ifndef __ANDROID__\n\t{ void WC_Menu_f( void ); void WC_Join_f( void );\n'
         '\t  Cmd_AddCommand( "wcmenu", WC_Menu_f ); Cmd_AddCommand( "wcjoin", WC_Join_f ); }\n#endif')

# "Single player" / "Multiplayer" in a game's own menu: the other game is started by whoever started this one
# (the launcher, or the Android app), with the right folders and settings. It is told through WC_SWITCHFILE.
for name, target in (("CL_startMultiplayer_f", "mp"), ("CL_startSingleplayer_f", "sp")):
    if "void %s( void ) {" % name in read("code/client/cl_main.c"):
        edit("code/client/cl_main.c", r"^void %s\( void \) \{\n\tchar binName\[MAX_OSPATH\];" % name,
             """void %s( void ) {
\tchar binName[MAX_OSPATH];
\tconst char *wcs = getenv( "WC_SWITCHFILE" );
\tFILE *wcf = wcs ? fopen( wcs, "w" ) : NULL;

\tif ( wcf ) {
\t\tfputs( "%s", wcf );
\t\tfclose( wcf );
\t\tCbuf_AddText( "quit\\n" );
\t\treturn;
\t}""" % (name, target))

# Desktop: an engine opened by itself (double-click) hands over to the launcher next to it, which starts it with
# the right folders and settings.
edit("code/sys/sys_main.c", r"^\tSys_ParseArgs\( argc, argv \);", """#if !defined( __ANDROID__ ) && ( defined( _WIN32 ) || defined( __linux__ ) )
\tif ( argc <= 1 ) WC_OpenLauncher( );
#endif
\tSys_ParseArgs( argc, argv );""")
edit("code/sys/sys_main.c", r"^int main\( int argc, char \*\*argv \)", """#if !defined( __ANDROID__ ) && ( defined( _WIN32 ) || defined( __linux__ ) )
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif
static void WC_OpenLauncher( void ) {
\tchar dir[4096], launcher[4200];
\tconst char *game;
\tchar *name;
#ifdef _WIN32
\tsnprintf( dir, sizeof( dir ), "%s", _pgmptr );
\tname = strrchr( dir, '\\\\' );
#else
\tssize_t len = readlink( "/proc/self/exe", dir, sizeof( dir ) - 1 );
\tif ( len <= 0 ) return;
\tdir[len] = 0;
\tname = strrchr( dir, '/' );
#endif
\tif ( !name ) return;
\t*name++ = 0;
\tQ_strlwr( name );
\tgame = strstr( name, "coop" ) ? "coop" : strstr( name, "wolfmp" ) ? "mp" : "sp";
#ifdef _WIN32
\tsnprintf( launcher, sizeof( launcher ), "%s\\\\WolfCore-Engine.exe", dir );
\tif ( _spawnl( _P_NOWAIT, launcher, "WolfCore-Engine", game, NULL ) != -1 ) exit( 0 );
#else
\tsnprintf( launcher, sizeof( launcher ), "%s/WolfCore-Engine", dir );
\texecl( launcher, "WolfCore-Engine", game, (char *)NULL );
#endif
}
#endif

int main( int argc, char **argv )""")

# The launcher hands console commands to the running game through a file (Android gets this from patch_engine.py).
common = os.path.join(engine, "code/qcommon/common.c")
if "WC_PollCmdFile" not in open(common, encoding="latin-1").read():
    edit("code/qcommon/common.c", r"^void Com_Frame\( void \) \{", """static void WC_PollCmdFile( void ) {
\tstatic int tick;
\tconst char *path = getenv( "WC_CMDFILE" );
\tchar buf[1024];
\tsize_t n;
\tFILE *f;
\tif ( !path || ( ++tick & 7 ) || !( f = fopen( path, "rb" ) ) ) {
\t\treturn;
\t}
\tn = fread( buf, 1, sizeof( buf ) - 2, f );
\tfclose( f );
\tremove( path );
\tbuf[n] = 0;
\tCbuf_AddText( buf );
\tCbuf_AddText( "\\n" );
}

void Com_Frame( void ) {
\tWC_PollCmdFile( );""")
