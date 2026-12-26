/* WolfCore Engine - small native glue between the engine and the Android app. */
#include <jni.h>
#include <SDL.h>
#include <android/log.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

extern int Key_GetCatcher(void);   /* engine: which part (console, menu, ...) takes the keys */
extern int CL_WolfCoreIsActive(void);   /* engine patch (prepare.py #6): a map is running */

/* True while the player is in the game (no menu, console or scoreboard open),
 * false otherwise. The Java overlay polls this to show the touch controls only
 * during gameplay. (The mouse stays in relative mode in menus, so it can't be used.) */
JNIEXPORT jboolean JNICALL
Java_com_wolfcore_engine_MainActivity_nativeIsGameplay(JNIEnv *env, jclass cls)
{
	(void)env; (void)cls;
	return (CL_WolfCoreIsActive() && Key_GetCatcher() == 0) ? JNI_TRUE : JNI_FALSE;
}

extern int CL_WolfCoreArmor(void);

/* The player's armor in the running map, -1 outside one. The soldier buttons wear a helmet while it is above 0. */
JNIEXPORT jint JNICALL
Java_com_wolfcore_engine_MainActivity_nativeArmor(JNIEnv *env, jclass cls)
{
	(void)env; (void)cls;
	return CL_WolfCoreArmor();
}

extern int CL_WolfCoreWeapon(void);
extern int CL_WolfCoreScene(void);
extern int CL_WolfCoreBusy(void);

/* joining or downloading from a server */
JNIEXPORT jboolean JNICALL
Java_com_wolfcore_engine_MainActivity_nativeBusy(JNIEnv *env, jclass cls)
{
	(void)env; (void)cls;
	return CL_WolfCoreBusy() ? JNI_TRUE : JNI_FALSE;
}

/* 0 the weapon has no second mode the player owns, 1 a scope, 2 silencer / second pistol */
JNIEXPORT jint JNICALL
Java_com_wolfcore_engine_MainActivity_nativeWeapon(JNIEnv *env, jclass cls)
{
	(void)env; (void)cls;
	return CL_WolfCoreWeapon();
}

/* a video or a camera cutscene is playing */
JNIEXPORT jboolean JNICALL
Java_com_wolfcore_engine_MainActivity_nativeScene(JNIEnv *env, jclass cls)
{
	(void)env; (void)cls;
	return CL_WolfCoreScene() ? JNI_TRUE : JNI_FALSE;
}

extern void CL_WolfCoreAxis(float fwd, float side);   /* engine patch (patch_engine.py #12): analog movement */

/* Analog stick: forward / side in -1..1, 0 0 when released. */
JNIEXPORT void JNICALL
Java_com_wolfcore_engine_MainActivity_nativeAxis(JNIEnv *env, jclass cls, jfloat fwd, jfloat side)
{
	(void)env; (void)cls;
	CL_WolfCoreAxis(fwd, side);
}

/* A typed character (or a few) from the app's own keyboard: delivered like text from a real keyboard. */
JNIEXPORT void JNICALL
Java_com_wolfcore_engine_MainActivity_nativeText(JNIEnv *env, jclass cls, jstring str)
{
	const char *s;
	SDL_Event e;
	(void)cls;
	if (!str) return;
	s = (*env)->GetStringUTFChars(env, str, NULL);
	if (!s) return;
	SDL_zero(e);
	e.type = SDL_TEXTINPUT;
	SDL_strlcpy(e.text.text, s, sizeof(e.text.text));
	SDL_PushEvent(&e);
	(*env)->ReleaseStringUTFChars(env, str, s);
}

extern void CL_WolfCoreUiMouse(int px, int py, int vw, int vh);   /* engine patch (scripts/prepare.py #6) */

/* Menu cursor at the finger position (pixels). */
JNIEXPORT void JNICALL
Java_com_wolfcore_engine_MainActivity_nativeUiMouse(JNIEnv *env, jclass cls, jint x, jint y, jint w, jint h)
{
	(void)env; (void)cls;
	CL_WolfCoreUiMouse(x, y, w, h);
}

/* Everything the engine prints (Com_Printf, errors) goes to stdout/stderr.
 * Android drops that, so send it to the system log; engine.log is made from it. */
static int log_pipe[2];

static void *log_thread(void *arg)
{
	char buf[1024];
	ssize_t n;
	(void)arg;
	while ((n = read(log_pipe[0], buf, sizeof(buf) - 1)) > 0) {
		buf[n] = 0;
		__android_log_write(ANDROID_LOG_INFO, "WolfCore", buf);
	}
	return NULL;
}

__attribute__((constructor)) static void wolfcore_redirect_stdio(void)
{
	/* no on-screen keyboard unless the app asks for it (keyboard button) */
	SDL_SetHint("SDL_ENABLE_SCREEN_KEYBOARD", "0");
	pthread_t t;
	setvbuf(stdout, NULL, _IOLBF, 0);
	setvbuf(stderr, NULL, _IONBF, 0);
	if (pipe(log_pipe) == 0) {
		dup2(log_pipe[1], 1);
		dup2(log_pipe[1], 2);
		if (pthread_create(&t, NULL, log_thread, NULL) == 0)
			pthread_detach(t);
	}
}
