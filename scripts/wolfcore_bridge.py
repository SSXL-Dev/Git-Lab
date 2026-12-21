#!/usr/bin/env python3
"""Adds the launcher bridge to an engine's qcommon/common.c (Linux and Windows builds).

The bridge lets the launcher's "Servers" button work on a desktop, like the Servers button of the Android app:
  - when the environment variable WOLFCORE_BRIDGE names a folder, the engine writes the word "menu" or "game" to
    <folder>/state (menu = the main menu or the pause menu is open) whenever it changes;
  - it runs "connect <address>" when <folder>/cmd holds that line (nothing else is ever run).
Without the variable nothing happens. The original file is kept as common.c.orig so a failed build can be redone without it.

usage: wolfcore_bridge.py <path to code/qcommon/common.c> <path to the client source folder>
Com_Frame() is split in two: the new Com_Frame() runs the bridge and then the original body (now Com_Frame_WC).
Exit code 0 = patched, 2 = skipped (patch point not found); the build goes on either way.
"""
import os, re, shutil, sys

BRIDGE = r'''
#ifndef DEDICATED
/* WolfCore bridge: tells the launcher when a menu is open and runs one "connect" line from it (see scripts/wolfcore_bridge.py) */
extern int Key_GetCatcher( void );
static void WC_Bridge( void ) {
	static int tick = 0, last = -1, inited = 0;
	static char dir[400];
	char path[460], line[200], *p;
	FILE *f;
	int state;

	if ( !inited ) {
		const char *e = getenv( "WOLFCORE_BRIDGE" );
		inited = 1;
		dir[0] = 0;
		if ( e && strlen( e ) < sizeof( dir ) ) {
			strcpy( dir, e );
		}
	}
	if ( !dir[0] ) {
		return;
	}
	if ( ++tick < 12 ) {
		return;
	}
	tick = 0;

	state = ( ( Key_GetCatcher() & 2 ) && !( Key_GetCatcher() & 1 ) ) ? 1 : 0;
	if ( state != last ) {
		Com_sprintf( path, sizeof( path ), "%s/state", dir );
		f = fopen( path, "w" );
		if ( f ) {
			fputs( state ? "menu" : "game", f );
			fclose( f );
			last = state;
		}
	}

	Com_sprintf( path, sizeof( path ), "%s/cmd", dir );
	f = fopen( path, "r" );
	if ( f ) {
		line[0] = 0;
		if ( fgets( line, sizeof( line ), f ) ) {
			fclose( f );
			remove( path );
			for ( p = line; *p; p++ ) {
				if ( *p == '\r' || *p == '\n' ) {
					*p = 0;
					break;
				}
			}
			if ( !strncmp( line, "connect ", 8 ) ) {
				for ( p = line + 8; *p; p++ ) {
					if ( !( ( *p >= '0' && *p <= '9' ) || ( *p >= 'a' && *p <= 'z' ) || ( *p >= 'A' && *p <= 'Z' )
							|| *p == '.' || *p == ':' || *p == '-' || *p == '_' || *p == '[' || *p == ']' ) ) {
						return;
					}
				}
				Cbuf_AddText( line );
				Cbuf_AddText( "\n" );
			}
		} else {
			fclose( f );
			remove( path );
		}
	}
}
#endif

/* Com_Frame() keeps its body under another name, so the bridge runs before it without touching its variables */
static void Com_Frame_WC( void );
void Com_Frame( void ) {
#ifndef DEDICATED
	WC_Bridge();
#endif
	Com_Frame_WC();
}

'''


def main():
    common, client = sys.argv[1], sys.argv[2]
    src = open(common, encoding="latin-1", newline="").read()
    if "WC_Bridge" in src:
        print("bridge already in", common)
        return 0
    # the engine must have Key_GetCatcher() with this signature, otherwise the patch would not link
    found = False
    for root, _d, files in os.walk(client):
        for n in files:
            if n.endswith(".c"):
                t = open(os.path.join(root, n), encoding="latin-1").read()
                if re.search(r"^int\s+Key_GetCatcher\s*\(\s*void\s*\)", t, re.M):
                    found = True
    if not found:
        print("::warning::bridge skipped: Key_GetCatcher() not found in", client)
        return 2
    m = re.search(r"^void\s+Com_Frame\s*\(\s*void\s*\)\s*\{", src, re.M)
    if not m:
        print("::warning::bridge skipped: Com_Frame() not found in", common)
        return 2
    nl = "\r\n" if "\r\n" in src else "\n"
    block = BRIDGE.lstrip("\n").replace("\n", nl)
    out = src[:m.start()] + block + "static void Com_Frame_WC( void ) {" + src[m.end():]
    shutil.copyfile(common, common + ".orig")
    open(common, "w", encoding="latin-1", newline="").write(out)
    print("bridge added to", common)
    return 0


if __name__ == "__main__":
    sys.exit(main())
