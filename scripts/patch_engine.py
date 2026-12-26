#!/usr/bin/env python3
"""Engine patches shared by every engine (coop, single player, multiplayer).

usage: patch_engine.py <engine-source-root>   (the folder that contains code/)
"""
import os, re, sys

engine = os.path.abspath(sys.argv[1])

# 5. quit crash: exit() runs static destructors of the sound/GL libraries and faults
#    ("pthread_mutex_lock called on a destroyed mutex"). Everything is shut down by then, so _exit().
sm = os.path.join(engine, "code/sys/sys_main.c")
src = open(sm).read()
old = "\tSys_PlatformExit( );\n\n\texit( exitCode );"
if old not in src:
    sys.exit("sys_main.c patch point not found")
open(sm, "w").write(src.replace(old, "\tSys_PlatformExit( );\n\n\t{ extern void _exit( int ); const char *wcf = getenv( \"WC_RUNFLAG\" ); if ( wcf && exitCode == 0 ) remove( wcf ); _exit( exitCode ); }", 1))

# 6. touch menus: the SDL mouse is always relative, which made menus behave like a touchpad.
#    The app sends the finger position (pixels); the engine thread puts the menu cursor exactly there.
cli = os.path.join(engine, "code/client/cl_input.c")
src = open(cli).read()
src += """

/* WolfCore: absolute menu cursor from the touch screen */
static volatile long long wc_abs_pack;            /* bit 63 set = pending; x,y,w,h as 4 x 15 bits */
void CL_WolfCoreUiMouse( int px, int py, int vw, int vh ) {
	long long v = ( 1LL << 62 ) | ( (long long)( px & 0x7FFF ) << 45 ) | ( (long long)( py & 0x7FFF ) << 30 )
		| ( (long long)( vw & 0x7FFF ) << 15 ) | (long long)( vh & 0x7FFF );
	__atomic_store_n( &wc_abs_pack, v, __ATOMIC_SEQ_CST );
}
int CL_WolfCoreIsActive( void ) { return clc.state == CA_ACTIVE; }
/* stats[2] is STAT_ARMOR in all three games (bg_public.h, not included by the client); -1 = not in a map */
int CL_WolfCoreArmor( void ) { return clc.state == CA_ACTIVE ? cl.snap.ps.stats[2] : -1; }
/* 1 while a video or an in-game camera cutscene plays: the app shows only its Skip button then */
int CL_WolfCoreScene( void ) {
	if ( clc.state == CA_CINEMATIC ) return Key_GetCatcher() == 0;
WC_CAMERA_SCENE
	return 0;
}
/* 1 while joining or downloading from a server: the app shows its Cancel button (not for a game hosted here) */
int CL_WolfCoreBusy( void ) {
	return clc.state >= CA_CONNECTING && clc.state < CA_ACTIVE && !com_sv_running->integer;
}
/* What the weapon button can do now: 0 nothing (hidden), 1 the scope, 2 silencer / second pistol.
   The numbers are read from this engine's bg_public.h. */
static int wcHas( int weapon ) { return ( cl.snap.ps.weapons[weapon / 32] >> ( weapon % 32 ) ) & 1; }
int CL_WolfCoreWeapon( void ) {
	if ( clc.state != CA_ACTIVE ) return 0;
	switch ( cl.snap.ps.weapon ) {
WC_WEAPON_CASES
	}
	return 0;
}
void CL_WolfCoreApplyUiMouse( void ) {
	int tx, ty, px, py, vw, vh;
	long long v = __atomic_exchange_n( &wc_abs_pack, 0, __ATOMIC_SEQ_CST );
	if ( !( v >> 62 ) ) return;
	px = (int)( ( v >> 45 ) & 0x7FFF ); py = (int)( ( v >> 30 ) & 0x7FFF );
	vw = (int)( ( v >> 15 ) & 0x7FFF ); vh = (int)( v & 0x7FFF );
	if ( !uivm || !( Key_GetCatcher() & KEYCATCH_UI ) || ( Key_GetCatcher() & KEYCATCH_CONSOLE ) ) return;
	if ( vw <= 0 || vh <= 0 ) return;
	if ( Cvar_VariableIntegerValue( "cg_fixedAspect" ) && vw * 480 > vh * 640 ) {
		/* widescreen fix / 4:3: the menu is drawn centered, 4:3 wide */
		int menuW = vh * 640 / 480;
		tx = ( px - ( vw - menuW ) / 2 ) * 640 / menuW;
		if ( tx < 0 ) tx = 0;
		if ( tx > 640 ) tx = 640;
	} else {
		tx = px * 640 / vw;
	}
	ty = py * 480 / vh;
	VM_Call( uivm, UI_MOUSE_EVENT, -2000, -2000 );   /* clamp to the corner, then move to the target */
	VM_Call( uivm, UI_MOUSE_EVENT, tx, ty );
}
"""
# the scoped weapons have different numbers in multiplayer: take them from this engine's weapon list
src_bg = open(os.path.join(engine, "code/game/bg_public.h"), errors="replace").read()
src_bg = re.sub(r"//[^\n]*|/\*.*?\*/", "", src_bg, flags=re.S)
weapons = re.findall(r"\bWP_\w+", src_bg[src_bg.index("WP_NONE"):src_bg.index("WP_NUM_WEAPONS")])
cases = ""
# (weapon, what the button turns it into, kind): shown only if the player owns that; the other way round always
for base, alt, kind in (("WP_LUGER", "WP_SILENCER", 2), ("WP_COLT", "WP_AKIMBO", 2), ("WP_MAUSER", "WP_SNIPERRIFLE", 1),
                        ("WP_GARAND", "WP_SNOOPERSCOPE", 1), ("WP_FG42", "WP_FG42SCOPE", 1)):
    cases += "\tcase %d: return wcHas( %d ) ? %d : 0;\t/* %s */\n" % (weapons.index(base), weapons.index(alt), kind, base)
    cases += "\tcase %d: return %d;\t\t\t/* %s */\n" % (weapons.index(alt), kind, alt)
