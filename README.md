# Toggle Sprint for mcpelauncher

Java-style sprint toggle for Minecraft Bedrock under mcpelauncher (native mod).

## Build

```sh
cmake -S . -B build-x86_64 \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=x86_64 -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_shared \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-x86_64
```

Output: `build-x86_64/libtogglesprint.so`.
