# GeckGo | as in Go tf away.... ;)

**A hardened, zero-telemetry, local-network-only web browser built directly on Mozilla's Gecko engine (`libxul`) for Fedora Linux 44–45 on native Wayland (Linux Kernel 7.3.1+).**

Everything above the core Gecko engine and minimal platform building blocks is 100% custom: a native Wayland CSD shell, a strict default-deny Safe-IP LAN Guard, a Linux Kernel 7.3.1+ Landlock & seccomp-bpf sandbox, custom bookmarking with folders and notes, and a Freedesktop desktop launcher with a custom Gecko emblem.

> For a standalone visual architecture guide with interactive trees and SVG flowcharts, open [`geckgo-overview.html`](./geckgo-overview.html) (or navigate to `geckgo://overview` inside the app).

---

## Core Functions

- **Mozilla Gecko Engine Only (`libxul`)**: Uses Gecko's layout, DOM, SpiderMonkey JS, and WebRender GPU pipeline—stripping out Firefox's XUL/browser UI, Mozilla accounts, Pocket, Sync, Normandy, crash reporters, and background updaters.
- **Strict Safe-IP Default-Deny Allowlist**: Only explicitly approved local IPv4/IPv6 addresses, CIDRs, or local hostnames (`*.local`, `*.home.arpa`, `localhost`) on approved ports may connect. Public WAN addresses are permanently rejected with zero bypass.
- **Zero Telemetry & Zero Logging**: No analytics, no health reports, no Google Fonts/CDN fetches, no session history counters, no request logs, and silent `nftables` `drop` rules with zero packet counters or syslog prefixes.
- **Custom Bookmarks Manager**: Save local services with custom names, folders, notes, quick-launch bookmark bar pinning, reordering, and offline JSON import/export (`geckgo://bookmarks`).
- **Native Wayland & Kernel 7.3.1+ Hardening**: Pure Wayland (`DISPLAY` unset, XWayland blocked) using `xdg-shell`, `wp-fractional-scale-v1`, `linux-dmabuf-v1`, and `linux-drm-syncobj-v1`, isolated via Landlock LSM, seccomp-bpf, and `systemd-run` `geckgo-lan.slice` cgroup rules.
- **Standalone Desktop App & Native Fedora Bundle**: Installable as a standalone desktop window (PWA) or compiled natively on Fedora 44–45 with `sudo make` and `sudo make install`.

---

## How It Works — Flowcharts

### 1. Request & 4-Layer Enforcement Flowchart

Every navigation passes through four independent, defense-in-depth gates before a single packet can leave the host:

```text
  [ User enters URL / clicks Bookmark ]
                    |
                    v
      +----------------------------+
      | Starts with "geckgo://" ?  |--- Yes ---> [ Render built-in internal view ]
      +----------------------------+             (home, network, bookmarks, gecko,
                    |                             desktop, source, overview, settings)
                    No
                    v
      +----------------------------+
      | Public WAN IP or Domain?   |--- Yes ---> [ PERMANENT HARD BLOCK ]
      | (Outside RFC1918 / ULA /   |             (Non-bypassable; zero DNS/TCP
      |  Loopback / Link-Local /   |              egress; silent drop)
      |  *.local / *.home.arpa)    |
      +----------------------------+
                    |
                    No (Local-scope address)
                    v
      +----------------------------+
      | Strict Safe-IP Allowlist   |--- No  ---> [ Blocked Interstitial ]
      | Matches approved host/CIDR |             (Option to approve local host
      | AND allowed port pin?      |              into safe_ips.conf)
      +----------------------------+
                    |
                   Yes
                    v
      +----------------------------+
      | Layer 2: Gecko Necko Hook  |--- Deny --> [ Cancel nsIHttpChannel ]
      | LanGuardObserver checks    |             (NS_ERROR_ABORT)
      | /etc/geckgo/safe_ips.conf  |
      +----------------------------+
                    |
                  Allow
                    v
      +----------------------------+
      | Layer 3 & 4: Kernel 7.3.1+ |--- Deny --> [ Silent Kernel Drop ]
      | Landlock LSM + seccomp-bpf |             (nftables cgroupv2 egress
      | + nftables geckgo-lan.slice|              drop, zero counters/logs)
      +----------------------------+
                    |
                  Allow
                    v
      [ Render Local LAN Service via Gecko WebRender -> Wayland DMA-BUF ]
```

