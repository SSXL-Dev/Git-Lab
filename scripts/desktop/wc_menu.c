/*
 * WolfCore in-game servers menu (Linux and Windows, multiplayer and co-op): Host or Join, on the local network or
 * online. It looks like the servers window of the Android app. F10 opens and closes it.
 *
 * The menu draws itself into one picture (rounded shapes and text, smooth at any resolution). What needs the relay
 * server or the launcher's settings is asked through WC_REQFILE and answered in WC_STATEFILE.
 * scripts/fix_engine.py copies this file into code/client and hooks it into the engine.
 */
#ifndef __ANDROID__
#ifndef WC_PREVIEW
#include "client.h"
#ifdef USE_LOCAL_HEADERS
#include "SDL.h"
#else
#include <SDL.h>
#endif
#endif
#include "wc_font.h"

#define PW 600                  /* panel size in layout units; the screen is SCREEN of them high */
#define PH 420
#define SCREEN 680.0f           /* the panel takes 420/680 of the height of the screen */
#define TEXMAX 1024
#define ROWS 64

#define CARD   0x151515
#define FIELD  0x222222
#define LINE   0x2e2e2e
#define TEXT   0xf1f1f1
#define SUB    0x9e9e9e
#define STRONG 0x3a3a3a
#define WHITE  0xffffff

static byte wcPix[TEXMAX * TEXMAX * 4];
static int wcTex = TEXMAX;              /* the picture is 512 on small screens, so that text stays sharp */
static qhandle_t wcCursor;              /* the mouse pointer of the game */
static qboolean wcOpen, wcDirty;
static int wcTab, wcNet;                /* 0 host / 1 join, 0 local / 1 online */
static float wcMx = PW / 2, wcMy = PH / 2;
static qboolean wcClick;
static int wcWheel, wcScroll, wcNextRead;
static float clipTop = 0, clipBottom = PH;

typedef struct { char text[128]; int len; } wcField_t;
static wcField_t fAddress, fCode, fName, fRelay, fEditName, fEditAddress;
static wcField_t *wcFocus;
static int wcEdit = -1;                 /* saved server being edited */
static qboolean wcPublic;
static char wcMaps[256][40];
static int wcMapCount, wcMap;

/* what the launcher told us */
static char stCode[64], stStatus[160];
static qboolean stHosting;
static struct { char name[64], address[80]; } stSaved[ROWS];
static struct { char name[64], players[16], address[96]; } stRooms[ROWS];
static int stSavedCount, stRoomCount;

/* ------------------------------------------------------------------ drawing */
static void Blend( int x, int y, int rgb, float a ) {
	byte *p = wcPix + ( y * wcTex + x ) * 4;
	p[0] += (byte)( ( ( rgb >> 16 & 255 ) - p[0] ) * a );
	p[1] += (byte)( ( ( rgb >> 8 & 255 ) - p[1] ) * a );
	p[2] += (byte)( ( ( rgb & 255 ) - p[2] ) * a );
	p[3] = 255;
}

/* a rounded rectangle with smooth edges */
static void Round( float x, float y, float w, float h, float r, int rgb, float alpha ) {
	const float sx = (float)wcTex / PW, sy = (float)wcTex / PH;
	int px, py, x0, x1, y0, y1;
	if ( r > h / 2 ) r = h / 2;
	x0 = (int)( x * sx ); x1 = (int)( ( x + w ) * sx ) + 1;
	y0 = (int)( ( y > clipTop ? y : clipTop ) * sy ); y1 = (int)( ( y + h < clipBottom ? y + h : clipBottom ) * sy ) + 1;
	for ( py = y0 < 0 ? 0 : y0; py < y1 && py < wcTex; py++ ) {
		float ly = ( py + 0.5f ) / sy;
		float dy = ly < y + r ? y + r - ly : ly > y + h - r ? ly - ( y + h - r ) : 0;
		if ( ly < y || ly > y + h || ly < clipTop || ly > clipBottom ) continue;
		for ( px = x0 < 0 ? 0 : x0; px < x1 && px < wcTex; px++ ) {
			float lx = ( px + 0.5f ) / sx, a = alpha;
			float dx = lx < x + r ? x + r - lx : lx > x + w - r ? lx - ( x + w - r ) : 0;
			if ( lx < x || lx > x + w ) continue;
			if ( dx > 0 && dy > 0 ) {
				float edge = ( r - sqrt( dx * dx + dy * dy ) ) * sy + 0.5f;
				if ( edge <= 0 ) continue;
				if ( edge < 1 ) a *= edge;
			}
			Blend( px, py, rgb, a );
		}
	}
}

