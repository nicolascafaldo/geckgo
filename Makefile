# GeckGo GNU Makefile — Hardened Zero-Telemetry Local-Network Browser (Native Wayland)
# Supports: make, sudo make deps, sudo make install, sudo make uninstall, make clean

CXX             ?= g++
PKG_CONFIG      ?= pkg-config
INSTALL         ?= install

PREFIX          ?= /usr
SYSCONFDIR      ?= /etc
DESTDIR         ?=
BUILDDIR        ?= builddir

BINDIR          := $(DESTDIR)$(PREFIX)/bin
DATADIR         := $(DESTDIR)$(PREFIX)/share
GECKGO_PREFDIR  := $(DATADIR)/geckgo/defaults/pref
APPDIR          := $(DATADIR)/applications
METAINFO_DIR    := $(DATADIR)/metainfo
ICONDIR         := $(DATADIR)/icons/hicolor/scalable/apps
DOCDIR          := $(DATADIR)/doc/geckgo
ETC_GECKGO      := $(DESTDIR)$(SYSCONFDIR)/geckgo
ETC_NFTABLES    := $(DESTDIR)$(SYSCONFDIR)/nftables

TARGET          := $(BUILDDIR)/geckgo
OBJ_DIR         := $(BUILDDIR)/obj

PKG_DEPS        := gtk4 webkitgtk-6.0
PKG_CFLAGS      := $(shell $(PKG_CONFIG) --cflags $(PKG_DEPS) 2>/dev/null)
PKG_LIBS        := $(shell $(PKG_CONFIG) --libs $(PKG_DEPS) 2>/dev/null)

COMMON_FLAGS    := -O2 -fPIE -fstack-protector-strong -D_FORTIFY_SOURCE=3 -Wall -Wextra
DEFINES         := -DGECKGO_WAYLAND_ONLY=1 -DGECKGO_STRICT_SAFE_IPS=1 -DGECKGO_ZERO_TELEMETRY=1
CXXFLAGS        := $(COMMON_FLAGS) -std=c++23 -Isrc $(DEFINES) $(PKG_CFLAGS)
LDFLAGS         := -pie $(PKG_LIBS)

CPP_SRCS        := src/main.cpp \
                   src/net/LanGuardObserver.cpp \
                   src/chrome/InternalPages.cpp \
                   src/chrome/BrowserWindow.cpp

CPP_OBJS        := $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(CPP_SRCS))

.PHONY: all check-deps deps install uninstall clean

all: check-deps $(TARGET)

check-deps:
	@command -v $(CXX) >/dev/null 2>&1 || { echo "Error: $(CXX) not found. Run: sudo make deps"; exit 1; }
	@command -v $(PKG_CONFIG) >/dev/null 2>&1 || { echo "Error: pkg-config not found. Run: sudo make deps"; exit 1; }
	@if ! $(PKG_CONFIG) --exists $(PKG_DEPS); then \
		echo "Error: Missing GTK4 / WebKitGTK 6.0 dev packages ($(PKG_DEPS)). Run: sudo make deps"; \
		exit 1; \
	fi

deps:
	@if command -v dnf >/dev/null 2>&1; then \
		dnf install -y gcc-c++ make pkgconf-pkg-config gtk4-devel webkitgtk6.0-devel nftables desktop-file-utils; \
	elif command -v apt-get >/dev/null 2>&1; then \
		apt-get update && apt-get install -y g++ make pkg-config libgtk-4-dev libwebkitgtk-6.0-dev nftables desktop-file-utils; \
	else \
		echo "Please install: g++, make, pkg-config, gtk4, webkitgtk-6.0, nftables, desktop-file-utils"; \
		exit 1; \
	fi

$(OBJ_DIR):
	@mkdir -p $@

$(OBJ_DIR)/%.o: src/%.cpp | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(CPP_OBJS)
	$(CXX) $(CPP_OBJS) $(LDFLAGS) -o $@
	@echo "Built $@ successfully."

install: all
	$(INSTALL) -Dm755 $(TARGET) $(BINDIR)/geckgo
	$(INSTALL) -Dm644 src/prefs/geckgo_hardened.js $(GECKGO_PREFDIR)/geckgo_hardened.js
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
		command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -f -t $(DATADIR)/icons/hicolor || true; \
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
		command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -f -t $(DATADIR)/icons/hicolor || true; \
	fi

clean:
	rm -rf $(BUILDDIR)