src = src.replace("WC_WEAPON_CASES", cases.rstrip("\n"))
camera = "cameraMode;" in open(os.path.join(engine, "code/client/client.h"), errors="replace").read()
src = src.replace("WC_CAMERA_SCENE", "\tif ( clc.state == CA_ACTIVE && cl.cameraMode ) return Key_GetCatcher() == 0;" if camera else "")
open(cli, "w").write(src)
inp = os.path.join(engine, "code/sdl/sdl_input.c")
src = open(inp).read()
old = "void IN_Frame( void )\n{\n\tqboolean loading;\n\n\tIN_JoyMove( );"
if old not in src:
    sys.exit("sdl_input.c patch point not found")
src = src.replace(old, "extern void CL_WolfCoreApplyUiMouse( void );\nvoid IN_Frame( void )\n{\n\tqboolean loading;\n\n\tCL_WolfCoreApplyUiMouse( );\n\tIN_JoyMove( );", 1)
open(inp, "w").write(src)

# 8. crash report: on SIGSEGV print the fault address and a backtrace (library + offset) to the log
sm = os.path.join(engine, "code/sys/sys_main.c")
src = open(sm).read()
anchor = "/*\n=================\nmain\n=================\n*/\nint main( int argc, char **argv )"
if anchor not in src:
    sys.exit("sys_main.c main anchor not found")
