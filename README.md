# WireBridge native runtime

`libwirebridge.so.1` lets language bindings share Wireshark's EPAN registration, packet snapshots, field handling and result validation. This is a runtime library, not a plugin. Only the adapter `.so` goes in Wireshark's `epan/` directory.

## Install a release

Download the package for your distribution from [Releases](https://github.com/IamPierrot/wirebridge-native/releases). Both packages include `libwirebridge.so.1`, the C headers and `wirebridge.pc`. You don't need CMake or a source checkout.

Run the matching command in the download directory, with only one version of the package present:

```sh
# Debian 13 (amd64)
sudo apt install ./wirebridge_*_amd64.deb

# Arch Linux (x86_64)
sudo pacman -U ./wirebridge-*-x86_64.pkg.tar.zst
```

Check the installation with `pkg-config --modversion wirebridge`. The packages require the Wireshark major and minor version they were built against. If your distribution has moved to another version, build from source instead of bypassing dependency checks.

For [WireBridge Go](https://github.com/IamPierrot/wirebridge-go), install Go 1.27.5+ and a C23 compiler, then run these commands in your Go plugin module:

```sh
go get github.com/IamPierrot/wirebridge-go
CGO_ENABLED=1 go build -buildmode=c-shared -o demo.so .
```

## Build from source

Tested target: Linux amd64, Wireshark 5.0. Install matching Wireshark development headers, `pkg-config`, CMake 3.21+ and a C23 compiler. The tests use `tshark` and `text2pcap` as an unprivileged user. No Go or Python installation is required.

```sh
cmake -S . -B build -DCMAKE_INSTALL_PREFIX="$HOME/.local" -DCMAKE_INSTALL_LIBDIR=lib
cmake --build build
ctest --test-dir build --output-on-failure
sh tests/sanitize.sh
cmake --install build
export PKG_CONFIG_PATH="$HOME/.local/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
export LD_LIBRARY_PATH="$HOME/.local/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
pkg-config --modversion wirebridge
```

Keep the library on the dynamic loader's search path when launching Wireshark or TShark. Rebuild the library and adapters together when changing Wireshark major or minor versions.

## Write a binding

[tests/sample.c](tests/sample.c) is a complete C plugin. Build it against the installed library:

```sh
cc -std=gnu23 -fPIC -shared -fvisibility=hidden tests/sample.c -o sample.so $(pkg-config --cflags --libs wirebridge)
```

Include [plugin.h](include/wirebridge/plugin.h) and use `WB_PLUGIN("0.1.0", adapter)` once per plugin. It exports Wireshark's loader symbols and attaches a static [wb_runtime](include/wirebridge/bridge.h) with `WB_ABI_VERSION` and four callbacks:

- `freeze`: publish validated protocols and registry version at EPAN registration. Keep all descriptors, strings and mutable preference storage alive for the process lifetime.
- `dispatch`: receive the local protocol index and heuristic index (`-1` for ordinary dispatch). Borrow the packet for this call only. Return `WB_REJECT` without output or `WB_OK` with a complete batch. Each item uses a zero-based field slot and a depth starting at 1. Bound offsets and lengths by `captured`.
- `reset`: clear capture state at initialization and cleanup.
- `preferences`: copy the current values at handoff; use the supplied local protocol index.

Return a failure status instead of letting language exceptions cross into C. All non-null result pointers freed by `wb_release` (`fields`, `values`, `calls`, `call_text`, `protocol`, `info`) must be separate `malloc`-compatible allocations. Pack nested strings and bytes inside the owning allocation. EPAN calls stay on the host thread.

The [Go binding](https://github.com/IamPierrot/wirebridge-go) uses `go_adapter.h` with cgo's generated exports. The shared library itself has no Go symbols or interpreter dependency.

## Publishing packages

Pull requests and manual runs of **Linux packages** build and test both packages without publishing. To release, set `project(... VERSION ...)` in `CMakeLists.txt` and push the matching `vMAJOR.MINOR.PATCH` tag. The workflow installs each package and loads C and Go plugins in TShark before publishing the two packages and `SHA256SUMS` to GitHub Releases.

## License

[MIT](LICENSE). Wireshark libraries have their own license terms.
