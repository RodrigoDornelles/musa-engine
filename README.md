# musa-engine
Multiplayer SIMD Simple Engine powered by Wren script

## Dreamcast

```sh
cmake --preset dreamcast
cmake --build --preset dreamcast
```

The build writes `build_dreamcast/musa_dreamcast.elf` and `build_dreamcast/musa_dreamcast.cdi`.

The first build downloads pinned sources and compiles the SH-4 toolchain, KallistiOS and mkdcdisc into `vendor/`. It needs a few gigabytes of disk and takes a long time; later builds reuse them.

Host packages (Debian/Ubuntu): `build-essential git m4 wget xz-utils bzip2 patch meson ninja-build pkg-config`.

Options: `-DMUSA_DREAMCAST_JOBS=N`, `-DMUSA_DREAMCAST_GAME=<dir>`, `-DMUSA_DREAMCAST_SDK=<dir>` to reuse an existing `kos` + `sh-elf` install. The disc image alone is the `cdi` target.
