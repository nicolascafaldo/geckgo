# GeckGo GNU Makefile — Fedora Linux 44–45 (Kernel >= 7.3.1, Wayland Native)
# Supports: make, sudo make, sudo make install, sudo make uninstall, make deps, make clean

CXX             ?= g++
CC              ?= gcc
PKG_CONFIG      ?= pkg-config
WAYLAND_SCANNER ?= wayland-scanner
INSTALL         ?= install

PREFIX          ?= /usr
SYSCONFDIR      ?= /etc
DESTDIR         ?=
BUILDDIR        ?= builddir
GECKO_SDK_DIR   ?= /opt/gecko-sdk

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
PROTO_DIR       := $(BUILDDIR)/protocols
OBJ_DIR         := $(BUILDDIR)/obj

PKG_DEPS        := wayland-client wayland-egl egl gbm libdrm xkbcommon dbus-1 libseccomp liburing
PKG_CFLAGS      := $(shell $(PKG_CONFIG) --cflags $(PKG_DEPS) 2>/dev/null)
PKG_LIBS        := $(shell $(PKG_CONFIG) --libs $(PKG_DEPS) 2>/dev/null)
WL_PROTO_DIR    := $(shell $(PKG_CONFIG) --variable=pkgdatadir wayland-protocols 2>/dev/null)

# Detect optional Mozilla Gecko SDK headers (otherwise runtime dlopen of libxul.so is used)
HAS_GECKO_SDK   := $(shell [ -f "$(GECKO_SDK_DIR)/include/nsXULAppAPI.h" ] && echo 1 || echo 0)
ifeq ($(HAS_GECKO_SDK),1)
GECKO_CXXFLAGS  := -DGECKGO_HAS_GECKO_SDK=1 -I$(GECKO_SDK_DIR)/include -I$(GECKO_SDK_DIR)/include/nspr -I$(GECKO_SDK_DIR)/include/nss
GECKO_LDFLAGS   := -L$(GECKO_SDK_DIR)/lib -Wl,-rpath,$(GECKO_SDK_DIR)/lib -lxul -lmozglue -lnspr4 -lnss3
else
GECKO_CXXFLAGS  := -DGECKGO_HAS_GECKO_SDK=0
GECKO_LDFLAGS   := -ldl
endif

COMMON_FLAGS    := -O2 -fPIE -fstack-protector-strong -D_FORTIFY_SOURCE=3 -Wall -Wextra
DEFINES         := -DGECKGO_WAYLAND_ONLY=1 -DGECKGO_STRICT_SAFE_IPS=1 -DGECKGO_ZERO_TELEMETRY=1 \
                   -DGECKGO_MIN_KERNEL_MAJOR=7 -DGECKGO_MIN_KERNEL_MINOR=3 -DGECKGO_MIN_KERNEL_PATCH=1
CFLAGS          := $(COMMON_FLAGS) -std=c17 -I$(PROTO_DIR) $(PKG_CFLAGS)
CXXFLAGS        := $(COMMON_FLAGS) -std=c++23 -Isrc -I$(PROTO_DIR) $(DEFINES) $(PKG_CFLAGS) $(GECKO_CXXFLAGS)
LDFLAGS         := -pie $(PKG_LIBS) $(GECKO_LDFLAGS) -lm

XDG_SHELL_XML   := $(WL_PROTO_DIR)/stable/xdg-shell/xdg-shell.xml
FRAC_SCALE_XML  := $(WL_PROTO_DIR)/staging/fractional-scale/fractional-scale-v1.xml
DMABUF_XML      := $(if $(wildcard $(WL_PROTO_DIR)/stable/linux-dmabuf/linux-dmabuf-v1.xml),$(WL_PROTO_DIR)/stable/linux-dmabuf/linux-dmabuf-v1.xml,$(WL_PROTO_DIR)/unstable/linux-dmabuf/linux-dmabuf-unstable-v1.xml)
SYNCOBJ_XML     := $(WL_PROTO_DIR)/staging/linux-drm-syncobj/linux-drm-syncobj-v1.xml

PROTO_HDRS      := $(PROTO_DIR)/xdg-shell-client-protocol.h \
                   $(PROTO_DIR)/fractional-scale-v1-client-protocol.h \
                   $(PROTO_DIR)/linux-dmabuf-v1-client-protocol.h \
                   $(PROTO_DIR)/linux-drm-syncobj-v1-client-protocol.h