### 2. Native Fedora 44–45 Build & Install Flowchart

```text
  [ Download geckgo-0.1.0-fedora44.tar.gz ]
                    |
                    v
          [ sudo make deps ]
  (Installs gcc-c++, make, wayland-devel,
   wayland-protocols-devel, libseccomp-devel,
   liburing-devel, mesa-libEGL-devel, nftables)
                    |
                    v
             [ sudo make ]
                    |
        +-----------+-----------+
        |                       |
        v                       v
  [ wayland-scanner ]    [ Detect Gecko SDK ]
  Generates C headers    /opt/gecko-sdk/include
  & private-code for:    nsXULAppAPI.h present?
  - xdg-shell                   |
  - fractional-scale     +------+------+
  - linux-dmabuf        Yes            No
  - linux-drm-syncobj    |             |
        |                v             v
        |         Link -lxul    Runtime dlopen()
        |         directly      of libxul.so (-ldl)
        +-----------+-----------+
                    |
                    v
        [ Compile C++23 Binary ]
  -O2 -fPIE -fstack-protector-strong -D_FORTIFY_SOURCE=3
  -DGECKGO_WAYLAND_ONLY=1 -DGECKGO_ZERO_TELEMETRY=1
        -> builddir/geckgo
                    |
                    v
         [ sudo make install ]
  - /usr/bin/geckgo
  - /usr/share/geckgo/defaults/pref/geckgo_hardened.js
  - /etc/geckgo/safe_ips.conf (preserved on upgrade)
  - /etc/nftables/nftables-geckgo.conf (loaded silently)
  - /usr/share/applications/org.geckgo.Browser.desktop
  - /usr/share/metainfo/org.geckgo.Browser.metainfo.xml
  - /usr/share/icons/hicolor/scalable/apps/org.geckgo.Browser.svg
  - /usr/share/doc/geckgo/{README.md,LICENSE,geckgo-overview.html}
                    |
                    v
     [ gtk-launch org.geckgo.Browser ]
  (Runs inside systemd geckgo-lan.slice with DISPLAY unset)
```

---

## Architecture & Directory Trees

### 1. System Layer Tree

```text
GeckGo Runtime Architecture (Fedora Linux 44–45 · Kernel >= 7.3.1)
├── 100% Custom Shell & Chrome Layer
│   ├── WaylandShell (src/wayland/WaylandShell.cpp)
│   │   ├── xdg-shell toplevel & custom CSD headerbar
│   │   ├── wp-fractional-scale-v1 (HiDPI 120ths scaling)
│   │   ├── linux-dmabuf-v1 (zero-copy GPU frame handoff)
│   │   └── linux-drm-syncobj-v1 (explicit GPU timeline sync)
│   ├── GeckGoChrome (src/chrome/GeckGoChrome.cpp)
│   │   ├── Horizontal & vertical tab strip
│   │   ├── Safe-IP omnibar & instant URL evaluation
│   │   ├── Custom bookmarks with folders, notes & JSON sync
│   │   └── Internal routes (geckgo://home, network, bookmarks, gecko, desktop, source, overview, settings)
│   └── LanGuardObserver (src/net/LanGuardObserver.cpp)
│       ├── Strict Safe-IP & CIDR allowlist parser (/etc/geckgo/safe_ips.conf)
│       ├── Port-pin validation
│       └── Permanent WAN & public DNS rejection
│
├── Mozilla Gecko Engine Boundary (External Engine Only)
│   ├── libxul (DOM, CSS layout, HTML5 parser, Necko HTTP)
│   ├── SpiderMonkey (optional JIT disable lockPref)
│   ├── WebRender (GPU compositing via EGL / Wayland DMA-BUF)
│   └── geckgo_hardened.js (telemetry, DoH, WebRTC & sensors locked OFF)
│
└── Fedora 44–45 & Linux Kernel 7.3.1+ Isolation Layer
    ├── Kernel73Sandbox (src/sandbox/Kernel73Sandbox.cpp)
    │   ├── Landlock LSM (filesystem + ABI v4+ TCP confinement)
    │   └── seccomp-bpf syscall filter (blocks ptrace, kexec_load, bpf)
    ├── systemd cgroupv2 slice (geckgo-lan.slice)
    └── nftables egress policy (silent drop for all non-approved targets)
```

