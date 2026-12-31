# GeckGo GNU Makefile — Pure Wayland (xdg-shell) + OpenGL ES 2 (EGL) Local-Network Browser
# Zero GTK, zero GDK, zero Qt, zero MATE, zero X11.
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

PKG_DEPS        := wayland-client wayland-egl egl glesv2 xkbcommon libcurl
PKG_CFLAGS      := $(shell $(PKG_CONFIG) --cflags $(PKG_DEPS) 2>/dev/null)
PKG_LIBS        := $(shell $(PKG_CONFIG) --libs $(PKG_DEPS) 2>/dev/null)
WL_PROTO_DIR    := $(shell $(PKG_CONFIG) --variable=pkgdatadir wayland-protocols 2>/dev/null)

XDG_SHELL_XML   := $(WL_PROTO_DIR)/stable/xdg-shell/xdg-shell.xml
PROTO_HDR       := $(PROTO_DIR)/xdg-shell-client-protocol.h
PROTO_SRC       := $(PROTO_DIR)/xdg-shell-protocol.c
PROTO_OBJ       := $(OBJ_DIR)/proto_xdg-shell-protocol.o

COMMON_FLAGS    := -O2 -fPIE -fstack-protector-strong -D_FORTIFY_SOURCE=3 -Wall -Wextra
DEFINES         := -DGECKGO_WAYLAND_ONLY=1 -DGECKGO_STRICT_SAFE_IPS=1 -DGECKGO_ZERO_TELEMETRY=1
CFLAGS          := $(COMMON_FLAGS) -std=c17 -I$(PROTO_DIR) $(PKG_CFLAGS)
CXXFLAGS        := $(COMMON_FLAGS) -std=c++23 -Isrc -I$(PROTO_DIR) $(DEFINES) $(PKG_CFLAGS)
LDFLAGS         := -pie $(PKG_LIBS)

CPP_SRCS        := src/main.cpp \
                   src/net/LanGuardObserver.cpp \
                   src/net/LocalHttpClient.cpp \
                   src/render/Canvas2D.cpp \
                   src/wayland/WaylandGlWindow.cpp \
                   src/chrome/GlBrowserApp.cpp

CPP_OBJS        := $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(CPP_SRCS))

.PHONY: all check-deps deps install uninstall clean

all: check-deps $(TARGET)

check-deps:
	@command -v $(CXX) >/dev/null 2>&1 || { echo "Error: $(CXX) not found. Run: sudo make deps"; exit 1; }
	@command -v $(WAYLAND_SCANNER) >/dev/null 2>&1 || { echo "Error: wayland-scanner not found. Run: sudo make deps"; exit 1; }
	@command -v $(PKG_CONFIG) >/dev/null 2>&1 || { echo "Error: pkg-config not found. Run: sudo make deps"; exit 1; }
	@if ! $(PKG_CONFIG) --exists $(PKG_DEPS); then \
		echo "Error: Missing Wayland/EGL/OpenGL ES/xkbcommon/libcurl dev packages ($(PKG_DEPS)). Run: sudo make deps"; \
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
			libxkbcommon-devel libcurl-devel nftables desktop-file-utils; \
	elif command -v apt-get >/dev/null 2>&1; then \
		apt-get update && apt-get install -y gcc g++ make pkg-config \
			libwayland-dev wayland-protocols libegl-dev libgles-dev \
			libxkbcommon-dev libcurl4-openssl-dev nftables desktop-file-utils; \
	else \
		echo "Please install: gcc, g++, make, pkg-config, wayland-client, wayland-protocols, egl, glesv2, xkbcommon, libcurl"; \
		exit 1; \
	fi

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
	@echo "Built $@ successfully (pure Wayland xdg-shell + OpenGL ES 2, zero GTK/GDK/Qt)."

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
