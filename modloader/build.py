#!/usr/bin/env python3
# Builds build/libModLoader.so (arm64): with the NDK's clang (ANDROID_NDK), or a system clang + lld and a JDK's jni.h.
import glob, os, pathlib, subprocess, sys

here = pathlib.Path(__file__).resolve().parent
out = here / "build"
out.mkdir(exist_ok=True)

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
stubs = {"libc": "malloc free memcpy memmove memset strlen strrchr qsort fopen fclose fread fwrite fseek remove mkdir snprintf opendir readdir closedir stat",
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

# run here: Img.h is beside Main.cpp
subprocess.run([cxx, target, "-shared", "-nostdlib", "-fuse-ld=lld", "-O2", "-fPIC", "-ffreestanding", "-fno-exceptions",
                "-fno-rtti", "-fno-stack-protector", "-fvisibility=hidden", "-Wall", "-Wextra", *jni,
                "-Wl,-soname,libModLoader.so", "-Wl,-z,max-page-size=16384", "-Wl,--no-undefined", "-Wl,--hash-style=both",
                "-s", "Main.cpp", *libs, "-o", str(out / "libModLoader.so")], check=True, cwd=here)
print("built", out / "libModLoader.so")