PROTO_SRCS      := $(PROTO_DIR)/xdg-shell-protocol.c \
                   $(PROTO_DIR)/fractional-scale-v1-protocol.c \
                   $(PROTO_DIR)/linux-dmabuf-v1-protocol.c \
                   $(PROTO_DIR)/linux-drm-syncobj-v1-protocol.c

PROTO_OBJS      := $(patsubst $(PROTO_DIR)/%.c,$(OBJ_DIR)/proto_%.o,$(PROTO_SRCS))

CPP_SRCS        := src/main.cpp \
                   src/wayland/WaylandShell.cpp \
                   src/net/LanGuardObserver.cpp \
                   src/sandbox/Kernel73Sandbox.cpp \
                   src/chrome/GeckGoChrome.cpp

CPP_OBJS        := $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(CPP_SRCS))

.PHONY: all check-deps deps install uninstall clean

all: check-deps $(TARGET)

check-deps:
	@command -v $(CXX) >/dev/null 2>&1 || { echo "Error: $(CXX) not found. Run: sudo make deps"; exit 1; }
	@command -v $(WAYLAND_SCANNER) >/dev/null 2>&1 || { echo "Error: wayland-scanner not found. Run: sudo make deps"; exit 1; }
	@command -v $(PKG_CONFIG) >/dev/null 2>&1 || { echo "Error: pkg-config not found. Run: sudo make deps"; exit 1; }
	@if ! $(PKG_CONFIG) --exists $(PKG_DEPS); then \
		echo "Error: Missing Fedora Wayland/Kernel dev packages. Run: sudo make deps"; \
		exit 1; \
	fi
	@if [ ! -f "$(XDG_SHELL_XML)" ]; then \
		echo "Error: wayland-protocols XML files not found. Run: sudo make deps"; \
		exit 1; \
	fi

deps:
	dnf install -y gcc gcc-c++ make meson ninja-build pkgconf-pkg-config \
		wayland-devel wayland-protocols-devel mesa-libEGL-devel mesa-libgbm-devel \
		libdrm-devel libxkbcommon-devel dbus-devel avahi-devel libseccomp-devel \
		liburing-devel nftables desktop-file-utils

$(PROTO_DIR) $(OBJ_DIR):
	@mkdir -p $@

$(PROTO_DIR)/xdg-shell-client-protocol.h: $(XDG_SHELL_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) client-header $< $@

$(PROTO_DIR)/xdg-shell-protocol.c: $(XDG_SHELL_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) private-code $< $@

$(PROTO_DIR)/fractional-scale-v1-client-protocol.h: $(FRAC_SCALE_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) client-header $< $@

$(PROTO_DIR)/fractional-scale-v1-protocol.c: $(FRAC_SCALE_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) private-code $< $@

$(PROTO_DIR)/linux-dmabuf-v1-client-protocol.h: $(DMABUF_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) client-header $< $@

$(PROTO_DIR)/linux-dmabuf-v1-protocol.c: $(DMABUF_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) private-code $< $@

$(PROTO_DIR)/linux-drm-syncobj-v1-client-protocol.h: $(SYNCOBJ_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) client-header $< $@

$(PROTO_DIR)/linux-drm-syncobj-v1-protocol.c: $(SYNCOBJ_XML) | $(PROTO_DIR)
	$(WAYLAND_SCANNER) private-code $< $@

$(OBJ_DIR)/proto_%.o: $(PROTO_DIR)/%.c $(PROTO_HDRS) | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/%.o: src/%.cpp $(PROTO_HDRS) | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(PROTO_OBJS) $(CPP_OBJS)
	$(CXX) $(CPP_OBJS) $(PROTO_OBJS) $(LDFLAGS) -o $@
	@echo "Built $@ successfully (Gecko SDK direct link: $(HAS_GECKO_SDK))."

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
		command -v nft >/dev/null 2>&1 && [ "$$(id -u)" -eq 0 ] && nft -f $(ETC_NFTABLES)/nftables-geckgo.conf || true; \
	fi
	@echo "GeckGo installed to $(BINDIR)/geckgo. Launch via desktop menu or: gtk-launch org.geckgo.Browser"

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