static float TextWidth( const char *s, float size, int bold ) {
	const wcGlyph_t *g = bold ? wcGlyphs1 : wcGlyphs0;
	float w = 0;
	for ( ; *s; s++ ) w += g[( *s < 32 || *s > 126 ) ? '?' - 32 : *s - 32].adv;
	return w * size / WC_FONT_SIZE;
}

/* text with its top at y, cut at maxw */
static void Text( float x, float y, const char *s, float size, int bold, int rgb, float maxw ) {
	const float sx = (float)wcTex / PW, sy = (float)wcTex / PH, k = size / WC_FONT_SIZE;
	const wcGlyph_t *table = bold ? wcGlyphs1 : wcGlyphs0;
	const unsigned char *bits = bold ? wcBits1 : wcBits0;
	float end = x + maxw;
	for ( ; *s; s++ ) {
		const wcGlyph_t *g = &table[( *s < 32 || *s > 126 ) ? '?' - 32 : *s - 32];
		float gx = x + g->left * k, gy = y + g->top * k;
		int px, py;
		if ( x + g->adv * k > end ) break;
		for ( py = (int)( gy * sy ); py < (int)( ( gy + g->h * k ) * sy ) + 1 && py < wcTex; py++ ) {
			float ly = ( py + 0.5f ) / sy, v = ( ly - gy ) / k - 0.5f;
			int v0 = (int)floor( v );
			float fv = v - v0;
			if ( py < 0 || ly < clipTop || ly > clipBottom ) continue;
			for ( px = (int)( gx * sx ); px < (int)( ( gx + g->w * k ) * sx ) + 1 && px < wcTex; px++ ) {
				float u = ( ( px + 0.5f ) / sx - gx ) / k - 0.5f, a = 0, fu;
				int u0 = (int)floor( u ), i;
				if ( px < 0 ) continue;
				fu = u - u0;
				for ( i = 0; i < 4; i++ ) {
					int cu = u0 + ( i & 1 ), cv = v0 + ( i >> 1 ), n;
					if ( cu < 0 || cv < 0 || cu >= g->w || cv >= g->h ) continue;
					n = cv * g->w + cu;
					a += ( ( n & 1 ) ? bits[g->at + n / 2] & 15 : bits[g->at + n / 2] >> 4 )
					     * ( ( i & 1 ) ? fu : 1 - fu ) * ( ( i >> 1 ) ? fv : 1 - fv );
				}
				if ( a > 0 ) Blend( px, py, rgb, a / 15.0f );
			}
		}
		x += g->adv * k;
	}
}

/* ------------------------------------------------------------------ widgets */
static qboolean Hover( float x, float y, float w, float h ) {
	return wcMx >= x && wcMx < x + w && wcMy >= y && wcMy < y + h && wcMy >= clipTop && wcMy < clipBottom;
}

static qboolean Clicked( float x, float y, float w, float h ) {
	if ( !wcClick || !Hover( x, y, w, h ) ) return qfalse;
	wcClick = qfalse;
	return qtrue;
}

static qboolean Button( float x, float y, float w, float h, const char *label, qboolean primary ) {
	float tw = TextWidth( label, 14, 1 );
	Round( x, y, w, h, h / 2, primary ? STRONG : Hover( x, y, w, h ) ? LINE : FIELD, 1 );
	Text( x + ( w - tw ) / 2, y + h / 2 - 9, label, 14, 1, primary ? WHITE : TEXT, w );
	return Clicked( x, y, w, h );
}

static void Field( float x, float y, float w, wcField_t *f, const char *hint ) {
	const char *s = f->text;
	if ( Clicked( x, y, w, 40 ) ) wcFocus = f;
	if ( wcFocus == f ) Round( x - 1.5f, y - 1.5f, w + 3, 43, 15.5f, SUB, 1 );
	Round( x, y, w, 40, 14, FIELD, 1 );
	while ( *s && TextWidth( s, 14, 0 ) > w - 30 ) s++;        /* the end of a long text stays visible */
	if ( f->len ) Text( x + 14, y + 11, s, 14, 0, TEXT, w - 24 );
	else Text( x + 14, y + 11, hint, 14, 0, SUB, w - 24 );
	if ( wcFocus == f ) Round( x + 15 + ( f->len ? TextWidth( s, 14, 0 ) : 0 ), y + 11, 1.5f, 18, 0, TEXT, 1 );
}