crash = r"""
#include <unwind.h>
#include <android/log.h>
#include <dlfcn.h>
#include <unistd.h>
struct wc_bt { int n; };
static _Unwind_Reason_Code wc_bt_cb( struct _Unwind_Context *ctx, void *arg )
{
	struct wc_bt *b = (struct wc_bt *)arg;
	uintptr_t pc = _Unwind_GetIP( ctx );
	Dl_info di;
	if ( pc && b->n < 24 ) {
		if ( dladdr( (void *)pc, &di ) && di.dli_fname ) {
			__android_log_print( ANDROID_LOG_FATAL, "WolfCore", "WCCRASH #%d %s +0x%lx (%s)", b->n, di.dli_fname,
				(unsigned long)( pc - (uintptr_t)di.dli_fbase ), di.dli_sname ? di.dli_sname : "?" );
		} else {
			__android_log_print( ANDROID_LOG_FATAL, "WolfCore", "WCCRASH #%d pc=%p", b->n, (void *)pc );
		}
		b->n++;
	}
	return b->n >= 24 ? _URC_END_OF_STACK : _URC_NO_REASON;
}
static void wc_crash( int sig, siginfo_t *si, void *uc )
{
	struct wc_bt b = { 0 };
	__android_log_print( ANDROID_LOG_FATAL, "WolfCore", "WCCRASH signal %d addr=%p code=%d tid=%d", sig, si ? si->si_addr : 0, si ? si->si_code : 0, (int)gettid() );
	_Unwind_Backtrace( wc_bt_cb, &b );
	signal( SIGALRM, SIG_DFL );
	alarm( 3 );                 /* if the normal shutdown deadlocks, the process still dies */
	Sys_SigHandler( sig );
}
static void wc_install_crash( void )
{
	struct sigaction sa;
	memset( &sa, 0, sizeof( sa ) );
	sa.sa_sigaction = wc_crash;
	sa.sa_flags = SA_SIGINFO;
	sigaction( SIGSEGV, &sa, NULL );
	sigaction( SIGBUS, &sa, NULL );
	sigaction( SIGABRT, &sa, NULL );
}

"""
src = src.replace(anchor, crash + anchor, 1)
old = "\tsignal( SIGSEGV, Sys_SigHandler );"
if old not in src:
    sys.exit("SIGSEGV install not found")
src = src.replace(old, "\twc_install_crash( );", 1)
early = "\tSys_ParseArgs( argc, argv );"
if early not in src:
    sys.exit("Sys_ParseArgs anchor not found")
src = src.replace(early, early + "\n\twc_install_crash( );", 1)
open(sm, "w").write(src)

# 9. after a crash the pid file is stale: the engine would open a zenity dialog (fork + wait) on the
#    next launch. Skip it, and let the forked helper leave with _exit.
sm = os.path.join(engine, "code/sys/sys_main.c")
src = open(sm).read()
old = "void Sys_InitPIDFile( const char *gamedir ) {\n\tif( Sys_WritePIDFile( gamedir ) ) {"
if old not in src:
    sys.exit("Sys_InitPIDFile anchor not found")
open(sm, "w").write(src.replace(old, "void Sys_InitPIDFile( const char *gamedir ) {\n\tif( Sys_WritePIDFile( gamedir ) && 0 ) {", 1))
su = os.path.join(engine, "code/sys/sys_unix.c")
src = open(su).read()
old = "\t\t// Failed to execute\n\t\texit( -1 );"
if old not in src:
    sys.exit("Sys_Exec anchor not found")
open(su, "w").write(src.replace(old, "\t\t// Failed to execute\n\t\t_exit( 255 );", 1))

print("patched", engine)

# 10. video mode -2 (= "desktop size") must never fall back to 640x480 on Android: SDL cannot tell the desktop size
#     after a video restart, which made the game draw in a small 640x480 corner and the touch cursor miss.
#     The size the app passes in r_customwidth / r_customheight (the real screen, scaled) is used instead.
glimp = os.path.join(engine, "code/sdl/sdl_glimp.c")
src = open(glimp).read()
old = '''			glConfig.vidWidth = 640;
			glConfig.vidHeight = 480;
			ri.Printf( PRINT_ALL,
					"Cannot determine display resolution, assuming 640x480\\n" );'''
new = '''			glConfig.vidWidth = ri.Cvar_VariableIntegerValue( "r_customwidth" );
			glConfig.vidHeight = ri.Cvar_VariableIntegerValue( "r_customheight" );
			if ( glConfig.vidWidth < 320 || glConfig.vidHeight < 240 )
			{
				glConfig.vidWidth = 640;
				glConfig.vidHeight = 480;
			}
			ri.Printf( PRINT_ALL,
					"Cannot determine display resolution, using %dx%d\\n", glConfig.vidWidth, glConfig.vidHeight );'''
if old not in src:
    sys.exit("patch 10: anchor missing in " + glimp)
open(glimp, "w").write(src.replace(old, new, 1))

# 11. commands from the app: the Java side writes console commands (for example "connect 192.168.1.5:27960")
#     into the file named by WC_CMDFILE; the engine reads and runs it a few times per second, then deletes it.
cm = os.path.join(engine, "code/qcommon/common.c")
src = open(cm).read()
head = "void Com_Frame( void ) {"
i = src.find(head)
if i < 0:
    sys.exit("patch 11: Com_Frame not found in " + cm)
