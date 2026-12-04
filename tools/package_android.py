#!/usr/bin/env python3
"""Build an experimental ARM64 SDL3 APK without bundling original game data."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SDL_COMMIT = "8e37db5e797b6167f3a00d697d816a684bd259c7"
SDL_TAG = "release-3.4.10"
ANDROID = "{http://schemas.android.com/apk/res/android}"


def run(*args):
    subprocess.run([str(x) for x in args], check=True)


def newest(parent):
    if not parent.is_dir():
        raise ValueError("Directory does not exist: " + str(parent))
    candidates = [p for p in parent.iterdir() if p.is_dir()]
    if not candidates:
        raise ValueError("No installed versions in " + str(parent))
    return max(candidates, key=lambda p: tuple(int(n) for n in re.findall(r"\d+", p.name)))


def engine_assets(source, target):
    """Only the repository's own data/ is eligible for the APK."""
    source = source.resolve()
    digest = hashlib.sha256()
    for path in sorted(source.rglob("*")):
        if path.is_symlink():
            raise ValueError("Engine assets must not contain symlinks: " + str(path))
        if path.is_file():
            relative = path.relative_to(source)
            content = path.read_bytes()
            digest.update(relative.as_posix().encode() + b"\0" + content)
            dest = target / relative
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(content)
    return digest.hexdigest()


def manifest(source, dest, version, classic):
    ET.register_namespace("android", ANDROID[1:-1])
    tree = ET.parse(source)
    root = tree.getroot()
    root.set(ANDROID + "versionName", version)
    app = root.find("application")
    app.set(ANDROID + "label", "Spirited Drive (Pocket Classic)" if classic else "Spirited Drive")
    for metadata in app.findall("meta-data"):
        if metadata.get(ANDROID + "name") == "pocket_classic_controls":
            metadata.set(ANDROID + "value", "true" if classic else "false")
    tree.write(dest, encoding="utf-8", xml_declaration=True)


def java_tool(name):
    home = os.environ.get("JAVA_HOME")
    return Path(home) / "bin" / name if home else name


def build_native(args, ndk, out, version):
    sdl = args.sdl_source or out / "SDL"
    if not sdl.exists():
        run("git", "clone", "--depth", "1", "--branch", SDL_TAG, "https://github.com/libsdl-org/SDL.git", sdl)
    commit = subprocess.check_output(["git", "-C", str(sdl), "rev-parse", "HEAD"], text=True).strip()
    if commit != SDL_COMMIT:
        raise ValueError("SDL must be at " + SDL_COMMIT + ", found " + commit)
    common = ["-G", "Ninja", "-DCMAKE_TOOLCHAIN_FILE=" + str(ndk / "build/cmake/android.toolchain.cmake"),
              "-DANDROID_ABI=arm64-v8a", "-DANDROID_PLATFORM=android-29", "-DCMAKE_BUILD_TYPE=Release"]
    run("cmake", "-S", sdl, "-B", out / "sdl-build", *common,
        "-DCMAKE_INSTALL_PREFIX=" + str(out / "sdl-install"),
        "-DSDL_SHARED=ON", "-DSDL_STATIC=OFF", "-DSDL_TESTS=OFF", "-DSDL_EXAMPLES=OFF")
    run("cmake", "--build", out / "sdl-build", "-j", args.jobs)
    run("cmake", "--install", out / "sdl-build")
    run("cmake", "-S", ROOT, "-B", out / "game-build", *common,
        "-DSDL3_DIR=" + str(out / "sdl-install/lib/cmake/SDL3"),
        "-DTNFS_EDITOR=OFF", "-DTNFS_RELEASE=ON", "-DTNFS_VERSION_OVERRIDE=" + version)
    run("cmake", "--build", out / "game-build", "--target", "tnfs", "-j", args.jobs)


