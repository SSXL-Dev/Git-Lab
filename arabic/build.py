#!/usr/bin/env python3
# Builds build/libArabic.so (arm64): with the NDK's clang (ANDROID_NDK), or a system clang + lld and a JDK's jni.h.
import glob, os, pathlib, subprocess, sys

here = pathlib.Path(__file__).resolve().parent
out = here / "build"
out.mkdir(exist_ok=True)
subprocess.run([sys.executable, "-I", str(here / "gen.py")], check=True)

ndk = os.environ.get("ANDROID_NDK")
if ndk:
    found = glob.glob(os.path.join(ndk, "toolchains/llvm/prebuilt/*/bin"))
    assert found, "no toolchain in ANDROID_NDK"
    exe = ".exe" if os.name == "nt" else ""
    cc, cxx, jni = os.path.join(found[0], "clang" + exe), os.path.join(found[0], "clang++" + exe), []
else:
    cc, cxx = "clang", "clang++"
    jdk = os.environ.get("JNI", "/usr/lib/jvm/java-21-openjdk-amd64/include")
    jni = ["-I" + jdk, "-I" + jdk + "/linux"]
target = "--target=aarch64-linux-android28"

# the game's process has the real ones: empty stand-ins are enough to link against
stubs = {"libc": "malloc strcmp fopen fclose remove snprintf fread fwrite fseek ftell mkdir rename memset memcpy",
         "libdl": "dlopen dlsym", "liblog": "__android_log_print"}
libs = []
for name, functions in stubs.items():
    source = out / (name + ".c")
    source.write_text("".join(f"void {f}(void){{}}\n" for f in functions.split()))
    (out / "stubs").mkdir(exist_ok=True)
    lib = out / "stubs" / (name + ".so")
    subprocess.run([cc, target, "-shared", "-nostdlib", "-fno-builtin", "-fuse-ld=lld", f"-Wl,-soname,{name}.so",
                    str(source), "-o", str(lib)], check=True)
    libs.append(str(lib))

# run here: font.ttf and arabic.txt are taken in by .incbin from the current folder
subprocess.run([cxx, target, "-shared", "-nostdlib", "-fuse-ld=lld", "-O2", "-fPIC", "-ffreestanding", "-fno-exceptions",
                "-fno-rtti", "-fno-stack-protector", "-fvisibility=hidden", "-Wall", "-Istubs/include", *jni,
                "-Wl,-soname,libArabic.so", "-Wl,-z,max-page-size=16384", "-Wl,--no-undefined", "-Wl,--hash-style=both",
                "-s", "Main.cpp", *libs, "-o", str(out / "libArabic.so")], check=True, cwd=here)
print("built", out / "libArabic.so")