j = src.find("\ttimeBeforeFirstEvents = 0;", i)
if j < 0:
    sys.exit("patch 11: call point not found in " + cm)
poll = '''/* WolfCore: console commands handed over by the Android app */
static void WC_PollCmdFile( void ) {
	static int tick;
	const char *path = getenv( "WC_CMDFILE" );
	char buf[1024];
	size_t n;
	FILE *f;
	if ( !path || ( ++tick & 7 ) ) {
		return;
	}
	f = fopen( path, "rb" );
	if ( !f ) {
		return;
	}
	n = fread( buf, 1, sizeof( buf ) - 2, f );
	fclose( f );
	remove( path );
	buf[n] = 0;
	Cbuf_AddText( buf );
	Cbuf_AddText( "\\n" );
}

'''
src = src[:j] + "\tWC_PollCmdFile( );\n" + src[j:]
src = src[:i] + poll + src[i:]
open(cm, "w").write(src)

# 12. analog movement: the touch stick hands over how far it is pushed (-1..1) and the engine moves with that
#     much speed, so a light push walks slowly and a full push runs. While sprint is held the speed is always full.
ci = os.path.join(engine, "code/client/cl_input.c")
src = open(ci).read()
old = "void CL_JoystickMove( usercmd_t *cmd ) {\n\tfloat anglespeed;\n"
if old not in src:
    sys.exit("patch 12: CL_JoystickMove not found in " + ci)
new = """/* WolfCore: analog movement from the Android touch stick */
static volatile float wc_axis_fwd, wc_axis_side;

void CL_WolfCoreAxis( float fwd, float side ) {
	wc_axis_fwd = fwd;
	wc_axis_side = side;
}

void CL_JoystickMove( usercmd_t *cmd ) {
	float anglespeed;

	{
		float af = wc_axis_fwd, as = wc_axis_side;
		float m = (float)sqrt( af * af + as * as );
		if ( m > 0.001f ) {
			if ( m > 1.0f || kb[KB_BUTTONS5].active ) {      /* sprint: full speed in the pushed direction */
				af /= m;
				as /= m;
			}
			cmd->forwardmove = ClampChar( cmd->forwardmove + (int)( 127.0f * af ) );
			cmd->rightmove = ClampChar( cmd->rightmove + (int)( 127.0f * as ) );
		}
	}
"""
open(ci, "w").write(src.replace(old, new, 1))

# 13. rtcwcoop on Adreno: the GPU driver hung while the map loaded (Galaxy M14, Adreno 610; single player and
#     multiplayer on the same phone were fine). The diagnostic build, which waited for the GPU after every
#     texture, loaded and played normally, so the engine now waits for the GPU after each texture upload on
#     Adreno. A Mali-G57 phone stalled for 6 s on the first frame of a map in the same way ("fence didn't
#     signal", then "isn't responding"), so Mali waits too. cvar r_wcTexFinish: -1 = automatic, 0 = never, 1 = always.
if os.path.exists(os.path.join(engine, "code/game/g_coop.c")):
    im = os.path.join(engine, "code/renderer/tr_image.c")
    src = open(im).read()
    old = "\t// Ridah\n\timage->hash = hash;\n\n\treturn image;\n}\n"
    if src.count(old) != 1:
        sys.exit("tr_image.c texture finish patch point not found")
    new = ("\t// Ridah\n\timage->hash = hash;\n\n"
           "\t{ static cvar_t *wcTf = NULL; int wcOn;\n"
           "\t\tif ( !wcTf ) { wcTf = ri.Cvar_Get( \"r_wcTexFinish\", \"-1\", 0 ); }\n"
           "\t\twcOn = wcTf->integer;\n"
           "\t\tif ( wcOn < 0 ) { wcOn = ( strstr( glConfig.renderer_string, \"Adreno\" ) != NULL || strstr( glConfig.renderer_string, \"Mali\" ) != NULL ); }\n"
           "\t\tif ( wcOn ) { qglFinish(); } }\n\n"
           "\treturn image;\n}\n")
    open(im, "w").write(src.replace(old, new, 1))