static void Heading( float y, const char *s ) {
	Text( 24, y + 6, s, 12, 1, SUB, PW - 48 );
}

/* a list row: title and a second line */
static qboolean Item( float x, float y, float w, const char *title, const char *sub, qboolean on ) {
	Round( x, y, w, sub ? 44 : 32, 14, on ? STRONG : Hover( x, y, w, sub ? 44 : 32 ) ? LINE : FIELD, 1 );
	Text( x + 14, y + ( sub ? 5 : 7 ), title, 14, 1, on ? WHITE : TEXT, w - 24 );
	if ( sub ) Text( x + 14, y + 24, sub, 12, 0, on ? WHITE : SUB, w - 24 );
	return Clicked( x, y, w, sub ? 44 : 32 );
}

/* ------------------------------------------------------------------ talking to the game and the launcher */
static void Request( const char *line ) {
	const char *path = getenv( "WC_REQFILE" );
	FILE *f = path ? fopen( path, "a" ) : NULL;
	if ( !f ) return;
	fprintf( f, "%s\n", line );
	fclose( f );
}

/* only the characters of an address or a map name may reach the console */
static void Clean( char *out, const char *in, int size ) {
	int n = 0;
	for ( ; *in && n < size - 1; in++ ) {
		if ( isalnum( (unsigned char)*in ) || strchr( ".:_-[]", *in ) ) out[n++] = *in;
	}
	out[n] = 0;
}

static void SetField( wcField_t *f, const char *s ) {
	Q_strncpyz( f->text, s, sizeof( f->text ) );
	f->len = strlen( f->text );
}

/* one tab separated column of a line; the line is cut in place */
static char *Column( char **p ) {
	char *s = *p, *t = strchr( s, '\t' );
	if ( t ) { *t = 0; *p = t + 1; } else *p = s + strlen( s );
	return s;
}

static void ReadState( void ) {
	static char last[16384];
	char buf[16384], *p, *next;
	const char *path = getenv( "WC_STATEFILE" );
	FILE *f = path ? fopen( path, "rb" ) : NULL;
	size_t n;
	if ( !f ) return;
	n = fread( buf, 1, sizeof( buf ) - 1, f );
	fclose( f );
	buf[n] = 0;
	if ( !strcmp( buf, last ) ) return;
	strcpy( last, buf );
	stSavedCount = stRoomCount = 0;
	stCode[0] = stStatus[0] = 0;
	stHosting = qfalse;
	for ( p = buf; *p; p = next ) {
		char *key;
		next = strchr( p, '\n' );
		if ( next ) *next++ = 0; else next = p + strlen( p );
		key = Column( &p );
		if ( !strcmp( key, "relay" ) && wcFocus != &fRelay ) SetField( &fRelay, p );
		else if ( !strcmp( key, "code" ) ) Q_strncpyz( stCode, p, sizeof( stCode ) );
		else if ( !strcmp( key, "status" ) ) Q_strncpyz( stStatus, p, sizeof( stStatus ) );
		else if ( !strcmp( key, "hosting" ) ) stHosting = atoi( p ) != 0;
		else if ( !strcmp( key, "saved" ) && stSavedCount < ROWS ) {
			Q_strncpyz( stSaved[stSavedCount].name, Column( &p ), sizeof( stSaved[0].name ) );
			Q_strncpyz( stSaved[stSavedCount++].address, p, sizeof( stSaved[0].address ) );
		} else if ( !strcmp( key, "room" ) && stRoomCount < ROWS ) {
			Q_strncpyz( stRooms[stRoomCount].name, Column( &p ), sizeof( stRooms[0].name ) );
			Q_strncpyz( stRooms[stRoomCount].players, Column( &p ), sizeof( stRooms[0].players ) );
			Q_strncpyz( stRooms[stRoomCount++].address, p, sizeof( stRooms[0].address ) );
		}
	}
	wcDirty = qtrue;
}

/* the campaign in playing order, one mission a line; other maps (and all multiplayer maps) follow by name */
static const char *const wcMissions[7] = {
	"escape1 escape2 tram", "village1 crypt1 crypt2 church boss1", "forest rocket baseout assault",
	"sfm factory trainyard swf", "norway xlabs boss2", "dam village2 chateau dark", "dig castle end"
};

