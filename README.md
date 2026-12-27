# Stereo Repeat

![Stereo Repeat pedal](modgui/screenshot-stereo-repeat.png)

A stereo version of Dave Mollen's [dm-Repeat](https://github.com/davemollen/dm-Repeat),
a multi-tap delay, for the LoopPad / MOD device. It installs alongside dm-Repeat,
not over it: the URI, bundle and `.so` names are all different.

| | |
|---|---|
| URI | `http://looperlative.com/plugins/stereo_repeat` |
| Audio | 2 in, 2 out |
| License | GPL-3.0, inherited from dm-Repeat |

## Where the code comes from

Forked on 2026-12-27 from dm-Repeat commit
`70cfa12f2b80407b7b15c0e220cc285ed226a8fe` (28 Oct 2026). That is newer than the
`d783e32f` LoopPad's `plugins.list` builds; it adds a bypass fade and resets the
delay when the plugin is activated. The LV2 plugin and its DSP are here; the
VST3/CLAP wrapper and the profiling tool are not.

`vendor/` holds the exact dependencies of that commit, so the build needs
nothing from the network.

## What was changed

* **Two channels.** Left and right have their own delay lines and share every
  setting and crossfade.
* **Linked limiter.** The louder side sets the gain for both, so limiting does
  not shift the stereo image.
* **Long repeats are silent.** The buffer holds about 10.9 s at 48 kHz. Repeats
  later than that (low Freq with many Repeats) are left out. dm-Repeat plays
  them at the wrong time or as a constant offset.
* **Cheap un-bypass.** dm-Repeat clears its whole buffer in the audio callback
  when it leaves bypass. Here old samples are marked stale instead.
* **No allocation in the audio callback** when a setting changes.

Otherwise each side is sample for sample what dm-Repeat outputs.

## Controls

| Port | Range | Default | |
|---|---|---|---|
| Freq | 0.1 - 50 Hz | 4 | Repeat rate |
| Repeats | 1 - 24 | 4 | Number of taps; the first is the dry signal |
| Feedback | -125 - 125 % | 100 | Below 100 fades out, above builds up; negative reverses the order |
| Skew | -100 - 100 % | 0 | Spacing speeds up (negative) or slows down (positive) |
| Limiter | off / on | off | Adds 2 ms of latency when on |

## Building

```sh
make test       # unit tests, then checks through the real LV2 entry points
make verify     # build the native bundle and load it with lilv
make images     # regenerate the modgui screenshot and thumbnail

./build-mod.sh                      # cross-build for the device, tarball
./build-mod.sh --deploy root@HOST   # ...and install into /data/mod/lv2
```

After deploying, restart mod-host before mod-ui, or reboot.

The Rust toolchain is borrowed from `~/Sources/LoopPad_Jack2/plugins/build/rust`
(set `LOOPPAD_ROOT` if the tree is elsewhere). `make test` skips two upstream
tests that also fail on unmodified dm-Repeat.

To compare with dm-Repeat, build it natively at the commit above and run:

```sh
./build-test/test-plugin build-test/target/release/libstereo_repeat.so path/to/libdm_repeat.so
```

## Building without the LoopPad system tree

`make` and `build-mod.sh` borrow the Rust toolchain from the LoopPad system's
own build tree, which is not public. With your own nightly Rust (tested with
`nightly-2026-08-08`), build the plugin
binary like this:

```sh
cargo +nightly build --release --locked --manifest-path lv2/Cargo.toml
```

The `Makefile` shows which files go into the finished LV2 bundle.

## Credits

This pedal is a modified version of **[dm-Repeat](https://github.com/davemollen/dm-Repeat)
by Dave Mollen**. The original plugin, its sound and its pedal artwork are their
work. Please see the original project, and support it if you like the pedal.
The changes made here are Robert Amstadt's, and any faults in them are not Dave
Mollen's.

Some of the pictures, such as the footswitch, also appear in
[MOD Audio's mod-ui](https://github.com/mod-audio/mod-ui).

## License

Copyright (C) 2020-2026 Dave Mollen (dm-Repeat)\
Modifications Copyright (C) 2026 Robert Amstadt

GPL-3.0, the license of dm-Repeat. This program is free software: you can redistribute
it and/or modify it under the terms of version 3 of the GNU General Public
License, as published by the Free Software Foundation. It comes with NO
WARRANTY. See [LICENSE](LICENSE). Each source file says whether it is unchanged
from dm-Repeat, modified, or new; the copyright notices at the top of the files were
added here.

The Rust crates in `vendor/` belong to their authors and keep their own
licenses: MIT or Apache-2.0, plus Unicode-3.0 for `unicode-ident`. Most carry
their license files. `lv2-log`, `lv2-patch` and `mod-license` don't; they are part
of [rust-lv2](https://github.com/davemollen/rust-lv2), whose license files are in
[`licenses/rust-lv2`](licenses/rust-lv2).
[`CREDITS.txt`](CREDITS.txt) lists the ones inside the compiled plugin.