### 2. Repository & Native Bundle Tree

```text
geckgo-0.1.0/
├── Makefile                                  # GNU Make build, deps, install, uninstall, clean
├── meson.build                               # Alternative Meson/Ninja build definition
├── meson_options.txt                         # Meson feature options
├── README.md                                 # Project overview, flowcharts, trees & build guide
├── LICENSE                                   # MIT License + Mozilla Gecko MPL-2.0 engine notice
├── docs/
│   └── geckgo-overview.html                  # Self-contained offline HTML guide with SVG diagrams
├── src/
│   ├── main.cpp                              # Entry point (Gecko SDK or runtime dlopen libxul.so)
│   ├── wayland/
│   │   ├── WaylandShell.hpp
│   │   └── WaylandShell.cpp                  # Pure Wayland client + EGL + protocol bindings
│   ├── net/
│   │   ├── LanGuardObserver.hpp
│   │   └── LanGuardObserver.cpp              # Strict Safe-IP / CIDR / port allowlist engine
│   ├── sandbox/
│   │   ├── Kernel73Sandbox.hpp
│   │   └── Kernel73Sandbox.cpp               # Landlock LSM + seccomp-bpf hardening
│   ├── chrome/
│   │   ├── GeckGoChrome.hpp
│   │   └── GeckGoChrome.cpp                  # Custom tab manager, URL routing & poll loop
│   └── prefs/
│       └── geckgo_hardened.js                # Zero-telemetry & Wayland WebRender lockPrefs
├── packaging/
│   └── fedora/
│       ├── safe_ips.conf                     # User-approved local IPs, CIDRs & ports
│       ├── nftables-geckgo.conf              # Silent-drop cgroupv2 firewall ruleset
│       ├── geckgo.spec                       # Fedora RPM packaging spec
│       ├── org.geckgo.Browser.desktop        # Freedesktop application launcher
│       └── org.geckgo.Browser.metainfo.xml   # GNOME Software / KDE Discover AppStream metadata
├── assets/
│   └── icons/hicolor/scalable/apps/
│       └── org.geckgo.Browser.svg            # Scalable Gecko emblem icon
└── scripts/
    └── build-fedora44.sh                     # One-command deps + build + install + launch
```

---

## Quick Start (Fedora Linux 44–45)

Extract the exported bundle from `geckgo://source` or `geckgo://desktop`, then run:

```bash
tar -xzf geckgo-0.1.0-fedora44.tar.gz
cd geckgo-0.1.0
sudo make deps
sudo make
sudo make install
gtk-launch org.geckgo.Browser
```

### GNU Make Targets

| Command | Description |
| :--- | :--- |
| `sudo make deps` | Installs Fedora 44–45 Wayland, EGL, Landlock/seccomp, and nftables build dependencies via `dnf` |
| `sudo make` | Generates Wayland protocol code and compiles hardened C++23 `builddir/geckgo` |
| `sudo make install` | Installs binary, preferences, desktop entry, icon, docs, and config templates (supports `PREFIX=` and `DESTDIR=`) |
| `sudo make uninstall` | Removes installed GeckGo files while preserving `/etc/geckgo/safe_ips.conf` and `/etc/nftables/nftables-geckgo.conf` |
| `make clean` | Removes `builddir/` build artifacts |

---

## License

All custom GeckGo source code, chrome, Wayland host, LAN Guard, Kernel 7.3.1+ confinement, and documentation are licensed under the **MIT License** (see [`LICENSE`](./LICENSE)). Mozilla Gecko (`libxul`) is an external engine dependency licensed separately under the **Mozilla Public License 2.0 (MPL-2.0)**.