static void MapTitle( char *out, const char *name, int size ) {
	const char *s = Q_stricmpn( name, "mp_", 3 ) ? name : name + 3;
	int n = 0;
	for ( ; *s && n < size - 2; s++ ) {
		if ( n && isdigit( (unsigned char)*s ) && isalpha( (unsigned char)out[n - 1] ) && s[strspn( s, "0123456789" )] == 0 ) out[n++] = ' ';
		out[n++] = *s == '_' ? ' ' : *s;
	}
	out[n] = 0;
	out[0] = toupper( (unsigned char)out[0] );
}

/* 0 to 6 for a campaign map (place in the mission in *place), 7 for any other */
static int Mission( const char *name, int *place ) {
	int m;
	for ( m = 0; WC_COOP && m < 7; m++ ) {
		const char *p = wcMissions[m];
		for ( *place = 0; *p; ( *place )++ ) {
			size_t len = strcspn( p, " " );
			if ( len == strlen( name ) && !Q_stricmpn( p, name, (int)len ) ) return m;
			p += len + ( p[len] == ' ' );
		}
	}
	*place = 0;
	return 7;
}

static int CompareMaps( const void *a, const void *b ) {
	int pa, pb, ma = Mission( a, &pa ), mb = Mission( b, &pb );
	if ( ma != mb ) return ma - mb;
	if ( ma < 7 ) return pa - pb;
	return strcmp( a, b );
}

static void LoadMaps( void ) {
	static char list[16384];
	const char *p = list;
	int i, n = FS_GetFileList( "maps", ".bsp", list, sizeof( list ) );
	wcMapCount = 0;
	for ( i = 0; i < n; i++, p += strlen( p ) + 1 ) {
		char name[40];
		COM_StripExtension( p, name, sizeof( name ) );
		if ( ( Q_stricmpn( name, "mp_", 3 ) == 0 ) == WC_COOP || !Q_stricmpn( name, "cutscene", 8 ) ) continue;
		if ( wcMapCount < 256 ) Q_strncpyz( wcMaps[wcMapCount++], name, sizeof( wcMaps[0] ) );
	}
	qsort( wcMaps, wcMapCount, sizeof( wcMaps[0] ), CompareMaps );
	if ( wcMap >= wcMapCount ) wcMap = 0;
}

static void Close( void ) {
	wcOpen = qfalse;
	wcFocus = NULL;
}

static void Join( const char *raw ) {
	char address[96], line[128];
	Clean( address, raw, sizeof( address ) );
	if ( !address[0] ) { Q_strncpyz( stStatus, "Write an address first.", sizeof( stStatus ) ); return; }
	Com_sprintf( line, sizeof( line ), "joined\t%s", address );
	Request( line );
	Cbuf_AddText( va( "connect %s\n", address ) );
	Close();
}

static void StartMap( void ) {
	char map[40];
	if ( !wcMapCount ) return;
	Clean( map, wcMaps[wcMap], sizeof( map ) );
	if ( WC_COOP ) Cbuf_AddText( va( "disconnect\ncoopmap %s\n", map ) );
	else Cbuf_AddText( va( "disconnect\nset sv_maxclients 16\nset g_gametype 5\nmap %s\n", map ) );
}

/* ------------------------------------------------------------------ the pages */
#define TOP 62
#define COLS 5
#define BOTTOM 362

/* the scrollable middle part: rows are placed from y, the wheel moves them */
static float BeginList( float top ) {
	clipTop = top; clipBottom = BOTTOM;
	if ( wcWheel ) { wcScroll += wcWheel * 40; wcWheel = 0; wcDirty = qtrue; }
	if ( wcScroll < 0 ) wcScroll = 0;
	return top - wcScroll;
}

static void EndList( float y, float top ) {
	float max = y + wcScroll - BOTTOM;
	if ( wcScroll > ( max > 0 ? max : 0 ) ) { wcScroll = max > 0 ? (int)max : 0; wcDirty = qtrue; }
	clipTop = 0; clipBottom = PH;
	if ( max > 0 ) {
		float h = ( BOTTOM - top ) * ( BOTTOM - top ) / ( BOTTOM - top + max );
		Round( PW - 10, top + ( BOTTOM - top - h ) * wcScroll / max, 4, h, 2, LINE, 1 );
	}
}

