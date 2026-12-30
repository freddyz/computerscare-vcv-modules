# If RACK_DIR is not defined when calling the Makefile, default to two directories above
RACK_DIR ?= ../..

# FLAGS will be passed to both the C and C++ compiler
FLAGS += -Isrc
CFLAGS +=
CXXFLAGS +=

# Careful about linking to shared libraries, since you can't assume much about the user's environment and library search path.
# Static libraries are fine.
LDFLAGS +=

# Add .cpp and .c files to the build
SOURCES += $(filter-out src/test.cpp, $(wildcard src/*.cpp))
SOURCES += $(wildcard src/Beekapoo/*.cpp src/Beekapoo/*/*.cpp)
SOURCES += $(wildcard src/Portaloof/*.cpp)
SOURCES += $(wildcard src/Blunch/*.cpp)
SOURCES += $(wildcard src/BlunchLanguage/*.cpp)

# Add files to the ZIP package when running `make dist`
# The compiled plugin is automatically added.
DISTRIBUTABLES += $(wildcard LICENSE*) res presets manual/*.md manual/images
# Portaloof runtime images
DISTRIBUTABLES += doc/images/computerscare-1.4-all-modules.jpg doc/images/all-computerscare-modules-v1.jpg doc/images/all-computerscare-modules.jpg doc/images/computerscare-poly-utilities.jpg

# Include the VCV Rack plugin Makefile framework
include $(RACK_DIR)/plugin.mk

# Portaloof uses raw OpenGL calls (glBindTexture, glCopyTexSubImage2D, etc.)
# ARCH_WIN is defined by plugin.mk, so this must come after the include.
ifdef ARCH_WIN
LDFLAGS += -lopengl32 -lshell32 -lole32
endif

# Keep AppleDouble metadata out of the SDK's tar archive.
ifdef ARCH_MAC
dist: export COPYFILE_DISABLE = 1
endif

# Rack copies DISTRIBUTABLES verbatim. Keep GitHub's originals in doc/manual.
.PHONY: library-manual
dist: library-manual
library-manual:
	@set -eu; \
	if test -e manual && ! test -f manual/.generated; then \
	  echo "Refusing to replace an existing manual directory" >&2; exit 1; \
	fi; \
	mkdir -p manual; touch manual/.generated; \
	rm -rf manual/*.md manual/images; mkdir -p manual/images; \
	for page in doc/manual/*.md; do \
	  sed -f scripts/docs/library.sed "$$page" > "manual/$${page##*/}"; \
	done; \
	for image in doc/manual/images/*; do \
	  case "$$image" in */panels) continue;; esac; \
	  cp -R "$$image" manual/images/; \
	done
