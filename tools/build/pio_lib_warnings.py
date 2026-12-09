# PlatformIO post-script: silence the warnings that third-party libraries raise with ESP-IDF 6's GCC 14,
# for those libraries only, so a build shows the warnings of our own code. Vendored MeshCore follows upstream
# (lib/MeshCore/UPSTREAM.md): its warnings are upstream's and are not patched here.
Import("env")

# C and C++ options; CXX only for C++ (NimBLE also compiles C, which would warn about a C++ option).
QUIET = {
    "TinyGPSPlus": ["-Wno-implicit-fallthrough"],
    # A #warning against debug output over native USB CDC (the Heltec); RadioLib's debug output is off.
    "RadioLib": ["-Wno-cpp"],
    # int32_t is long since ESP-IDF 5: %d warns; two unused variables and switch fall-throughs.
    "MeshCore": ["-Wno-format", "-Wno-unused-variable", "-Wno-implicit-fallthrough"],
}
QUIET_CXX = {
    # NimBLEStream::availableForWrite() const hides Print's non-const one (NimBLE-Arduino 2.6).
    "NimBLE-Arduino": ["-Wno-overloaded-virtual"],
}

for builder in env.GetLibBuilders():
    builder.env.Append(CCFLAGS=QUIET.get(builder.name, []), CXXFLAGS=QUIET_CXX.get(builder.name, []))