static void MapGrid( float top ) {
	const float w = ( PW - 32 - ( COLS - 1 ) * 8 ) / (float)COLS;
	float y = BeginList( top );
	int i, col = 0, group = -1, place;
	if ( !wcMapCount ) { Text( 24, y + 4, "No maps found. Copy the game files first.", 13, 0, SUB, PW - 48 ); }
	for ( i = 0; i < wcMapCount; i++ ) {
		int m = Mission( wcMaps[i], &place );
		char title[40], head[24];
		float x, tw;
		if ( m != group ) {
			if ( col ) { y += 38; col = 0; }
			if ( m < 7 ) Com_sprintf( head, sizeof( head ), "Mission %d", m + 1 );
			else Q_strncpyz( head, group < 0 ? "Map" : "Other maps", sizeof( head ) );
			Heading( y, head );
			y += 24;
			group = m;
		}
		x = 16 + col * ( w + 8 );
		MapTitle( title, wcMaps[i], sizeof( title ) );
		Round( x, y, w, 32, 16, i == wcMap ? STRONG : Hover( x, y, w, 32 ) ? LINE : FIELD, 1 );
		tw = TextWidth( title, 13, 1 );
		Text( x + ( tw < w - 16 ? ( w - tw ) / 2 : 8 ), y + 8, title, 13, 1, i == wcMap ? WHITE : TEXT, w - 16 );
		if ( Clicked( x, y, w, 32 ) ) { wcMap = i; wcDirty = qtrue; }
		if ( ++col == COLS ) { col = 0; y += 38; }
	}
	if ( col ) y += 38;
	EndList( y, top );
}

/* the button under the list: what this page does */
static qboolean Action( const char *label ) {
	return Button( 16, 372, PW - 140, 36, label, qtrue );
}

static const char *WithMap( const char *verb ) {
	char title[40];
	if ( !wcMapCount ) return verb;
	MapTitle( title, wcMaps[wcMap], sizeof( title ) );
	return va( "%s: %s", verb, title );
}

static void HostLocal( void ) {
	MapGrid( TOP );
	if ( Action( WithMap( "Start" ) ) && wcMapCount ) { StartMap(); Close(); }
}

static void HostOnline( void ) {
	if ( stHosting ) {
		const char *code = stCode[0] ? stCode : "Creating...";
		Round( 16, TOP + 20, PW - 32, 80, 20, FIELD, 1 );
		Text( ( PW - TextWidth( code, 26, 1 ) ) / 2, TOP + 44, code, 26, 1, TEXT, PW - 40 );
		if ( Button( 16, TOP + 116, PW - 32, 36, "Stop sharing", qfalse ) ) Request( "stop" );
		Text( 24, TOP + 168, "Friends join this game while your match is running.", 12, 0, SUB, PW - 48 );
		if ( Action( "Copy code" ) && stCode[0] ) {
			SDL_SetClipboardText( stCode );
			Q_strncpyz( stStatus, "Copied.", sizeof( stStatus ) );
		}
		return;
	}
	Field( 16, TOP, 352, &fName, "Game name" );
	Round( 376, TOP + 3, 208, 34, 17, FIELD, 1 );
	if ( wcPublic ) Round( 481, TOP + 6, 100, 28, 14, STRONG, 1 );
	else Round( 379, TOP + 6, 100, 28, 14, STRONG, 1 );
	Text( 379 + ( 100 - TextWidth( "Private", 13, 1 ) ) / 2, TOP + 12, "Private", 13, 1, wcPublic ? SUB : TEXT, 100 );
	Text( 481 + ( 100 - TextWidth( "Public", 13, 1 ) ) / 2, TOP + 12, "Public", 13, 1, wcPublic ? TEXT : SUB, 100 );
	if ( Clicked( 376, TOP + 3, 104, 34 ) ) wcPublic = qfalse;
	if ( Clicked( 480, TOP + 3, 104, 34 ) ) wcPublic = qtrue;
	if ( com_sv_running->integer ) Text( 24, TOP + 56, "Your running match is shared.", 13, 0, SUB, PW - 48 );
	else MapGrid( TOP + 48 );
	if ( Action( com_sv_running->integer ? "Create code" : WithMap( "Create code" ) ) ) {
		if ( !com_sv_running->integer ) StartMap();
		Request( va( "host\t%d\t%s", wcPublic, fName.len ? fName.text : "WolfCore game" ) );
		stHosting = qtrue;
		stCode[0] = 0;
	}
}

