# Wrapper around CMake, so `make`, `make install` and friends keep working.
# The build itself is defined in CMakeLists.txt. GNU make only, so run it as `gmake` on the BSDs.

CMAKE       ?= cmake
TAR         ?= tar
# /usr/local outside Linux, where the base system owns /usr
PREFIX      ?= $(if $(filter Linux,$(shell uname -s)),/usr,/usr/local)
# -j<N> from the command line, else the number of CPUs
JOBS        := $(or $(patsubst -j%,%,$(filter -j%,$(MAKEFLAGS))),$(shell nproc 2>/dev/null || getconf _NPROCESSORS_ONLN 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4))

NAME    := customfetch
VERSION := $(shell sed -n -e 's/^project.customfetch VERSION \([0-9.]*\).*/\1/p' -e 's/^set.PROJECT_VERSION_SUFFIX "\(.*\)".*/\1/p' CMakeLists.txt | tr -d '\n')

DEBUG           ?= OFF
DISABLE_PLUGINS ?= OFF
BUILD_TESTS     ?= OFF

# Non-empty if the argument is a true value
is-on = $(filter 1 ON On on YES Yes yes TRUE True true Y y,$(1))

ifneq ($(call is-on,$(DEBUG)),)
    BUILDDIR   := build/debug
    BUILD_TYPE := Debug
else
    BUILDDIR   := build/release
    BUILD_TYPE := Release
endif

CMAKE_CONFIGURE_FLAGS := \
    -S . -B $(BUILDDIR) \
    -DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
    -DDISABLE_PLUGINS=$(DISABLE_PLUGINS) \
    -DBUILD_TESTS=$(BUILD_TESTS) \
    -DCMAKE_INSTALL_PREFIX=$(PREFIX)

# The flags of the last configure, so switching e.g. BUILD_TESTS on an existing build folder re-configures it
CONFIGURE_STAMP := $(BUILDDIR)/.configure-flags
ifneq ($(shell cat $(CONFIGURE_STAMP) 2>/dev/null),$(CMAKE_CONFIGURE_FLAGS))
    $(shell mkdir -p $(BUILDDIR) && echo '$(CMAKE_CONFIGURE_FLAGS)' > $(CONFIGURE_STAMP))
endif

.PHONY: all configure build test clean distclean dist genver updatever install uninstall

all: build

# Configure on the first build and when CMakeLists.txt or the flags above change. CMake
# re-configures itself for anything else
$(BUILDDIR)/CMakeCache.txt: CMakeLists.txt $(CONFIGURE_STAMP)
	$(CMAKE) $(CMAKE_CONFIGURE_FLAGS)

configure: $(BUILDDIR)/CMakeCache.txt

build: configure
	$(CMAKE) --build $(BUILDDIR) --parallel $(JOBS)

# Needs BUILD_TESTS=1, which re-configures the build folder if it was off
test: build
	cd $(BUILDDIR) && ctest -V

genver:
	./scripts/generateVersion.sh

# Keeps the CMake cache, so the next build doesn't re-configure
clean:
	$(CMAKE) --build $(BUILDDIR) --target clean

distclean:
	rm -rf build
	find . -type f -name "*.tar.gz" -delete
	find src libcufetch cufetchpm -type f \( -name "*.o" -o -name "*.a" -o -name "*.so" -o -name "*.dylib" \) -delete

# The installed tree (binaries, libcufetch, data files) as $(NAME)-v$(VERSION).tar.gz
dist: build
	rm -rf $(BUILDDIR)/dist
	DESTDIR=$(CURDIR)/$(BUILDDIR)/dist $(CMAKE) --install $(BUILDDIR) --prefix $(PREFIX)
	$(TAR) -zcf $(NAME)-v$(VERSION).tar.gz -C $(BUILDDIR)/dist .

# Honors DESTDIR for staged installs, e.g. `make install DESTDIR=pkgdir`
install: build
	$(CMAKE) --install $(BUILDDIR) --prefix $(PREFIX)

# Removes the files the last `make install` put in place, then our folders if they're empty. The manifest
# leaves DESTDIR out, so pass the same DESTDIR as to `make install`
uninstall:
	@test -f $(BUILDDIR)/install_manifest.txt || { \
	    echo "$(BUILDDIR)/install_manifest.txt, the list of what to remove, doesn't exist."; \
	    echo "Run 'make install' with the same PREFIX and DESTDIR as before to get it, then this again"; \
	    exit 1; }
	sed 's|^|$(DESTDIR)|' $(BUILDDIR)/install_manifest.txt | tr '\n' '\0' | xargs -0 rm -f
	@for dir in share/$(NAME)/ascii share/$(NAME)/examples share/$(NAME) share/licenses/$(NAME) \
	    include/libcufetch/fmt include/libcufetch/util include/libcufetch; do \
	    rmdir "$(DESTDIR)$(PREFIX)/$${dir:?}" 2>/dev/null || true; done

# -i.bak + rm instead of plain -i, which BSD and macOS sed don't take
updatever:
	sed -i.bak 's#-DVERSION=".*"#-DVERSION="$(VERSION)"#' compile_flags.txt
	sed -i.bak 's#version = ".*";#version = "$(VERSION)";#' flake.nix
	rm -f compile_flags.txt.bak flake.nix.bak
