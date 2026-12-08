# host/Makefile - build the reused port/ backend + the port3 adapter layer.
#
#   make -C host            # syntax-check the backend + adapters (no link)
#   make -C host engine     # link the full native engine -> host/build/fd2engine
#   make -C host dist       # optimized + stripped release binary (for packaging)
#   make -C host clean
#
# The engine = port3's restored game C (src/) + the host backend/adapters.
# Portable across Linux, macOS and (with the right libs) the BSDs:
#   - sokol picks its own backend: Metal on macOS, OpenGL core elsewhere
#     (Windows uses build.ps1 / MSVC, not this Makefile).
#   - platform_posix.c falls back to the portable paths on non-Linux.
#
# The data-segment image (src/fd2_image.c) is generated from the user's own
# FD2.EXE by tools/prepare_image.py, so it is not in the repository.  Set
# FD2_EXE=/path/to/FD2.EXE if it is not ./FD2.EXE.

CC      ?= cc
PYTHON  ?= python3

UNAME_S := $(shell uname -s)

# -O2 matches the Windows build (/O2).  The default build keeps -g so a hang or
# crash still gives usable backtraces; `make dist` drops it (see DIST below).
BASE_CFLAGS ?= -O2 -std=gnu11 -Wall -D_FILE_OFFSET_BITS=64 -pthread
CFLAGS   ?= $(BASE_CFLAGS) -g
CPPFLAGS ?= -I. -I../src -I../src/game -I../src/include -Ivendor/sokol

# DIST=1 (used by `make dist`): release flavour for the prebuilt assets.
#   -DNDEBUG               : sokol compiles out its validation/debug layer, the
#                            same thing build.ps1 does with MSVC (/DNDEBUG).
#   -ffunction-sections -fdata-sections + dead-strip : drop unreachable code/rodata.
#   ELF:      -Wl,--gc-sections -Wl,-s
#   macOS:    -Wl,-dead_strip -Wl,-x   (ld64 has no --gc-sections)
# A -g build is ~2.6 MB / 1.1 MB packed, this one ~0.5 MB.
DIST_LDFLAGS :=
ifeq ($(DIST),1)
  # (a CFLAGS passed on the command line is overridden: dist means "-O2, no -g".)
  override CFLAGS := $(BASE_CFLAGS) -DNDEBUG -ffunction-sections -fdata-sections
  ifeq ($(UNAME_S),Darwin)
    DIST_LDFLAGS += -Wl,-dead_strip -Wl,-x
  else
    DIST_LDFLAGS += -Wl,--gc-sections -Wl,-s
  endif
endif

ifeq ($(UNAME_S),Darwin)
  # sokol_app/gfx/audio use Cocoa + Metal + CoreAudio on macOS. The sokol
  # implementation must be an Objective-C translation unit there (AppKit/Metal),
  # so compile sokol_impl.m instead of the plain C body.
  CFLAGS         += -DSOKOL_METAL
  SOKOL_IMPL_SRC := sokol_impl.m
  HOST_LIBS      := -framework Cocoa -framework QuartzCore -framework Metal \
                    -framework MetalKit -framework AudioToolbox -framework CoreAudio \
                    -framework Foundation -lm -pthread
else
  # Linux (and the default): sokol_app/audio use X11 + ALSA, sokol_gfx GL core.
  CFLAGS         += -DSOKOL_GLCORE
  SOKOL_IMPL_SRC := sokol_impl.c
  HOST_LIBS      := -lX11 -lXi -lXcursor -lGL -lasound -ldl -lm -lpthread
endif

# FM core: Nuked OPL3 (YMF262), matching the SBPRO2.MDI driver selected by
# MDI.INI.  Sources are vendored under opl3/ (LGPL-2.1, see its LICENSE).
HOST_SRCS := host_args.c synth.c ail_timbres.c audio_sokol.c xmidi.c keys.c \
             opl3/nukedopl3.c opl3/opl3_emu.c \
             platform_posix.c render_sokol.c $(SOKOL_IMPL_SRC) \
             fd2_audio.c fd2_video.c fd2_platform.c fd2_kernel.c main_sokol.c

# Restored game + generated tables/images.
GAME_SRCS := $(wildcard ../src/game/*.c) \
             ../src/fd2_native.c ../src/fd2_dispatch.c \
             ../src/fd2_image.c ../src/fd2_relocate.c

# Windows-only files (render_gdi.c / keys_win32.c / platform_win32.c) excluded.
CHECK_SRCS := $(filter-out main_sokol.c,$(HOST_SRCS))

.PHONY: all check keytest objs engine dist image clean
all: check

# Generate src/fd2_image.c from the user's FD2.EXE (or reuse analysis/seg_*.bin).
image:
	@$(PYTHON) ../tools/prepare_image.py || \
	  { echo "tools/prepare_image.py failed (need FD2.EXE; see EXTERNAL_ARTIFACTS.md)"; exit 1; }

check: image
	@set -e; for f in $(CHECK_SRCS); do \
	  printf '%-18s ' $$f; \
	  err=$$($(CC) $(CPPFLAGS) $(CFLAGS) -fsyntax-only $$f 2>&1 | grep -c error: || true); \
	  echo "errors=$$err"; test $$err -eq 0; \
	done
	@set -e; for f in $(GAME_SRCS); do \
	  printf '%-18s ' $$f; \
	  err=$$($(CC) $(CPPFLAGS) $(CFLAGS) -fsyntax-only $$f 2>&1 | grep -c error: || true); \
	  echo "errors=$$err"; test $$err -eq 0; \
	done

engine: image
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DIST_LDFLAGS) -o build/fd2engine \
	  $(HOST_SRCS) $(GAME_SRCS) $(HOST_LIBS)
	@echo "linked: host/build/fd2engine"
	@ls -l build/fd2engine

# Pin the modified-F-key scan codes (hidden shops) and the Ctrl/Alt-over-Shift
# precedence that lets "Ctrl+Shift+F2" stand in for a desktop-grabbed Ctrl+F2.
keytest:
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/keys_mod_check \
	  ../tools/tests/keys_mod_check.c keys.c
	@./build/keys_mod_check

# Release build for the prebuilt Linux/macOS asset (see DIST above).
dist:
	$(MAKE) engine DIST=1 PYTHON="$(PYTHON)"

clean:
	@rm -rf build