static void JoinLocal( void ) {
	float y;
	int i;
	Field( 16, TOP, PW - 112, &fAddress, "Address, for example 192.168.1.20" );
	if ( Button( PW - 88, TOP + 2, 72, 36, "Join", qtrue ) ) Join( fAddress.text );
	y = BeginList( TOP + 48 );
	if ( stSavedCount ) { Heading( y, "SAVED" ); y += 24; }
	for ( i = 0; i < stSavedCount; i++, y += 50 ) {
		const char *name = stSaved[i].name, *address = stSaved[i].address;
		if ( Item( 16, y, PW - 98, name[0] ? name : address, name[0] ? address : "Saved server", qfalse ) ) Join( address );
		if ( Button( PW - 76, y + 4, 60, 36, "Edit", qfalse ) ) {
			wcEdit = i; SetField( &fEditName, name ); SetField( &fEditAddress, address ); wcFocus = &fEditName; wcDirty = qtrue;
		}
	}
	Heading( y, "ON THIS NETWORK" ); y += 24;
	for ( i = 0; i < cls.numlocalservers && i < ROWS; i++ ) {
		serverInfo_t *s = &cls.localServers[i];
		char address[96], title[64], sub[160];
		int j, n = 0;
		Q_strncpyz( address, NET_AdrToStringwPort( s->adr ), sizeof( address ) );
		for ( j = 0; s->hostName[j] && n < (int)sizeof( title ) - 1; j++ ) {      /* without ^1 colour codes */
			if ( s->hostName[j] == '^' && s->hostName[j + 1] ) j++; else title[n++] = s->hostName[j];
		}
		title[n] = 0;
		Com_sprintf( sub, sizeof( sub ), "%s  %d/%d  %s", s->mapName, s->clients, s->maxClients, address );
		if ( Item( 16, y, PW - 32, title[0] ? title : address, sub, qfalse ) ) Join( address );
		y += 50;
	}
	if ( !cls.numlocalservers ) { Text( 24, y + 2, "Nobody found yet.", 13, 0, SUB, PW - 48 ); y += 24; }
	EndList( y, TOP + 48 );
	if ( Action( "Search again" ) ) Cbuf_AddText( "localservers\n" );
}

static void JoinOnline( void ) {
	float y;
	int i;
	Field( 16, TOP, PW - 112, &fCode, "XXXXX-XXXXX-XXXXX" );
	if ( Button( PW - 88, TOP + 2, 72, 36, "Join", qtrue ) && fCode.len ) Request( va( "join-code\t%s", fCode.text ) );
	y = BeginList( TOP + 48 );
	Heading( y, "PUBLIC GAMES" ); y += 24;
	for ( i = 0; i < stRoomCount; i++, y += 50 ) {
		if ( Item( 16, y, PW - 32, stRooms[i].name, va( "%s playing", stRooms[i].players ), qfalse ) )
			Join( stRooms[i].address );
	}
	if ( !stRoomCount ) { Text( 24, y + 2, "No public games now.", 13, 0, SUB, PW - 48 ); y += 24; }
	Heading( y + 4, "RELAY SERVER (OPTIONAL)" ); y += 28;
	Field( 16, y + 2, PW - 112, &fRelay, "Address of the relay" );
	if ( Button( PW - 88, y + 4, 72, 36, "Save", qfalse ) ) { Request( va( "relay\t%s", fRelay.text ) ); Request( "list" ); }
	y += 48;
	EndList( y, TOP + 48 );
	if ( Action( "Refresh" ) ) Request( "list" );
}

static void EditSaved( void ) {
	Text( 24, 26, "Saved server", 18, 1, TEXT, PW - 48 );
	Field( 16, TOP, PW - 32, &fEditName, "Name" );
	Field( 16, TOP + 50, PW - 32, &fEditAddress, "Address" );
	if ( Button( 16, TOP + 104, 180, 36, "Delete", qfalse ) ) { Request( va( "delete\t%d", wcEdit ) ); wcEdit = -1; }
	if ( Button( 210, TOP + 104, 180, 36, "Cancel", qfalse ) ) wcEdit = -1;
	if ( Button( 404, TOP + 104, 180, 36, "Save", qtrue ) ) {
		char address[96];
		Clean( address, fEditAddress.text, sizeof( address ) );
		if ( address[0] ) Request( va( "save\t%d\t%s\t%s", wcEdit, fEditName.text, address ) );
		wcEdit = -1;
	}
	if ( wcEdit < 0 ) { wcFocus = NULL; wcDirty = qtrue; }
}

