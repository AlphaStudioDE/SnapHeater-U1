# Build the 1.0.2 testing package locally

Use a fresh checkout with ESP-IDF 5.3.5, the committed dependency lock, JDK 17, Gradle 8.10.2, Android SDK 35 and Build Tools 35.0.0. Run from the repository root in an activated ESP-IDF environment. Use a fresh build directory and a new generated configuration filename to avoid inheriting cached options.

```sh
idf.py -B build-102 -D SDKCONFIG=sdkconfig.tester.102 -D SDKCONFIG_DEFAULTS=sdkconfig.defaults -D IDF_TARGET=esp32c3 build
python tools/check_stack.py --build build-102
gradle -p apps/android/SnapHeaterU1 --console=plain -PlocalPreview=false testDebugUnitTest assembleDebug lintDebug
```

The firmware includes SSR, held-gate fan and panel support. Startup requests OFF. Confirm the settings in `build-102/config/sdkconfig.h`. The optional `sdkconfig.panda-safe.defaults` override disables only the heater and leaves fan and panel support compiled. Keep such builds in a different directory.

## Package after offline verification

Run the [software checks](TESTING.md) and verify that the source checkout is clean. Use a previously unused output directory. In a POSIX shell with Android SDK tools on hand, run the following.

```sh
apk=apps/android/SnapHeaterU1/app/build/outputs/apk/debug/app-debug.apk
tools_dir="$ANDROID_HOME/build-tools/35.0.0"
"$tools_dir/apksigner" verify "$apk"
python -B tools/build_manifest.py --build build-102 --apk "$apk"
python -B tools/package_release.py --build build-102 --apk "$apk" --out build-102/package --aapt "$tools_dir/aapt"
python -m zipfile -t build-102/package/SnapHeater-U1-1.0.2-tester.zip
```

The default manifest marks a local candidate. The `--prerelease` flag on the packaging command marks a reviewed testing package without publishing it. The archive contains only approved files. A debug certificate can differ between machines. Review the [build metadata](BUILD_PROVENANCE.md) and [hardware gates](SAFETY_STATUS.md) before considering distribution. Nothing in these commands flashes, publishes or installs software.
