# GeckGo GNU Makefile — Pure Wayland (xdg-shell) + OpenGL ES 2 (EGL) + FreeType2 + WPE WebKit
# Strictly zero GTK, zero GDK, zero Qt, zero MATE, zero X11.
# Supports: make, sudo make deps, sudo make install, sudo make uninstall, make clean

CXX             ?= g++
CC              ?= gcc
PKG_CONFIG      ?= pkg-config
WAYLAND_SCANNER ?= wayland-scanner
INSTALL         ?= install

PREFIX          ?= /usr
SYSCONFDIR      ?= /etc
DESTDIR         ?=
BUILDDIR        ?= builddir

BINDIR          := $(DESTDIR)$(PREFIX)/bin
DATADIR         := $(DESTDIR)$(PREFIX)/share
APPDIR          := $(DATADIR)/applications
METAINFO_DIR    := $(DATADIR)/metainfo
ICONDIR         := $(DATADIR)/icons/hicolor/scalable/apps
DOCDIR          := $(DATADIR)/doc/geckgo
ETC_GECKGO      := $(DESTDIR)$(SYSCONFDIR)/geckgo
ETC_NFTABLES    := $(DESTDIR)$(SYSCONFDIR)/nftables

TARGET          := $(BUILDDIR)/geckgo
PROTO_DIR       := $(BUILDDIR)/protocols
OBJ_DIR         := $(BUILDDIR)/obj

WPE_PREFIX      ?= /opt/geckgo-wpe
PKG_CONFIG_ENV  := PKG_CONFIG_PATH="$(WPE_PREFIX)/lib64/pkgconfig:$(WPE_PREFIX)/lib/pkgconfig:$$PKG_CONFIG_PATH"

PKG_DEPS        := wayland-client wayland-egl egl glesv2 xkbcommon freetype2 fontconfig libcurl
WPE_PKGS        := wpe-webkit-2.0 wpebackend-fdo-1.0
HAS_WPE         := $(shell $(PKG_CONFIG_ENV) $(PKG_CONFIG) --exists $(WPE_PKGS) 2>/dev/null && echo 1 || echo 0)

ifeq ($(HAS_WPE),1)
ALL_PKGS        := $(PKG_DEPS) $(WPE_PKGS)
WPE_DEFINE      := -DGECKGO_HAS_WPE_WEBKIT=1
WPE_RPATH       := -Wl,-rpath,$(WPE_PREFIX)/lib64 -Wl,-rpath,$(WPE_PREFIX)/lib
else
ALL_PKGS        := $(PKG_DEPS)
WPE_DEFINE      := -DGECKGO_HAS_WPE_WEBKIT=0
WPE_RPATH       :=
endif

PKG_CFLAGS      := $(shell $(PKG_CONFIG_ENV) $(PKG_CONFIG) --cflags $(ALL_PKGS) 2>/dev/null)
PKG_LIBS        := $(shell $(PKG_CONFIG_ENV) $(PKG_CONFIG) --libs $(ALL_PKGS) 2>/dev/null)
WL_PROTO_DIR    := $(shell $(PKG_CONFIG) --variable=pkgdatadir wayland-protocols 2>/dev/null)

XDG_SHELL_XML   := $(WL_PROTO_DIR)/stable/xdg-shell/xdg-shell.xml
PROTO_HDR       := $(PROTO_DIR)/xdg-shell-client-protocol.h
PROTO_SRC       := $(PROTO_DIR)/xdg-shell-protocol.c
PROTO_OBJ       := $(OBJ_DIR)/proto_xdg-shell-protocol.o

COMMON_FLAGS    := -O2 -fPIE -fstack-protector-strong -D_FORTIFY_SOURCE=3 -Wall -Wextra
DEFINES         := -DGECKGO_WAYLAND_ONLY=1 -DGECKGO_STRICT_SAFE_IPS=1 -DGECKGO_ZERO_TELEMETRY=1 $(WPE_DEFINE)
CFLAGS          := $(COMMON_FLAGS) -std=c17 -I$(PROTO_DIR) $(PKG_CFLAGS)
CXXFLAGS        := $(COMMON_FLAGS) -std=c++23 -Isrc -I$(PROTO_DIR) $(DEFINES) $(PKG_CFLAGS)
LDFLAGS         := -pie $(WPE_RPATH) $(PKG_LIBS)

CPP_SRCS        := src/main.cpp \
                   src/net/LanGuardObserver.cpp \
                   src/net/LocalHttpClient.cpp \
                   src/render/GlRenderer.cpp \
                   src/wayland/WaylandGlWindow.cpp \
                   src/engine/WpeWebView.cpp \
                   src/chrome/GlBrowserApp.cpp

CPP_OBJS        := $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(CPP_SRCS))

.PHONY: all check-deps deps wpe-engine install uninstall clean

all: check-deps $(TARGET)