static void SetPage( int tab, int net ) {
	wcTab = tab; wcNet = net;
	wcScroll = 0; wcFocus = NULL; wcEdit = -1;
	stStatus[0] = 0;
	wcDirty = qtrue;
	if ( tab == 0 ) LoadMaps();
	else if ( net == 0 ) Cbuf_AddText( "localservers\n" );
	else Request( "list" );
}

/* two choices in one rounded bar: which = 0 Host/Join, 1 Local/Online */
static void Segment( float x, const char *const *label, int chosen, int which ) {
	int i;
	Round( x, 14, 280, 36, 18, FIELD, 1 );
	for ( i = 0; i < 2; i++ ) {
		float sx = x + 3 + i * 137;
		if ( chosen == i ) Round( sx, 17, 137, 30, 15, STRONG, 1 );
		Text( sx + ( 137 - TextWidth( label[i], 14, 1 ) ) / 2, 23, label[i], 14, 1, chosen == i ? TEXT : SUB, 130 );
		if ( Clicked( sx, 14, 137, 36 ) && chosen != i ) SetPage( which ? wcTab : i, which ? i : wcNet );
	}
}

static void Render( void ) {
	static const char *const tabs[2] = { "Host", "Join" }, *const nets[2] = { "Local", "Online" };
	qboolean clicked = wcClick;
	int i;
	memset( wcPix, 0, (size_t)wcTex * wcTex * 4 );
	for ( i = 3; i < wcTex * wcTex * 4; i += 4 ) wcPix[i] = 255;
	Round( 0, 0, PW, PH, 26, CARD, 1 );
	if ( wcEdit >= 0 ) EditSaved();
	else {
		Segment( 16, tabs, wcTab, 0 );
		Segment( 304, nets, wcNet, 1 );
		if ( wcTab == 0 ) { if ( wcNet == 0 ) HostLocal(); else HostOnline(); }
		else { if ( wcNet == 0 ) JoinLocal(); else JoinOnline(); }
		if ( stStatus[0] ) {
			Round( 16, 338, PW - 32, 24, 12, LINE, 1 );
			Text( 28, 341, stStatus, 12, 0, TEXT, PW - 56 );
		}
		if ( Button( PW - 116, 372, 100, 36, "Close", qfalse ) ) Close();
	}
	wcClick = qfalse;
	if ( clicked ) wcDirty = qtrue;          /* the click may have changed what is shown: draw once more */
}

/* ------------------------------------------------------------------ hooks of the engine */
void WC_Menu_f( void ) {
	if ( wcOpen ) { Close(); return; }
	Con_Close();
	Key_ClearStates();                       /* before the menu takes the keys, so none stays held */
	wcOpen = qtrue;
	wcMx = PW / 2; wcMy = PH / 2;
	wcClick = qfalse;
	{	/* the pointer of the game's own menus */
		static const char *const names[] = { "ui_mp/assets/3_cursor3", "ui/assets/3_cursor3", "menu/art/3_cursor3", "menu/art/3_cursor2" };
		int i;
		for ( i = 0, wcCursor = 0; i < 4 && !wcCursor; i++ ) wcCursor = re.RegisterShaderNoMip( names[i] );
	}
	Request( "open" );
	SetPage( wcTab, wcNet );
}

/* the launcher found the game of a code */
void WC_Join_f( void ) {
	Join( Cmd_Argv( 1 ) );
}

qboolean WC_MenuKey( int key, qboolean down ) {
	if ( key == K_F10 ) {
		if ( down ) WC_Menu_f();
		return qtrue;
	}
	if ( !wcOpen ) return qfalse;
	if ( !down ) return qtrue;
	wcDirty = qtrue;
	if ( key == K_ESCAPE ) { if ( wcEdit >= 0 ) wcEdit = -1; else Close(); }
	else if ( key == K_MOUSE1 ) { wcFocus = NULL; wcClick = qtrue; }
	else if ( key == K_MWHEELUP ) wcWheel--;
	else if ( key == K_MWHEELDOWN ) wcWheel++;
	else if ( key == K_BACKSPACE && wcFocus && wcFocus->len ) wcFocus->text[--wcFocus->len] = 0;
	else if ( ( key == K_ENTER || key == K_KP_ENTER ) && wcFocus ) {
		if ( wcFocus == &fAddress ) Join( fAddress.text );
		else if ( wcFocus == &fCode && fCode.len ) Request( va( "join-code\t%s", fCode.text ) );
		wcFocus = NULL;
	}
	return qtrue;
}

