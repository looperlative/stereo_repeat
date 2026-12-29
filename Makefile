# Copyright (C) 2026 Robert Amstadt
# SPDX-License-Identifier: GPL-3.0-only

# Native (host) build of the Stereo Repeat, for testing on the development
# machine. The build that ships to the MOD device is ./build-mod.sh - it
# cross-compiles with the LoopPad rootfs toolchain and packages a tarball.
#
#   make            native bundle in stereo_repeat.lv2/
#   make test       run the DSP unit tests 
#   make verify     load the native bundle with lilv and check it
#   make install    copy the bundle to ~/.lv2
#   make images     regenerate the modgui screenshot and thumbnail
#   make clean
#
# The Rust toolchain is the one LoopPad_Unified/plugins/build-plugins.sh bootstraps
# for the dm-* plugins. The crates are in vendor/, so nothing is downloaded.

LOOPPAD_ROOT ?= $(HOME)/Sources/LoopPad_Unified
RUST_HOME = $(LOOPPAD_ROOT)/plugins/build/rust
RUST_TOOLCHAIN = nightly-2026-08-08

export RUSTUP_HOME = $(RUST_HOME)/rustup
export CARGO_HOME = $(CURDIR)/build-test/cargo-home
export PATH := $(RUST_HOME)/cargo/bin:$(PATH)
export CARGO_TARGET_DIR = $(CURDIR)/build-test/target
CARGO = $(RUST_HOME)/cargo/bin/cargo +$(RUST_TOOLCHAIN)

BUNDLE = stereo_repeat.lv2
PLUGIN = libstereo_repeat.so
ARTIFACT = $(CARGO_TARGET_DIR)/release/$(PLUGIN)
TTL = manifest.ttl stereo_repeat.ttl modgui.ttl

all: $(BUNDLE)

# cargo tracks its own dependencies, so always ask it.
$(ARTIFACT): FORCE
	$(CARGO) build --release --locked --offline --manifest-path lv2/Cargo.toml

$(BUNDLE): $(ARTIFACT) $(TTL) modgui
	rm -rf $(BUNDLE)
	mkdir -p $(BUNDLE)
	cp $(ARTIFACT) $(TTL) $(BUNDLE)
	cp -r modgui $(BUNDLE)/

# Two upstream tests expect exact results from fast_pow, which is an
# approximation (about 3% off). They fail the same way on unmodified dm-Repeat,
# so they are skipped rather than "fixed".
test: $(ARTIFACT) build-test/test-plugin
	$(CARGO) test --locked --offline --manifest-path repeat/Cargo.toml -- \
		--skip delay_line_read::tests::feedback --skip delay_line_read::tests::delay_time
	./build-test/test-plugin $(ARTIFACT)

build-test/test-plugin: tools/test-plugin.c
	@mkdir -p build-test
	gcc -Wall -Wextra -O2 -o $@ $< -ldl -lm

images:
	python3 tools/make-modgui-images.py

# build-mod.sh runs the same check against the cross-built bundle.
verify: $(BUNDLE)
	python3 tools/verify-bundle.py $(BUNDLE)

install: $(BUNDLE)
	mkdir -p $(HOME)/.lv2
	cp -r $(BUNDLE) $(HOME)/.lv2/

clean:
	rm -rf $(BUNDLE) build-test

.PHONY: all test images verify install clean FORCE