def package(args, sdk, out, version):
    bt = args.build_tools or newest(sdk / "build-tools")
    jar = args.android_jar or sdk / "platforms/android-34/android.jar"
    if not jar.is_file():
        raise ValueError("Install SDK platform android-34, or pass --android-jar")
    stage = out / "apk"
    if stage.exists():
        shutil.rmtree(stage)  # generated staging only; the signing key is outside it
    classes, dex = stage / "classes", stage / "dex"
    classes.mkdir(parents=True)
    dex.mkdir()
    sdl = args.sdl_source or out / "SDL"
    sources = sorted((sdl / "android-project/app/src/main/java").rglob("*.java"))
    sources += sorted((ROOT / "android/app/src").rglob("*.java"))
    run(java_tool("javac"), "-source", "8", "-target", "8", "-bootclasspath", jar, "-d", classes, *sources)
    classjar = stage / "classes.jar"
    with zipfile.ZipFile(classjar, "w") as archive:
        for path in sorted(classes.rglob("*.class")):
            archive.write(path, path.relative_to(classes))
    d8 = [java_tool("java"), "-cp", args.r8_jar, "com.android.tools.r8.D8"] if args.r8_jar else [bt / "d8"]
    run(*d8, "--lib", jar, "--min-api", "29", "--output", dex, classjar)
    drawable = stage / "res/drawable"
    drawable.mkdir(parents=True)
    shutil.copy2(ROOT / "data/icon/spirited_128.png", drawable / "icon.png")
    assets = stage / "assets"
    digest = engine_assets(ROOT / "data", assets / "engine/data")
    (assets / "engine-version").write_text(digest + "\n", encoding="ascii")
    manifest(ROOT / "android/app/AndroidManifest.xml", stage / "AndroidManifest.xml", version, args.pocket_classic)
    run(bt / "aapt2", "compile", "--dir", stage / "res", "-o", stage / "resources.zip")
    unsigned = stage / "unsigned.apk"
    run(bt / "aapt2", "link", "-I", jar, "--manifest", stage / "AndroidManifest.xml", "-A", assets,
        "-o", unsigned, stage / "resources.zip")
    with zipfile.ZipFile(unsigned, "a", compression=zipfile.ZIP_DEFLATED) as archive:
        archive.write(dex / "classes.dex", "classes.dex")
        archive.write(out / "game-build/libmain.so", "lib/arm64-v8a/libmain.so")
        archive.write(out / "sdl-install/lib/libSDL3.so", "lib/arm64-v8a/libSDL3.so")
    aligned = stage / "aligned.apk"
    run(bt / "zipalign", "-f", "-p", "4", unsigned, aligned)
    # A local development key; never a repository file or an official release key.
    key = out / "debug.keystore"
    if not key.exists():
        run(java_tool("keytool"), "-genkeypair", "-keystore", key, "-storepass", "android", "-keypass", "android",
            "-alias", "androiddebugkey", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000",
            "-dname", "CN=Spirited Drive Android Development")
    apk = out / ("Spirited-Drive-Pocket-Classic.apk" if args.pocket_classic else "Spirited-Drive-Android.apk")
    run(bt / "apksigner", "sign", "--ks", key, "--ks-key-alias", "androiddebugkey", "--ks-pass", "pass:android", "--out", apk, aligned)
    run(bt / "apksigner", "verify", "--verbose", apk)
    print("APK:", apk)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, default=os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT"))
    parser.add_argument("--ndk", type=Path, default=os.environ.get("ANDROID_NDK_HOME") or os.environ.get("ANDROID_NDK_ROOT"))
    parser.add_argument("--out", type=Path, default=ROOT / "build/android")
    parser.add_argument("--sdl-source", type=Path, help="existing checkout at the pinned SDL commit")
    parser.add_argument("--build-tools", type=Path, help="override SDK build-tools directory")
    parser.add_argument("--android-jar", type=Path, help="override SDK platform android.jar")
    parser.add_argument("--r8-jar", type=Path, help="use a newer D8/R8 jar with newer JDKs")
    parser.add_argument("--jobs", type=int, default=min(os.cpu_count() or 2, 8))
    parser.add_argument("--pocket-classic", action="store_true", help="opt into GammaOS digital triggers and handheld defaults")
    parser.add_argument("--native-only", action="store_true")
    parser.add_argument("--package-only", action="store_true")
    args = parser.parse_args()
    if not args.sdk and not (args.native_only or (args.build_tools and args.android_jar)):
        parser.error("Set ANDROID_HOME or provide --sdk (or --build-tools and --android-jar)")
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    sdk = args.sdk.resolve() if args.sdk else Path("/")
    ndk = args.ndk.resolve() if args.ndk else None
    if not args.package_only:
        ndk = ndk or newest(sdk / "ndk")
        if not (ndk / "build/cmake/android.toolchain.cmake").is_file():
            parser.error("Set ANDROID_NDK_HOME or provide --ndk")
    version = re.search(r"project\(tnfs VERSION ([0-9.]+)", (ROOT / "CMakeLists.txt").read_text()).group(1) + "-android.dev"
    if not args.package_only:
        build_native(args, ndk, out, version)
    if not args.native_only:
        package(args, sdk, out, version)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        print("Android build failed:", error, file=sys.stderr)
        sys.exit(1)