check-deps:
	@command -v $(CXX) >/dev/null 2>&1 || { echo "Error: $(CXX) not found. Run: sudo make deps"; exit 1; }
	@command -v $(WAYLAND_SCANNER) >/dev/null 2>&1 || { echo "Error: wayland-scanner not found. Run: sudo make deps"; exit 1; }
	@command -v $(PKG_CONFIG) >/dev/null 2>&1 || { echo "Error: pkg-config not found. Run: sudo make deps"; exit 1; }
	@if ! $(PKG_CONFIG) --exists $(PKG_DEPS); then \
		echo "Error: Missing Wayland/EGL/OpenGL ES/FreeType2/Fontconfig/libcurl dev packages. Run: sudo make deps"; \
		exit 1; \
	fi
	@if [ ! -f "$(XDG_SHELL_XML)" ]; then \
		echo "Error: wayland-protocols xdg-shell.xml not found. Run: sudo make deps"; \
		exit 1; \
	fi

deps:
	@if command -v dnf >/dev/null 2>&1; then \
		dnf install -y gcc gcc-c++ make pkgconf-pkg-config \
			wayland-devel wayland-protocols-devel mesa-libEGL-devel mesa-libGLES-devel \
			libxkbcommon-devel freetype-devel fontconfig-devel libcurl-devel \
			nftables desktop-file-utils; \
		dnf install -y --skip-unavailable wpewebkit-devel wpebackend-fdo-devel libwpe-devel || true; \
	elif command -v apt-get >/dev/null 2>&1; then \
		apt-get update && apt-get install -y gcc g++ make pkg-config \
			libwayland-dev wayland-protocols libegl-dev libgles-dev \
			libxkbcommon-dev libfreetype-dev libfontconfig-dev libcurl4-openssl-dev \
			nftables desktop-file-utils; \
	else \
		echo "Please install: gcc, g++, make, pkg-config, wayland, egl, glesv2, xkbcommon, freetype2, fontconfig, libcurl, wpewebkit, wpebackend-fdo"; \
		exit 1; \
	fi

wpe-engine:
	WPE_PREFIX="$(WPE_PREFIX)" ./scripts/build-wpe-from-source.sh

$(PROTO_DIR) $(OBJ_DIR):
	@mkdir -p $@

$(PROTO_HDR): $(XDG_SHELL_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) client-header $< $@

$(PROTO_SRC): $(XDG_SHELL_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) private-code $< $@

$(PROTO_OBJ): $(PROTO_SRC) $(PROTO_HDR) | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/%.o: src/%.cpp $(PROTO_HDR) | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(PROTO_OBJ) $(CPP_OBJS)
	$(CXX) $(CPP_OBJS) $(PROTO_OBJ) $(LDFLAGS) -o $@
	@echo "Built $@ successfully (pure Wayland + OpenGL ES 2 + FreeType2; WPE WebKit JS/HTML5 engine: $(HAS_WPE); zero GTK/GDK/Qt)."

install: all
	$(INSTALL) -Dm755 $(TARGET) $(BINDIR)/geckgo
	$(INSTALL) -Dm644 packaging/fedora/org.geckgo.Browser.desktop $(APPDIR)/org.geckgo.Browser.desktop
	$(INSTALL) -Dm644 packaging/fedora/org.geckgo.Browser.metainfo.xml $(METAINFO_DIR)/org.geckgo.Browser.metainfo.xml
	$(INSTALL) -Dm644 assets/icons/hicolor/scalable/apps/org.geckgo.Browser.svg $(ICONDIR)/org.geckgo.Browser.svg
	$(INSTALL) -Dm644 README.md $(DOCDIR)/README.md
	$(INSTALL) -Dm644 LICENSE $(DOCDIR)/LICENSE
	$(INSTALL) -Dm644 docs/geckgo-overview.html $(DOCDIR)/geckgo-overview.html
	@if [ ! -f "$(ETC_GECKGO)/safe_ips.conf" ] || [ "$(FORCE_CONFIG)" = "1" ]; then \
		$(INSTALL) -Dm644 packaging/fedora/safe_ips.conf $(ETC_GECKGO)/safe_ips.conf; \
	fi
	@if [ ! -f "$(ETC_NFTABLES)/nftables-geckgo.conf" ] || [ "$(FORCE_CONFIG)" = "1" ]; then \
		$(INSTALL) -Dm644 packaging/fedora/nftables-geckgo.conf $(ETC_NFTABLES)/nftables-geckgo.conf; \
	fi
	@if [ -z "$(DESTDIR)" ]; then \
		command -v desktop-file-validate >/dev/null 2>&1 && desktop-file-validate $(APPDIR)/org.geckgo.Browser.desktop || true; \
		command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database $(APPDIR) || true; \
	fi
	@echo "GeckGo installed to $(BINDIR)/geckgo. Run 'geckgo' or launch from your desktop menu."

uninstall:
	rm -f $(BINDIR)/geckgo
	rm -rf $(DATADIR)/geckgo
	rm -rf $(DOCDIR)
	rm -f $(APPDIR)/org.geckgo.Browser.desktop
	rm -f $(METAINFO_DIR)/org.geckgo.Browser.metainfo.xml
	rm -f $(ICONDIR)/org.geckgo.Browser.svg
	@if [ -z "$(DESTDIR)" ]; then \
		command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database $(APPDIR) || true; \
	fi

clean:
	rm -rf $(BUILDDIR)