qboolean WC_MenuChar( int ch ) {
	const char *s = NULL;
	char one[2] = { 0, 0 };
	char *paste = NULL;
	if ( !wcOpen ) return qfalse;
	if ( !wcFocus ) return qtrue;
	if ( ch == 'v' - 'a' + 1 ) s = paste = Sys_GetClipboardData();
	else if ( ch >= 32 && ch < 127 ) { one[0] = ch; s = one; }
	for ( ; s && *s && wcFocus->len < 100; s++ ) {
		if ( *s >= 32 && *s < 127 ) wcFocus->text[wcFocus->len++] = *s;
	}
	wcFocus->text[wcFocus->len] = 0;
	if ( paste ) Z_Free( paste );
	wcDirty = qtrue;
	return qtrue;
}

qboolean WC_MenuMouse( int dx, int dy ) {
	float scale, speed, side, top;
	if ( !wcOpen ) return qfalse;
	scale = cls.glconfig.vidHeight / SCREEN;
	speed = cls.glconfig.vidHeight / 480.0f / scale;            /* as fast as in the game's own menus */
	side = ( cls.glconfig.vidWidth / scale - PW ) / 2;
	top = ( SCREEN - PH ) / 2;
	wcMx += dx * speed; wcMy += dy * speed;                     /* anywhere on the screen */
	wcMx = wcMx < -side ? -side : wcMx > PW + side ? PW + side : wcMx;
	wcMy = wcMy < -top ? -top : wcMy > PH + top ? PH + top : wcMy;
	wcDirty = qtrue;                        /* what is under the cursor lights up */
	return qtrue;
}

/* the last thing drawn of a frame */
void WC_MenuDraw( void ) {
	static float dim[4] = { 0, 0, 0, 0.78f };
	static const float white[4] = { 1, 1, 1, 1 }, black[4] = { 0, 0, 0, 1 };
	float scale, x, y;
	int i, now;
	if ( !wcOpen ) return;
	now = Sys_Milliseconds();
	if ( now >= wcNextRead ) {
		wcNextRead = now + 300;
		ReadState();
		if ( wcTab == 1 && wcNet == 0 ) wcDirty = qtrue;    /* answers of the search come in one by one */
	}
	scale = cls.glconfig.vidHeight / SCREEN;
	if ( wcTex != ( PW * scale > 540 ? TEXMAX : TEXMAX / 2 ) ) { wcTex = PW * scale > 540 ? TEXMAX : TEXMAX / 2; wcDirty = qtrue; }
	x = ( cls.glconfig.vidWidth - PW * scale ) / 2;
	y = ( cls.glconfig.vidHeight - PH * scale ) / 2;
	for ( i = 0; i < 2 && wcDirty && wcOpen; i++ ) {
		wcDirty = qfalse;
		Render();
		re.UploadCinematic( wcTex, wcTex, wcTex, wcTex, wcPix, 15, qtrue );
	}
	if ( !wcOpen ) return;
	re.SetColor( dim );
	re.DrawStretchPic( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight, 0, 0, 0, 0, cls.whiteShader );
	re.DrawStretchRaw( (int)x, (int)y, (int)( PW * scale ), (int)( PH * scale ), wcTex, wcTex, wcPix, 15, qfalse );
	x += wcMx * scale; y += wcMy * scale;
	re.SetColor( NULL );
	if ( wcCursor ) {                        /* 32 x 32 of 640 x 480, as the game draws it */
		scale = cls.glconfig.vidHeight / 480.0f;
		re.DrawStretchPic( x - 16 * scale, y - 16 * scale, 32 * scale, 32 * scale, 0, 0, 1, 1, wcCursor );
	} else {                                 /* without the game files: a plain arrow */
		re.SetColor( black );
		for ( i = 0; i < 18; i++ )
			re.DrawStretchPic( x - scale, y + ( i - 1 ) * scale, ( i * 0.7f + 3 ) * scale, 2 * scale, 0, 0, 0, 0, cls.whiteShader );
		re.SetColor( white );
		for ( i = 0; i < 16; i++ )
			re.DrawStretchPic( x, y + i * scale, ( i * 0.7f + 1 ) * scale, scale + 1, 0, 0, 0, 0, cls.whiteShader );
	}
	re.SetColor( NULL );
}
#endif
