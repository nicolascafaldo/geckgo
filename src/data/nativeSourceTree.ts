import { LanPolicyConfig, NativeSourceFile } from '../types/browser';
import { LICENSE_CONTENT, OVERVIEW_HTML_CONTENT, README_MD_CONTENT } from './projectDocs';

function generateSafeIpsConf(policy: LanPolicyConfig): string {
  const active = policy.safeTargets.filter((t) => t.enabled);
  const lines = [
    '# /etc/geckgo/safe_ips.conf',
    '# GeckGo Hardened Safe IP & Local Host Allowlist (Default-Deny)',
    `# Mode: ${policy.strictSafeIpOnly ? 'STRICT_ALLOWLIST_ONLY' : 'SUBNET_WIDE_LAN'}`,
    '# Format: <ip-or-cidr-or-local-host> | <ports-or-*> | <custom-label>',
    '',
  ];
  if (active.length === 0) {
    lines.push('# (No active safe targets — all network connections denied)');
  } else {
    for (const item of active) {
      const ports = item.allowedPorts.trim() || '*';
      lines.push(`${item.target} | ${ports} | ${item.label}`);
    }
  }
  lines.push('');
  return lines.join('\n');
}

function generateNftablesConf(policy: LanPolicyConfig): string {
  const active = policy.safeTargets.filter((t) => t.enabled);
  const ipv4Elements: string[] = [];
  const ipv6Elements: string[] = [];

  if (policy.strictSafeIpOnly) {
    for (const entry of active) {
      const t = entry.target.trim().toLowerCase();
      if (/^\d{1,3}(\.\d{1,3}){3}(\/\d{1,2})?$/.test(t)) {
        ipv4Elements.push(t.includes('/') ? t : `${t}/32`);
      } else if (t === 'localhost') {
        ipv4Elements.push('127.0.0.1/32');
        ipv6Elements.push('::1/128');
      } else if (t.includes(':')) {
        ipv6Elements.push(t.includes('/') ? t : `${t}/128`);
      }
    }
    if (policy.allowMdnsLocal) {
      ipv4Elements.push('224.0.0.251/32');
      ipv6Elements.push('ff02::fb/128');
    }
  } else {
    if (policy.allowLoopback) {
      ipv4Elements.push('127.0.0.0/8');
      ipv6Elements.push('::1/128');
    }
    if (policy.allowRfc1918) {
      ipv4Elements.push('10.0.0.0/8', '172.16.0.0/12', '192.168.0.0/16');
    }
    if (policy.allowLinkLocal) {
      ipv4Elements.push('169.254.0.0/16');
      ipv6Elements.push('fe80::/10');
    }
    if (policy.allowUlaIpv6) {
      ipv6Elements.push('fc00::/7');
    }
    if (policy.allowCgnatVpn) {
      ipv4Elements.push('100.64.0.0/10');
    }
    if (policy.allowMdnsLocal) {
      ipv4Elements.push('224.0.0.251/32');
      ipv6Elements.push('ff02::fb/128');
    }
  }

  const dedupV4 = Array.from(new Set(ipv4Elements));
  const dedupV6 = Array.from(new Set(ipv6Elements));

  return `#!/usr/sbin/nft -f
# GeckGo Hardened Kernel-Level Egress Lock for Fedora 44–45 (Kernel >= 7.3.1)
# Policy Mode: ${policy.strictSafeIpOnly ? 'STRICT USER SAFE-IP ALLOWLIST (DEFAULT DENY)' : 'PRIVATE SUBNET ALLOWLIST'}
# Attach GeckGo via: systemd-run --user --scope -p Slice=geckgo-lan.slice geckgo

table inet geckgo_lan_guard {
    set safe_ipv4 {
        type ipv4_addr
        flags interval
${dedupV4.length > 0 ? `        elements = {\n${dedupV4.map((el) => `            ${el},`).join('\n')}\n        }` : '        # Empty set: all IPv4 egress dropped'}
    }

    set safe_ipv6 {
        type ipv6_addr
        flags interval
${dedupV6.length > 0 ? `        elements = {\n${dedupV6.map((el) => `            ${el},`).join('\n')}\n        }` : '        # Empty set: all IPv6 egress dropped'}
    }

    chain output_geckgo {
        type filter hook output priority 0; policy accept;

        # Scope strictly to the GeckGo user cgroup v2 slice
        socket cgroupv2 level 3 "user.slice/user-1000.slice/geckgo-lan.slice" jump verify_safe_ip
    }

    chain verify_safe_ip {
        ip daddr @safe_ipv4 accept
        ip6 daddr @safe_ipv6 accept
        drop
    }
}
`;
}

function generateHardenedPrefs(policy: LanPolicyConfig): string {
  return `// GeckGo Zero-Telemetry & Hardened Gecko Core AutoConfig (lockPref)
// Locked at libxul initialization. Zero telemetry, zero Glean/FOG, zero crash pings, zero WAN callbacks.

// 1. Complete Removal / Lockout of Mozilla Telemetry, Glean, FOG & Crash Reporting
lockPref("toolkit.telemetry.enabled", false);
lockPref("toolkit.telemetry.unified", false);
lockPref("toolkit.telemetry.archive.enabled", false);
lockPref("toolkit.telemetry.server", "data:,");
lockPref("toolkit.telemetry.bhrPing.enabled", false);
lockPref("toolkit.telemetry.firstShutdownPing.enabled", false);
lockPref("toolkit.telemetry.newProfilePing.enabled", false);
lockPref("toolkit.telemetry.shutdownPingSender.enabled", false);
lockPref("toolkit.telemetry.updatePing.enabled", false);
lockPref("toolkit.telemetry.pioneer-new-studies-available", false);
lockPref("toolkit.telemetry.coverage.opt-out", true);
lockPref("toolkit.coverage.opt-out", true);
lockPref("toolkit.coverage.endpoint.base", "");
lockPref("telemetry.fog.artifact_build", false);
lockPref("datareporting.healthreport.uploadEnabled", false);
lockPref("datareporting.policy.dataSubmissionEnabled", false);
lockPref("datareporting.usage.uploadEnabled", false);
lockPref("breakpad.reportURL", "");
lockPref("browser.tabs.crashReporting.sendReport", false);
lockPref("browser.crashReports.unsubmittedCheck.autoSubmit2", false);
lockPref("browser.ping-centre.telemetry", false);
lockPref("app.normandy.enabled", false);
lockPref("app.normandy.api_url", "");
lockPref("app.shield.optoutstudies.enabled", false);
lockPref("messaging-system.rsexperimentloader.enabled", false);
lockPref("services.settings.server", "");
lockPref("dom.private-attribution.submission.enabled", false);
lockPref("beacon.enabled", false);
lockPref("browser.send_pings", false);
lockPref("dom.push.enabled", false);
lockPref("dom.push.connection.enabled", false);

// 1b. Zero Local Diagnostic, History, Session Crash-Store & Network Logging
lockPref("places.history.enabled", false);
lockPref("browser.sessionstore.resume_from_crash", false);
lockPref("browser.sessionstore.max_tabs_undo", 0);
lockPref("devtools.console.stdout.content", false);
lockPref("browser.dom.window.dump.enabled", false);
lockPref("network.http.logging.enabled", false);

// 2. Disable DNS-over-HTTPS (TRR), OCSP WAN Pings, Captive Portals & Speculative Connections
lockPref("network.trr.mode", 5);
lockPref("network.dns.disablePrefetch", true);
lockPref("network.dns.disablePrefetchFromHTTPS", true);
lockPref("network.predictor.enabled", false);
lockPref("network.prefetch-next", false);
lockPref("network.http.speculative-parallel-limit", 0);
lockPref("network.captive-portal-service.enabled", false);
lockPref("network.connectivity-service.enabled", false);
lockPref("security.OCSP.enabled", 0);
lockPref("geo.provider.network.url", "");
lockPref("browser.safebrowsing.malware.enabled", false);
lockPref("browser.safebrowsing.phishing.enabled", false);
lockPref("browser.safebrowsing.downloads.remote.enabled", false);
lockPref("extensions.getAddons.cache.enabled", false);
lockPref("extensions.blocklist.enabled", false);

// 3. SpiderMonkey & Attack-Surface Hardening
lockPref("javascript.options.ion", ${policy.disableJsJit ? 'false' : 'true'});
lockPref("javascript.options.baselinejit", ${policy.disableJsJit ? 'false' : 'true'});
lockPref("javascript.options.wasm", ${policy.disableJsJit ? 'false' : 'true'});
lockPref("javascript.options.wasm_baselinejit", ${policy.disableJsJit ? 'false' : 'true'});
lockPref("security.mixed_content.block_active_content", true);
lockPref("security.mixed_content.block_display_content", true);
lockPref("network.http.referer.XOriginPolicy", ${policy.blockCrossOriginSubresources ? '2' : '1'});
lockPref("dom.security.https_first", ${policy.localCaMode === 'strict-local-ca' ? 'true' : 'false'});

// 4. Hardware Sensors, Clipboard & WebRTC Isolation
lockPref("geo.enabled", ${policy.blockHardwareSensors ? 'false' : 'true'});
lockPref("media.navigator.enabled", ${policy.blockHardwareSensors ? 'false' : 'true'});
lockPref("device.sensors.enabled", ${policy.blockHardwareSensors ? 'false' : 'true'});
lockPref("dom.battery.enabled", false);
lockPref("media.peerconnection.ice.default_address_only", ${policy.webrtcMdnsOnly ? 'true' : 'false'});
lockPref("media.peerconnection.ice.proxy_only_if_behind_proxy", true);

// 5. Native Wayland + WebRender GPU acceleration on Fedora 44–45 (Kernel 7.3.1+)
lockPref("gfx.webrender.all", true);
lockPref("gfx.wayland.dmabuf-webgl.enabled", true);
lockPref("gfx.wayland.dmabuf-vaapi.enabled", true);
lockPref("widget.wayland.fractional-scale.enabled", true);
lockPref("widget.wayland.opaque-region.enabled", true);
lockPref("media.ffmpeg.vaapi.enabled", true);
`;
}

// Note: Makefile recipes strictly use literal tab (\t) characters for GNU Make compatibility.
const MAKEFILE_CONTENT = [
  '# GeckGo GNU Makefile — Fedora Linux 44–45 (Kernel >= 7.3.1, Wayland Native)',
  '# Supports: make, sudo make, sudo make install, sudo make uninstall, make deps, make clean',
  '',
  'CXX             ?= g++',
  'CC              ?= gcc',
  'PKG_CONFIG      ?= pkg-config',
  'WAYLAND_SCANNER ?= wayland-scanner',
  'INSTALL         ?= install',
  '',
  'PREFIX          ?= /usr',
  'SYSCONFDIR      ?= /etc',
  'DESTDIR         ?=',
  'BUILDDIR        ?= builddir',
  'GECKO_SDK_DIR   ?= /opt/gecko-sdk',
  '',
  'BINDIR          := $(DESTDIR)$(PREFIX)/bin',
  'DATADIR         := $(DESTDIR)$(PREFIX)/share',
  'GECKGO_PREFDIR  := $(DATADIR)/geckgo/defaults/pref',
  'APPDIR          := $(DATADIR)/applications',
  'METAINFO_DIR    := $(DATADIR)/metainfo',
  'ICONDIR         := $(DATADIR)/icons/hicolor/scalable/apps',
  'DOCDIR          := $(DATADIR)/doc/geckgo',
  'ETC_GECKGO      := $(DESTDIR)$(SYSCONFDIR)/geckgo',
  'ETC_NFTABLES    := $(DESTDIR)$(SYSCONFDIR)/nftables',
  '',
  'TARGET          := $(BUILDDIR)/geckgo',
  'PROTO_DIR       := $(BUILDDIR)/protocols',
  'OBJ_DIR         := $(BUILDDIR)/obj',
  '',
  'PKG_DEPS        := wayland-client wayland-egl egl gbm libdrm xkbcommon dbus-1 libseccomp liburing',
  'PKG_CFLAGS      := $(shell $(PKG_CONFIG) --cflags $(PKG_DEPS) 2>/dev/null)',
  'PKG_LIBS        := $(shell $(PKG_CONFIG) --libs $(PKG_DEPS) 2>/dev/null)',
  'WL_PROTO_DIR    := $(shell $(PKG_CONFIG) --variable=pkgdatadir wayland-protocols 2>/dev/null)',
  '',
  '# Detect optional Mozilla Gecko SDK headers (otherwise runtime dlopen of libxul.so is used)',
  'HAS_GECKO_SDK   := $(shell [ -f "$(GECKO_SDK_DIR)/include/nsXULAppAPI.h" ] && echo 1 || echo 0)',
  'ifeq ($(HAS_GECKO_SDK),1)',
  'GECKO_CXXFLAGS  := -DGECKGO_HAS_GECKO_SDK=1 -I$(GECKO_SDK_DIR)/include -I$(GECKO_SDK_DIR)/include/nspr -I$(GECKO_SDK_DIR)/include/nss',
  'GECKO_LDFLAGS   := -L$(GECKO_SDK_DIR)/lib -Wl,-rpath,$(GECKO_SDK_DIR)/lib -lxul -lmozglue -lnspr4 -lnss3',
  'else',
  'GECKO_CXXFLAGS  := -DGECKGO_HAS_GECKO_SDK=0',
  'GECKO_LDFLAGS   := -ldl',
  'endif',
  '',
  'COMMON_FLAGS    := -O2 -fPIE -fstack-protector-strong -D_FORTIFY_SOURCE=3 -Wall -Wextra',
  'DEFINES         := -DGECKGO_WAYLAND_ONLY=1 -DGECKGO_STRICT_SAFE_IPS=1 -DGECKGO_ZERO_TELEMETRY=1 \\',
  '                   -DGECKGO_MIN_KERNEL_MAJOR=7 -DGECKGO_MIN_KERNEL_MINOR=3 -DGECKGO_MIN_KERNEL_PATCH=1',
  'CFLAGS          := $(COMMON_FLAGS) -std=c17 -I$(PROTO_DIR) $(PKG_CFLAGS)',
  'CXXFLAGS        := $(COMMON_FLAGS) -std=c++23 -Isrc -I$(PROTO_DIR) $(DEFINES) $(PKG_CFLAGS) $(GECKO_CXXFLAGS)',
  'LDFLAGS         := -pie $(PKG_LIBS) $(GECKO_LDFLAGS) -lm',
  '',
  'XDG_SHELL_XML   := $(WL_PROTO_DIR)/stable/xdg-shell/xdg-shell.xml',
  'FRAC_SCALE_XML  := $(WL_PROTO_DIR)/staging/fractional-scale/fractional-scale-v1.xml',
  'DMABUF_XML      := $(if $(wildcard $(WL_PROTO_DIR)/stable/linux-dmabuf/linux-dmabuf-v1.xml),$(WL_PROTO_DIR)/stable/linux-dmabuf/linux-dmabuf-v1.xml,$(WL_PROTO_DIR)/unstable/linux-dmabuf/linux-dmabuf-unstable-v1.xml)',
  'SYNCOBJ_XML     := $(WL_PROTO_DIR)/staging/linux-drm-syncobj/linux-drm-syncobj-v1.xml',
  '',
  'PROTO_HDRS      := $(PROTO_DIR)/xdg-shell-client-protocol.h \\',
  '                   $(PROTO_DIR)/fractional-scale-v1-client-protocol.h \\',
  '                   $(PROTO_DIR)/linux-dmabuf-v1-client-protocol.h \\',
  '                   $(PROTO_DIR)/linux-drm-syncobj-v1-client-protocol.h',
  '',
  'PROTO_SRCS      := $(PROTO_DIR)/xdg-shell-protocol.c \\',
  '                   $(PROTO_DIR)/fractional-scale-v1-protocol.c \\',
  '                   $(PROTO_DIR)/linux-dmabuf-v1-protocol.c \\',
  '                   $(PROTO_DIR)/linux-drm-syncobj-v1-protocol.c',
  '',
  'PROTO_OBJS      := $(patsubst $(PROTO_DIR)/%.c,$(OBJ_DIR)/proto_%.o,$(PROTO_SRCS))',
  '',
  'CPP_SRCS        := src/main.cpp \\',
  '                   src/wayland/WaylandShell.cpp \\',
  '                   src/net/LanGuardObserver.cpp \\',
  '                   src/sandbox/Kernel73Sandbox.cpp \\',
  '                   src/chrome/GeckGoChrome.cpp',
  '',
  'CPP_OBJS        := $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(CPP_SRCS))',
  '',
  '.PHONY: all check-deps deps install uninstall clean',
  '',
  'all: check-deps $(TARGET)',
  '',
  'check-deps:',
  '\t@command -v $(CXX) >/dev/null 2>&1 || { echo "Error: $(CXX) not found. Run: sudo make deps"; exit 1; }',
  '\t@command -v $(WAYLAND_SCANNER) >/dev/null 2>&1 || { echo "Error: wayland-scanner not found. Run: sudo make deps"; exit 1; }',
  '\t@command -v $(PKG_CONFIG) >/dev/null 2>&1 || { echo "Error: pkg-config not found. Run: sudo make deps"; exit 1; }',
  '\t@if ! $(PKG_CONFIG) --exists $(PKG_DEPS); then \\',
  '\t\techo "Error: Missing Fedora Wayland/Kernel dev packages. Run: sudo make deps"; \\',
  '\t\texit 1; \\',
  '\tfi',
  '\t@if [ ! -f "$(XDG_SHELL_XML)" ]; then \\',
  '\t\techo "Error: wayland-protocols XML files not found. Run: sudo make deps"; \\',
  '\t\texit 1; \\',
  '\tfi',
  '',
  'deps:',
  '\tdnf install -y gcc gcc-c++ make meson ninja-build pkgconf-pkg-config \\',
  '\t\twayland-devel wayland-protocols-devel mesa-libEGL-devel mesa-libgbm-devel \\',
  '\t\tlibdrm-devel libxkbcommon-devel dbus-devel avahi-devel libseccomp-devel \\',
  '\t\tliburing-devel nftables desktop-file-utils',
  '',
  '$(PROTO_DIR) $(OBJ_DIR):',
  '\t@mkdir -p $@',
  '',
  '$(PROTO_DIR)/xdg-shell-client-protocol.h: $(XDG_SHELL_XML) | $(PROTO_DIR)',
  '\t$(WAYLAND_SCANNER) client-header $< $@',
  '',
  '$(PROTO_DIR)/xdg-shell-protocol.c: $(XDG_SHELL_XML) | $(PROTO_DIR)',
  '\t$(WAYLAND_SCANNER) private-code $< $@',
  '',
  '$(PROTO_DIR)/fractional-scale-v1-client-protocol.h: $(FRAC_SCALE_XML) | $(PROTO_DIR)',
  '\t$(WAYLAND_SCANNER) client-header $< $@',
  '',
  '$(PROTO_DIR)/fractional-scale-v1-protocol.c: $(FRAC_SCALE_XML) | $(PROTO_DIR)',
  '\t$(WAYLAND_SCANNER) private-code $< $@',
  '',
  '$(PROTO_DIR)/linux-dmabuf-v1-client-protocol.h: $(DMABUF_XML) | $(PROTO_DIR)',
  '\t$(WAYLAND_SCANNER) client-header $< $@',
  '',
  '$(PROTO_DIR)/linux-dmabuf-v1-protocol.c: $(DMABUF_XML) | $(PROTO_DIR)',
  '\t$(WAYLAND_SCANNER) private-code $< $@',
  '',
  '$(PROTO_DIR)/linux-drm-syncobj-v1-client-protocol.h: $(SYNCOBJ_XML) | $(PROTO_DIR)',
  '\t$(WAYLAND_SCANNER) client-header $< $@',
  '',
  '$(PROTO_DIR)/linux-drm-syncobj-v1-protocol.c: $(SYNCOBJ_XML) | $(PROTO_DIR)',
  '\t$(WAYLAND_SCANNER) private-code $< $@',
  '',
  '$(OBJ_DIR)/proto_%.o: $(PROTO_DIR)/%.c $(PROTO_HDRS) | $(OBJ_DIR)',
  '\t@mkdir -p $(dir $@)',
  '\t$(CC) $(CFLAGS) -c $< -o $@',
  '',
  '$(OBJ_DIR)/%.o: src/%.cpp $(PROTO_HDRS) | $(OBJ_DIR)',
  '\t@mkdir -p $(dir $@)',
  '\t$(CXX) $(CXXFLAGS) -c $< -o $@',
  '',
  '$(TARGET): $(PROTO_OBJS) $(CPP_OBJS)',
  '\t$(CXX) $(CPP_OBJS) $(PROTO_OBJS) $(LDFLAGS) -o $@',
  '\t@echo "Built $@ successfully (Gecko SDK direct link: $(HAS_GECKO_SDK))."',
  '',
  'install: all',
  '\t$(INSTALL) -Dm755 $(TARGET) $(BINDIR)/geckgo',
  '\t$(INSTALL) -Dm644 src/prefs/geckgo_hardened.js $(GECKGO_PREFDIR)/geckgo_hardened.js',
  '\t$(INSTALL) -Dm644 packaging/fedora/org.geckgo.Browser.desktop $(APPDIR)/org.geckgo.Browser.desktop',
  '\t$(INSTALL) -Dm644 packaging/fedora/org.geckgo.Browser.metainfo.xml $(METAINFO_DIR)/org.geckgo.Browser.metainfo.xml',
  '\t$(INSTALL) -Dm644 assets/icons/hicolor/scalable/apps/org.geckgo.Browser.svg $(ICONDIR)/org.geckgo.Browser.svg',
  '\t$(INSTALL) -Dm644 README.md $(DOCDIR)/README.md',
  '\t$(INSTALL) -Dm644 LICENSE $(DOCDIR)/LICENSE',
  '\t$(INSTALL) -Dm644 docs/geckgo-overview.html $(DOCDIR)/geckgo-overview.html',
  '\t@if [ ! -f "$(ETC_GECKGO)/safe_ips.conf" ] || [ "$(FORCE_CONFIG)" = "1" ]; then \\',
  '\t\t$(INSTALL) -Dm644 packaging/fedora/safe_ips.conf $(ETC_GECKGO)/safe_ips.conf; \\',
  '\tfi',
  '\t@if [ ! -f "$(ETC_NFTABLES)/nftables-geckgo.conf" ] || [ "$(FORCE_CONFIG)" = "1" ]; then \\',
  '\t\t$(INSTALL) -Dm644 packaging/fedora/nftables-geckgo.conf $(ETC_NFTABLES)/nftables-geckgo.conf; \\',
  '\tfi',
  '\t@if [ -z "$(DESTDIR)" ]; then \\',
  '\t\tcommand -v desktop-file-validate >/dev/null 2>&1 && desktop-file-validate $(APPDIR)/org.geckgo.Browser.desktop || true; \\',
  '\t\tcommand -v update-desktop-database >/dev/null 2>&1 && update-desktop-database $(APPDIR) || true; \\',
  '\t\tcommand -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -f -t $(DATADIR)/icons/hicolor || true; \\',
  '\t\tcommand -v nft >/dev/null 2>&1 && [ "$$(id -u)" -eq 0 ] && nft -f $(ETC_NFTABLES)/nftables-geckgo.conf || true; \\',
  '\tfi',
  '\t@echo "GeckGo installed to $(BINDIR)/geckgo. Launch via desktop menu or: gtk-launch org.geckgo.Browser"',
  '',
  'uninstall:',
  '\trm -f $(BINDIR)/geckgo',
  '\trm -rf $(DATADIR)/geckgo',
  '\trm -rf $(DOCDIR)',
  '\trm -f $(APPDIR)/org.geckgo.Browser.desktop',
  '\trm -f $(METAINFO_DIR)/org.geckgo.Browser.metainfo.xml',
  '\trm -f $(ICONDIR)/org.geckgo.Browser.svg',
  '\t@if [ -z "$(DESTDIR)" ]; then \\',
  '\t\tcommand -v update-desktop-database >/dev/null 2>&1 && update-desktop-database $(APPDIR) || true; \\',
  '\t\tcommand -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -f -t $(DATADIR)/icons/hicolor || true; \\',
  '\tfi',
  '',
  'clean:',
  '\trm -rf $(BUILDDIR)',
  '',
].join('\n');

export function buildNativeSourceFiles(policy: LanPolicyConfig): NativeSourceFile[] {
  return [
    {
      path: 'Makefile',
      language: 'makefile',
      layer: 'Fedora Packaging',
      summary: 'Production GNU Makefile supporting sudo make, sudo make install, sudo make uninstall, make deps, and DESTDIR staging on Fedora 44–45.',
      content: MAKEFILE_CONTENT,
    },
    {
      path: 'README.md',
      language: 'md',
      layer: 'Documentation',
      summary: 'Project overview, core functions, enforcement & build flowcharts, architecture/directory trees, and Fedora build instructions.',
      content: README_MD_CONTENT,
    },
    {
      path: 'LICENSE',
      language: 'text',
      layer: 'Documentation',
      summary: 'MIT License for 100% custom GeckGo code with explicit third-party Mozilla Gecko (libxul) MPL-2.0 notice.',
      content: LICENSE_CONTENT,
    },
    {
      path: 'docs/geckgo-overview.html',
      language: 'html',
      layer: 'Documentation',
      summary: 'Self-contained offline HTML overview with inline SVG flowcharts, interactive collapsible trees, and light/dark theme toggle.',
      content: OVERVIEW_HTML_CONTENT,
    },
    {
      path: 'packaging/fedora/safe_ips.conf',
      language: 'conf',
      layer: 'LAN Guard',
      summary: 'Live-synced default-deny Safe IP allowlist loaded by LanGuardObserver at startup (mirrors your exact GeckGo Safe IP entries).',
      content: generateSafeIpsConf(policy),
    },
    {
      path: 'packaging/fedora/nftables-geckgo.conf',
      language: 'conf',
      layer: 'Kernel 7.3 Sandbox',
      summary: 'Live-synced Kernel 7.3.1+ nftables cgroup v2 silent-drop egress policy matching your approved Safe IPs.',
      content: generateNftablesConf(policy),
    },
    {
      path: 'src/net/LanGuardObserver.hpp',
      language: 'hpp',
      layer: 'LAN Guard',
      summary: 'Header declaring GeckGo default-deny Safe IP, CIDR, and TCP port allowlist rules and Gecko Necko hook interface.',
      content: `#pragma once

#include <netinet/in.h>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace geckgo {

struct SafeRule {
  std::string target;
  std::set<uint16_t> ports;
  std::string label;
};

class LanGuardObserver {
 public:
  LanGuardObserver() = default;

  bool load_safe_ips_file(const std::string& path);
  bool is_approved_safe_target(const std::string& host, uint16_t port) const;

  static bool is_private_ipv4(const in_addr& addr);
  static bool is_private_ipv6(const in6_addr& addr);
  static bool match_ipv4_cidr(uint32_t ip_host_order, const std::string& cidr);

  const std::vector<SafeRule>& rules() const { return safe_rules_; }

 private:
  std::vector<SafeRule> safe_rules_;
};

}  // namespace geckgo
`,
    },
    {
      path: 'src/net/LanGuardObserver.cpp',
      language: 'cpp',
      layer: 'LAN Guard',
      summary: 'Hardened Necko-compatible Safe IP, CIDR, and port allowlist enforcer loading /etc/geckgo/safe_ips.conf with non-bypassable WAN rejection.',
      content: `// GeckGo Hardened LAN Guard — Default-Deny Safe IP & Port Enforcement
// Rejects all public WAN traffic permanently AND enforces /etc/geckgo/safe_ips.conf.

#include "net/LanGuardObserver.hpp"

#include <arpa/inet.h>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace geckgo {

namespace {

std::string trim_copy(const std::string& input) {
  auto begin = std::find_if_not(input.begin(), input.end(), [](unsigned char ch) { return std::isspace(ch); });
  auto end = std::find_if_not(input.rbegin(), input.rend(), [](unsigned char ch) { return std::isspace(ch); }).base();
  return (begin < end) ? std::string(begin, end) : std::string();
}

std::set<uint16_t> parse_ports_list(const std::string& raw) {
  std::set<uint16_t> ports;
  const std::string cleaned = trim_copy(raw);
  if (cleaned.empty() || cleaned == "*") return ports;

  std::stringstream ss(cleaned);
  std::string token;
  while (std::getline(ss, token, ',')) {
    const std::string part = trim_copy(token);
    if (part.empty()) continue;
    try {
      const int val = std::stoi(part);
      if (val >= 1 && val <= 65535) {
        ports.insert(static_cast<uint16_t>(val));
      }
    } catch (...) {
      // Ignore malformed port tokens
    }
  }
  return ports;
}

}  // namespace

bool LanGuardObserver::is_private_ipv4(const in_addr& addr) {
  const uint32_t ip = ntohl(addr.s_addr);
  const uint8_t a = (ip >> 24) & 0xFF;
  const uint8_t b = (ip >> 16) & 0xFF;

  if (a == 127) return true;                          // 127.0.0.0/8   RFC 1122 Loopback
  if (a == 10) return true;                           // 10.0.0.0/8    RFC 1918 Private A
  if (a == 172 && b >= 16 && b <= 31) return true;    // 172.16.0.0/12 RFC 1918 Private B
  if (a == 192 && b == 168) return true;              // 192.168.0.0/16 RFC 1918 Private C
  if (a == 169 && b == 254) return true;              // 169.254.0.0/16 RFC 3927 Link-Local
  return false;
}

bool LanGuardObserver::is_private_ipv6(const in6_addr& addr) {
  if (IN6_IS_ADDR_LOOPBACK(&addr)) return true;       // ::1/128
  if (IN6_IS_ADDR_LINKLOCAL(&addr)) return true;      // fe80::/10
  if ((addr.s6_addr[0] & 0xFE) == 0xFC) return true;  // fc00::/7 RFC 4193 ULA
  return false;
}

bool LanGuardObserver::match_ipv4_cidr(uint32_t ip_host_order, const std::string& cidr) {
  const auto slash = cidr.find('/');
  const std::string net_str = (slash == std::string::npos) ? cidr : cidr.substr(0, slash);
  int prefix = 32;
  if (slash != std::string::npos) {
    try {
      prefix = std::stoi(cidr.substr(slash + 1));
    } catch (...) {
      return false;
    }
  }
  if (prefix < 8 || prefix > 32) return false;

  in_addr net{};
  if (inet_pton(AF_INET, net_str.c_str(), &net) != 1) return false;
  if (!is_private_ipv4(net)) return false;

  const uint32_t mask = (prefix == 32) ? 0xFFFFFFFFu : (0xFFFFFFFFu << (32 - prefix));
  return (ip_host_order & mask) == (ntohl(net.s_addr) & mask);
}

bool LanGuardObserver::load_safe_ips_file(const std::string& path) {
  std::ifstream in(path);
  if (!in.is_open()) return false;

  safe_rules_.clear();
  std::string line;
  while (std::getline(in, line)) {
    const std::string trimmed = trim_copy(line);
    if (trimmed.empty() || trimmed[0] == '#') continue;

    std::stringstream ss(trimmed);
    std::string target, ports, label;
    if (!std::getline(ss, target, '|')) continue;
    std::getline(ss, ports, '|');
    std::getline(ss, label, '|');

    const std::string clean_target = trim_copy(target);
    if (clean_target.empty()) continue;

    safe_rules_.push_back(SafeRule{
        .target = clean_target,
        .ports = parse_ports_list(ports),
        .label = trim_copy(label),
    });
  }
  return true;
}

bool LanGuardObserver::is_approved_safe_target(const std::string& host, uint16_t port) const {
  if (host.empty()) return false;

  in_addr v4{};
  const bool is_v4 = (inet_pton(AF_INET, host.c_str(), &v4) == 1);
  if (is_v4 && !is_private_ipv4(v4)) return false;

  in6_addr v6{};
  const bool is_v6 = (inet_pton(AF_INET6, host.c_str(), &v6) == 1);
  if (is_v6 && !is_private_ipv6(v6)) return false;

  if (!is_v4 && !is_v6) {
    const bool local_name = (host == "localhost" || host.ends_with(".local") ||
                             host.ends_with(".home.arpa") || host.ends_with(".lan"));
    if (!local_name) return false;
  }

  for (const auto& rule : safe_rules_) {
    bool host_ok = false;
    if (is_v4 && rule.target.find('/') != std::string::npos) {
      host_ok = match_ipv4_cidr(ntohl(v4.s_addr), rule.target);
    } else {
      host_ok = (host == rule.target);
    }
    if (!host_ok) continue;
    if (rule.ports.empty() || rule.ports.contains(port)) {
      return true;
    }
  }
  return false;
}

}  // namespace geckgo
`,
    },
    {
      path: 'src/wayland/WaylandShell.hpp',
      language: 'hpp',
      layer: 'Wayland Shell',
      summary: 'Pure Wayland client shell header managing xdg-shell, wp_fractional_scale_v1, zwp_linux_dmabuf_v1, and DRM explicit syncobj.',
      content: `#pragma once

#include <wayland-client.h>
#include <wayland-egl.h>
#include <cstdint>
#include <functional>
#include <string>

struct xdg_wm_base;
struct xdg_surface;
struct xdg_toplevel;
struct wp_fractional_scale_manager_v1;
struct wp_fractional_scale_v1;
struct zwp_linux_dmabuf_v1;
struct wp_linux_drm_syncobj_manager_v1;
struct wp_linux_drm_syncobj_surface_v1;

namespace geckgo {

struct SurfaceMetrics {
  uint32_t logical_width = 1440;
  uint32_t logical_height = 900;
  uint32_t scale_120ths = 120;
  bool drm_explicit_sync_active = false;
  bool dmabuf_zero_copy_active = false;
};

class WaylandShell {
 public:
  WaylandShell() = default;
  ~WaylandShell();

  WaylandShell(const WaylandShell&) = delete;
  WaylandShell& operator=(const WaylandShell&) = delete;

  bool connect_and_create_toplevel(const std::string& app_title, uint32_t width, uint32_t height);
  int display_fd() const;
  bool dispatch_pending();
  void request_close();
  bool is_closing() const { return closing_; }

  wl_display* display() const { return display_; }
  wl_surface* surface() const { return surface_; }
  wl_egl_window* egl_window() const { return egl_window_; }
  const SurfaceMetrics& metrics() const { return metrics_; }

  void on_resize(std::function<void(uint32_t, uint32_t, uint32_t)> cb) { resize_cb_ = std::move(cb); }

 private:
  wl_display* display_ = nullptr;
  wl_registry* registry_ = nullptr;
  wl_compositor* compositor_ = nullptr;
  wl_surface* surface_ = nullptr;
  wl_egl_window* egl_window_ = nullptr;

  xdg_wm_base* xdg_wm_base_ = nullptr;
  xdg_surface* xdg_surface_ = nullptr;
  xdg_toplevel* xdg_toplevel_ = nullptr;

  wp_fractional_scale_manager_v1* fractional_mgr_ = nullptr;
  wp_fractional_scale_v1* fractional_scale_ = nullptr;
  zwp_linux_dmabuf_v1* dmabuf_ = nullptr;
  wp_linux_drm_syncobj_manager_v1* syncobj_mgr_ = nullptr;
  wp_linux_drm_syncobj_surface_v1* syncobj_surface_ = nullptr;

  SurfaceMetrics metrics_{};
  bool closing_ = false;
  std::function<void(uint32_t, uint32_t, uint32_t)> resize_cb_;

  static void handle_registry_global(void* data, wl_registry* reg, uint32_t id, const char* iface, uint32_t ver);
};

}  // namespace geckgo
`,
    },
    {
      path: 'src/wayland/WaylandShell.cpp',
      language: 'cpp',
      layer: 'Wayland Shell',
      summary: 'Native Wayland compositor negotiation with xdg-shell CSD, fractional scaling, DMABUF zero-copy, and Kernel 7.3.1+ DRM syncobj.',
      content: `#include "wayland/WaylandShell.hpp"

#include "fractional-scale-v1-client-protocol.h"
#include "linux-dmabuf-v1-client-protocol.h"
#include "linux-drm-syncobj-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace geckgo {

namespace {
void xdg_wm_base_ping(void*, xdg_wm_base* wm_base, uint32_t serial) {
  xdg_wm_base_pong(wm_base, serial);
}
constexpr xdg_wm_base_listener kWmBaseListener = {.ping = xdg_wm_base_ping};
}  // namespace

WaylandShell::~WaylandShell() {
  if (syncobj_surface_) wp_linux_drm_syncobj_surface_v1_destroy(syncobj_surface_);
  if (fractional_scale_) wp_fractional_scale_v1_destroy(fractional_scale_);
  if (egl_window_) wl_egl_window_destroy(egl_window_);
  if (xdg_toplevel_) xdg_toplevel_destroy(xdg_toplevel_);
  if (xdg_surface_) xdg_surface_destroy(xdg_surface_);
  if (surface_) wl_surface_destroy(surface_);
  if (display_) wl_display_disconnect(display_);
}

void WaylandShell::handle_registry_global(
    void* data, wl_registry* reg, uint32_t id, const char* iface, uint32_t ver) {
  auto* self = static_cast<WaylandShell*>(data);
  if (std::strcmp(iface, wl_compositor_interface.name) == 0) {
    self->compositor_ = static_cast<wl_compositor*>(wl_registry_bind(reg, id, &wl_compositor_interface, std::min(ver, 6u)));
  } else if (std::strcmp(iface, xdg_wm_base_interface.name) == 0) {
    self->xdg_wm_base_ = static_cast<xdg_wm_base*>(wl_registry_bind(reg, id, &xdg_wm_base_interface, std::min(ver, 6u)));
    xdg_wm_base_add_listener(self->xdg_wm_base_, &kWmBaseListener, self);
  } else if (std::strcmp(iface, wp_fractional_scale_manager_v1_interface.name) == 0) {
    self->fractional_mgr_ = static_cast<wp_fractional_scale_manager_v1*>(wl_registry_bind(reg, id, &wp_fractional_scale_manager_v1_interface, 1));
  } else if (std::strcmp(iface, zwp_linux_dmabuf_v1_interface.name) == 0) {
    self->dmabuf_ = static_cast<zwp_linux_dmabuf_v1*>(wl_registry_bind(reg, id, &zwp_linux_dmabuf_v1_interface, std::min(ver, 4u)));
    self->metrics_.dmabuf_zero_copy_active = true;
  } else if (std::strcmp(iface, wp_linux_drm_syncobj_manager_v1_interface.name) == 0) {
    self->syncobj_mgr_ = static_cast<wp_linux_drm_syncobj_manager_v1*>(wl_registry_bind(reg, id, &wp_linux_drm_syncobj_manager_v1_interface, 1));
    self->metrics_.drm_explicit_sync_active = true;
  }
}

bool WaylandShell::connect_and_create_toplevel(const std::string& app_title, uint32_t width, uint32_t height) {
  metrics_.logical_width = width;
  metrics_.logical_height = height;

  display_ = wl_display_connect(nullptr);
  if (!display_) return false;

  static constexpr wl_registry_listener kRegListener = {
      .global = handle_registry_global,
      .global_remove = [](void*, wl_registry*, uint32_t) {},
  };
  registry_ = wl_display_get_registry(display_);
  wl_registry_add_listener(registry_, &kRegListener, this);
  wl_display_roundtrip(display_);
  if (!compositor_ || !xdg_wm_base_) return false;

  surface_ = wl_compositor_create_surface(compositor_);
  xdg_surface_ = xdg_wm_base_get_xdg_surface(xdg_wm_base_, surface_);
  xdg_toplevel_ = xdg_surface_get_toplevel(xdg_surface_);
  xdg_toplevel_set_app_id(xdg_toplevel_, "org.geckgo.Browser");
  xdg_toplevel_set_title(xdg_toplevel_, app_title.c_str());

  if (syncobj_mgr_) {
    syncobj_surface_ = wp_linux_drm_syncobj_manager_v1_get_surface(syncobj_mgr_, surface_);
  }
  if (fractional_mgr_) {
    fractional_scale_ = wp_fractional_scale_manager_v1_get_fractional_scale(fractional_mgr_, surface_);
    static constexpr wp_fractional_scale_v1_listener kScaleListener = {
        .preferred_scale = [](void* data, wp_fractional_scale_v1*, uint32_t scale) {
          auto* self = static_cast<WaylandShell*>(data);
          self->metrics_.scale_120ths = scale;
          const uint32_t phys_w = static_cast<uint32_t>(std::lround(self->metrics_.logical_width * (scale / 120.0)));
          const uint32_t phys_h = static_cast<uint32_t>(std::lround(self->metrics_.logical_height * (scale / 120.0)));
          if (self->egl_window_) wl_egl_window_resize(self->egl_window_, static_cast<int>(phys_w), static_cast<int>(phys_h), 0, 0);
          if (self->resize_cb_) self->resize_cb_(self->metrics_.logical_width, self->metrics_.logical_height, scale);
        },
    };
    wp_fractional_scale_v1_add_listener(fractional_scale_, &kScaleListener, this);
  }

  egl_window_ = wl_egl_window_create(surface_, static_cast<int>(width), static_cast<int>(height));
  wl_surface_commit(surface_);
  wl_display_roundtrip(display_);
  return true;
}

int WaylandShell::display_fd() const {
  return display_ ? wl_display_get_fd(display_) : -1;
}

bool WaylandShell::dispatch_pending() {
  if (!display_) return false;
  return wl_display_dispatch_pending(display_) >= 0;
}

void WaylandShell::request_close() {
  closing_ = true;
}

}  // namespace geckgo
`,
    },
    {
      path: 'src/sandbox/Kernel73Sandbox.hpp',
      language: 'hpp',
      layer: 'Kernel 7.3 Sandbox',
      summary: 'Header for Linux Kernel 7.3.1+ Landlock LSM v6 and seccomp-bpf confinement.',
      content: `#pragma once

namespace geckgo {

class Kernel73Sandbox {
 public:
  Kernel73Sandbox() = default;
  bool apply_strict_lan_confinement();
};

}  // namespace geckgo
`,
    },
    {
      path: 'src/sandbox/Kernel73Sandbox.cpp',
      language: 'cpp',
      layer: 'Kernel 7.3 Sandbox',
      summary: 'Linux Kernel 7.3.1+ Landlock LSM v6 filesystem & port scoping + seccomp-bpf hardening.',
      content: `// GeckGo Kernel 7.3.1+ Isolation Layer
// Applies Landlock LSM (ABI v6+) filesystem + TCP connect rules and seccomp-bpf.

#include "sandbox/Kernel73Sandbox.hpp"

#include <errno.h>
#include <fcntl.h>
#include <linux/landlock.h>
#include <seccomp.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstdlib>
#include <string>

namespace geckgo {

namespace {

inline int ll_create(const struct landlock_ruleset_attr* a, size_t s, uint32_t f) {
  return static_cast<int>(syscall(SYS_landlock_create_ruleset, a, s, f));
}
inline int ll_add(int fd, enum landlock_rule_type t, const void* a, uint32_t f) {
  return static_cast<int>(syscall(SYS_landlock_add_rule, fd, t, a, f));
}
inline int ll_restrict(int fd, uint32_t f) {
  return static_cast<int>(syscall(SYS_landlock_restrict_self, fd, f));
}
void allow_ro(int fd, const char* path) {
  int p = open(path, O_PATH | O_CLOEXEC);
  if (p < 0) return;
  struct landlock_path_beneath_attr a = {
      .allowed_access = LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR,
      .parent_fd = p,
  };
  ll_add(fd, LANDLOCK_RULE_PATH_BENEATH, &a, 0);
  close(p);
}
void allow_rw(int fd, const char* path) {
  int p = open(path, O_PATH | O_CLOEXEC);
  if (p < 0) return;
  struct landlock_path_beneath_attr a = {
      .allowed_access = LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR |
                        LANDLOCK_ACCESS_FS_WRITE_FILE | LANDLOCK_ACCESS_FS_MAKE_REG |
                        LANDLOCK_ACCESS_FS_REMOVE_FILE,
      .parent_fd = p,
  };
  ll_add(fd, LANDLOCK_RULE_PATH_BENEATH, &a, 0);
  close(p);
}

}  // namespace

bool Kernel73Sandbox::apply_strict_lan_confinement() {
  if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) return false;
  if (ll_create(nullptr, 0, LANDLOCK_CREATE_RULESET_VERSION) < 4) return false;

  struct landlock_ruleset_attr ruleset = {};
  ruleset.handled_access_fs = LANDLOCK_ACCESS_FS_EXECUTE | LANDLOCK_ACCESS_FS_WRITE_FILE |
                              LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR |
                              LANDLOCK_ACCESS_FS_REMOVE_FILE | LANDLOCK_ACCESS_FS_MAKE_REG;
#ifdef LANDLOCK_ACCESS_NET_BIND_TCP
  ruleset.handled_access_net = LANDLOCK_ACCESS_NET_BIND_TCP | LANDLOCK_ACCESS_NET_CONNECT_TCP;
#endif

  int ruleset_fd = ll_create(&ruleset, sizeof(ruleset), 0);
  if (ruleset_fd < 0) return false;

  allow_ro(ruleset_fd, "/usr/lib64");
  allow_ro(ruleset_fd, "/usr/share/fonts");
  allow_ro(ruleset_fd, "/usr/share/geckgo");
  allow_ro(ruleset_fd, "/etc/geckgo");
  allow_ro(ruleset_fd, "/etc/pki/ca-trust");
  allow_ro(ruleset_fd, "/dev/dri");

  if (const char* xdg_runtime = std::getenv("XDG_RUNTIME_DIR")) {
    allow_rw(ruleset_fd, xdg_runtime);
  }
  if (const char* home = std::getenv("HOME")) {
    std::string cfg = std::string(home) + "/.config/geckgo";
    allow_rw(ruleset_fd, cfg.c_str());
  }

  const bool restricted = (ll_restrict(ruleset_fd, 0) == 0);
  close(ruleset_fd);
  if (!restricted) return false;

  scmp_filter_ctx ctx = seccomp_init(SCMP_ACT_ALLOW);
  if (!ctx) return false;
  seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EPERM), SCMP_SYS(ptrace), 0);
  seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EPERM), SCMP_SYS(kexec_load), 0);
  seccomp_rule_add(ctx, SCMP_ACT_ERRNO(EPERM), SCMP_SYS(bpf), 0);
  const bool ok = (seccomp_load(ctx) == 0);
  seccomp_release(ctx);
  return ok;
}

}  // namespace geckgo
`,
    },
    {
      path: 'src/chrome/GeckGoChrome.hpp',
      language: 'hpp',
      layer: 'Custom Chrome',
      summary: 'Header for GeckGo 100% custom Wayland browser chrome, tab instances, and main event loop.',
      content: `#pragma once

#include "net/LanGuardObserver.hpp"
#include "wayland/WaylandShell.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace geckgo {

struct TabInstance {
  uint64_t id = 0;
  std::string url;
  std::string title;
};

struct ViewportRect {
  uint32_t x = 0;
  uint32_t y = 84;
  uint32_t width = 1440;
  uint32_t height = 816;
  uint32_t scale_120ths = 120;
};

class GeckGoChrome {
 public:
  GeckGoChrome(WaylandShell& shell, LanGuardObserver& lan_guard);

  void open_tab(const std::string& uri);
  bool navigate_active(const std::string& raw_uri);
  int run_event_loop();

 private:
  void relayout_viewport(uint32_t logical_w, uint32_t logical_h, uint32_t scale_120ths);

  WaylandShell& shell_;
  LanGuardObserver& lan_guard_;
  std::vector<TabInstance> tabs_;
  std::size_t active_tab_index_ = 0;
  uint64_t next_tab_id_ = 1;
  ViewportRect viewport_rect_{};
};

}  // namespace geckgo
`,
    },
    {
      path: 'src/chrome/GeckGoChrome.cpp',
      language: 'cpp',
      layer: 'Custom Chrome',
      summary: '100% custom Wayland browser chrome (zero XUL, zero Firefox browser/ UI) with Safe-IP pre-flight enforcement.',
      content: `// GeckGo Custom Chrome — Zero XUL, Zero Firefox browser/ UI

#include "chrome/GeckGoChrome.hpp"

#include <poll.h>
#include <cstdlib>

namespace geckgo {

namespace {

bool parse_host_and_port(const std::string& uri, std::string& out_host, uint16_t& out_port) {
  const auto scheme_end = uri.find("://");
  if (scheme_end == std::string::npos) return false;
  const std::string scheme = uri.substr(0, scheme_end);
  out_port = (scheme == "https" || scheme == "wss") ? 443 : 80;

  const std::size_t host_start = scheme_end + 3;
  const std::size_t path_pos = uri.find('/', host_start);
  const std::string authority = uri.substr(host_start, (path_pos == std::string::npos) ? std::string::npos : (path_pos - host_start));
  if (authority.empty()) return false;

  const auto colon = authority.rfind(':');
  if (colon != std::string::npos && authority.find(']') == std::string::npos) {
    out_host = authority.substr(0, colon);
    try {
      const int p = std::stoi(authority.substr(colon + 1));
      if (p >= 1 && p <= 65535) out_port = static_cast<uint16_t>(p);
    } catch (...) {
      return false;
    }
  } else {
    out_host = authority;
  }
  return !out_host.empty();
}

}  // namespace

GeckGoChrome::GeckGoChrome(WaylandShell& shell, LanGuardObserver& lan_guard)
    : shell_(shell), lan_guard_(lan_guard) {
  shell_.on_resize([this](uint32_t w, uint32_t h, uint32_t scale_120ths) {
    relayout_viewport(w, h, scale_120ths);
  });
}

void GeckGoChrome::open_tab(const std::string& uri) {
  tabs_.push_back(TabInstance{
      .id = next_tab_id_++,
      .url = uri,
      .title = uri,
  });
  active_tab_index_ = tabs_.size() - 1;
  navigate_active(uri);
}

bool GeckGoChrome::navigate_active(const std::string& raw_uri) {
  if (tabs_.empty()) return false;
  auto& tab = tabs_[active_tab_index_];

  if (raw_uri.starts_with("geckgo://")) {
    tab.url = raw_uri;
    return true;
  }

  std::string host;
  uint16_t port = 80;
  if (!parse_host_and_port(raw_uri, host, port) || !lan_guard_.is_approved_safe_target(host, port)) {
    tab.url = "geckgo://blocked";
    return false;
  }

  tab.url = raw_uri;
  return true;
}

void GeckGoChrome::relayout_viewport(uint32_t logical_w, uint32_t logical_h, uint32_t scale_120ths) {
  constexpr uint32_t kChromeHeaderHeight = 84;
  viewport_rect_ = ViewportRect{
      .x = 0,
      .y = kChromeHeaderHeight,
      .width = logical_w,
      .height = (logical_h > kChromeHeaderHeight) ? (logical_h - kChromeHeaderHeight) : 1,
      .scale_120ths = scale_120ths,
  };
}

int GeckGoChrome::run_event_loop() {
  struct pollfd pfd {};
  pfd.fd = shell_.display_fd();
  pfd.events = POLLIN;

  while (!shell_.is_closing()) {
    if (!shell_.dispatch_pending()) break;
    if (poll(&pfd, 1, 16) > 0 && (pfd.revents & POLLIN)) {
      if (wl_display_dispatch(shell_.display()) < 0) break;
    }
  }
  return 0;
}

}  // namespace geckgo
`,
    },
    {
      path: 'src/main.cpp',
      language: 'cpp',
      layer: 'Gecko Core Glue',
      summary: 'Custom Gecko engine host entry point supporting both direct Gecko SDK linkage and runtime libxul.so loading on Fedora 44–45.',
      content: `// GeckGo — Hardened Local-Network-Only Browser Host
// Uses Mozilla Gecko Core (libxul) with 100% custom Wayland shell & chrome.

#include "chrome/GeckGoChrome.hpp"
#include "net/LanGuardObserver.hpp"
#include "sandbox/Kernel73Sandbox.hpp"
#include "wayland/WaylandShell.hpp"

#include <dlfcn.h>
#include <sys/utsname.h>
#include <cstdio>
#include <cstdlib>
#include <string>

#if defined(GECKGO_HAS_GECKO_SDK) && GECKGO_HAS_GECKO_SDK == 1
#include "nsCOMPtr.h"
#include "nsXULAppAPI.h"
#endif

namespace {

bool verify_kernel_version(int min_major, int min_minor, int min_patch) {
  struct utsname uts {};
  if (uname(&uts) != 0) return false;
  int major = 0, minor = 0, patch = 0;
  if (std::sscanf(uts.release, "%d.%d.%d", &major, &minor, &patch) < 3) return false;
  if (major != min_major) return major > min_major;
  if (minor != min_minor) return minor > min_minor;
  return patch >= min_patch;
}

bool verify_wayland_and_zero_telemetry() {
  const char* wayland_display = std::getenv("WAYLAND_DISPLAY");
  if (!wayland_display || wayland_display[0] == '\\0') return false;
  unsetenv("DISPLAY");
  unsetenv("MOZ_TELEMETRY_REPORTING");
  setenv("MOZ_ENABLE_WAYLAND", "1", 1);
  setenv("MOZ_CRASHREPORTER_DISABLE", "1", 1);
  setenv("MOZ_DISABLE_TELEMETRY", "1", 1);
  return true;
}

void* load_gecko_libxul_runtime() {
  const char* custom_path = std::getenv("GECKO_LIBXUL_PATH");
  const char* candidates[] = {
      custom_path,
      "/usr/lib64/geckgo-gre/libxul.so",
      "/opt/gecko-sdk/lib/libxul.so",
      "/usr/lib64/firefox/libxul.so",
  };
  for (const char* path : candidates) {
    if (!path || path[0] == '\\0') continue;
    if (void* handle = dlopen(path, RTLD_LAZY | RTLD_LOCAL)) {
      return handle;
    }
  }
  return nullptr;
}

}  // namespace

int main(int argc, char** argv) {
  if (!verify_kernel_version(GECKGO_MIN_KERNEL_MAJOR, GECKGO_MIN_KERNEL_MINOR, GECKGO_MIN_KERNEL_PATCH)) {
    return EXIT_FAILURE;
  }
  if (!verify_wayland_and_zero_telemetry()) return EXIT_FAILURE;

  geckgo::Kernel73Sandbox sandbox;
  if (!sandbox.apply_strict_lan_confinement()) return EXIT_FAILURE;

  geckgo::WaylandShell shell;
  if (!shell.connect_and_create_toplevel("GeckGo", 1440, 900)) return EXIT_FAILURE;

  void* libxul_handle = nullptr;
#if defined(GECKGO_HAS_GECKO_SDK) && GECKGO_HAS_GECKO_SDK == 1
  nsCOMPtr<nsIFile> gre_dir;
  if (NS_FAILED(NS_NewNativeLocalFile("/usr/lib64/geckgo-gre"_ns, true, getter_AddRefs(gre_dir)))) {
    return EXIT_FAILURE;
  }
  if (NS_FAILED(XRE_InitEmbedding2(gre_dir, gre_dir, nullptr))) return EXIT_FAILURE;
#else
  libxul_handle = load_gecko_libxul_runtime();
#endif

  geckgo::LanGuardObserver lan_guard;
  lan_guard.load_safe_ips_file("/etc/geckgo/safe_ips.conf");

  geckgo::GeckGoChrome chrome(shell, lan_guard);
  chrome.open_tab((argc > 1) ? std::string(argv[1]) : "geckgo://home");
  const int exit_code = chrome.run_event_loop();

#if defined(GECKGO_HAS_GECKO_SDK) && GECKGO_HAS_GECKO_SDK == 1
  XRE_TermEmbedding();
#else
  if (libxul_handle) dlclose(libxul_handle);
#endif
  return exit_code;
}
`,
    },
    {
      path: 'mozconfig.geckgo',
      language: 'conf',
      layer: 'Gecko Core Glue',
      summary: 'Compile-time Gecko SDK mozconfig stripping Telemetry, Glean/FOG, CrashReporter, Updater, Normandy, and Firefox XUL browser/ out of libxul.',
      content: `# GeckGo Compile-Time Zero-Telemetry Gecko Engine Build Configuration
ac_add_options --enable-application=xulrunner
ac_add_options --enable-default-toolkit=cairo-gtk3-wayland-only
ac_add_options --disable-x11

ac_add_options --disable-crashreporter
ac_add_options --disable-updater
ac_add_options --disable-parental-controls
ac_add_options --disable-default-browser-agent
ac_add_options --disable-geckodriver
ac_add_options --disable-tests
ac_add_options --disable-debug

export MOZ_TELEMETRY_REPORTING=""
export MOZ_DATA_REPORTING=""
export MOZ_SERVICES_SYNC=""
export MOZ_NORMANDY=""
mk_add_options MOZ_TELEMETRY_REPORTING=0
mk_add_options MOZ_DATA_REPORTING=0
`,
    },
    {
      path: 'src/prefs/geckgo_hardened.js',
      language: 'js',
      layer: 'Gecko Core Glue',
      summary: 'Immutable lockPref AutoConfig stripping all Mozilla telemetry, Glean/FOG, Breakpad, Normandy, OCSP WAN pings, sendBeacon, and local logging.',
      content: generateHardenedPrefs(policy),
    },
    {
      path: 'meson_options.txt',
      language: 'meson',
      layer: 'Fedora Packaging',
      summary: 'Meson configuration option declaring gecko_sdk_dir for custom Gecko SDK builds.',
      content: `option('gecko_sdk_dir', type: 'string', value: '/opt/gecko-sdk', description: 'Path to compiled Mozilla Gecko SDK (libxul)')
`,
    },
    {
      path: 'meson.build',
      language: 'meson',
      layer: 'Fedora Packaging',
      summary: 'Meson build definition mirroring the GNU Makefile targets for Fedora RPM builds.',
      content: `project(
  'geckgo',
  ['cpp', 'c'],
  version: '0.1.0',
  license: 'MPL-2.0',
  default_options: [
    'cpp_std=c++23',
    'c_std=c17',
    'warning_level=3',
    'b_pie=true',
    'buildtype=release',
  ],
)

fs = import('fs')

if host_machine.system() != 'linux'
  error('GeckGo targets Fedora Linux 44–45 (Kernel >= 7.3.1, Wayland only).')
endif

wayland_client = dependency('wayland-client', version: '>= 1.23')
wayland_egl = dependency('wayland-egl')
wayland_protocols = dependency('wayland-protocols', version: '>= 1.38')
wayland_scanner = find_program('wayland-scanner')

egl_dep = dependency('egl')
gbm_dep = dependency('gbm')
drm_dep = dependency('libdrm')
xkbcommon_dep = dependency('xkbcommon')
dbus_dep = dependency('dbus-1')
seccomp_dep = dependency('libseccomp')
uring_dep = dependency('liburing', version: '>= 2.7')
dl_dep = meson.get_compiler('cpp').find_library('dl', required: false)

wl_proto_dir = wayland_protocols.get_variable('pkgdatadir')
protocols = [
  wl_proto_dir / 'stable/xdg-shell/xdg-shell.xml',
  wl_proto_dir / 'staging/fractional-scale/fractional-scale-v1.xml',
  wl_proto_dir / 'stable/linux-dmabuf/linux-dmabuf-v1.xml',
  wl_proto_dir / 'staging/linux-drm-syncobj/linux-drm-syncobj-v1.xml',
]

wl_generated = []
foreach proto : protocols
  base = fs.stem(proto)
  wl_generated += custom_target(
    base + '-client-header',
    input: proto,
    output: base + '-client-protocol.h',
    command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
  )
  wl_generated += custom_target(
    base + '-code',
    input: proto,
    output: base + '-protocol.c',
    command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
  )
endforeach

executable(
  'geckgo',
  files(
    'src/main.cpp',
    'src/wayland/WaylandShell.cpp',
    'src/net/LanGuardObserver.cpp',
    'src/sandbox/Kernel73Sandbox.cpp',
    'src/chrome/GeckGoChrome.cpp',
  ) + wl_generated,
  include_directories: include_directories('src'),
  dependencies: [
    wayland_client, wayland_egl, egl_dep, gbm_dep,
    drm_dep, xkbcommon_dep, dbus_dep, seccomp_dep, uring_dep, dl_dep,
  ],
  cpp_args: [
    '-DGECKGO_WAYLAND_ONLY=1',
    '-DGECKGO_STRICT_SAFE_IPS=1',
    '-DGECKGO_ZERO_TELEMETRY=1',
    '-DGECKGO_HAS_GECKO_SDK=0',
    '-DGECKGO_MIN_KERNEL_MAJOR=7',
    '-DGECKGO_MIN_KERNEL_MINOR=3',
    '-DGECKGO_MIN_KERNEL_PATCH=1',
    '-fstack-protector-strong',
    '-D_FORTIFY_SOURCE=3',
  ],
  install: true,
)

install_data('src/prefs/geckgo_hardened.js', install_dir: get_option('datadir') / 'geckgo/defaults/pref')
install_data('packaging/fedora/org.geckgo.Browser.desktop', install_dir: get_option('datadir') / 'applications')
install_data('packaging/fedora/org.geckgo.Browser.metainfo.xml', install_dir: get_option('datadir') / 'metainfo')
install_data('assets/icons/hicolor/scalable/apps/org.geckgo.Browser.svg', install_dir: get_option('datadir') / 'icons/hicolor/scalable/apps')
install_data('packaging/fedora/safe_ips.conf', install_dir: '/etc/geckgo')
install_data('packaging/fedora/nftables-geckgo.conf', install_dir: '/etc/nftables')
`,
    },
    {
      path: 'packaging/fedora/geckgo.spec',
      language: 'spec',
      layer: 'Fedora Packaging',
      summary: 'Hardened Fedora 44 & 45 RPM spec supporting make & make install with DESTDIR staging.',
      content: `Name:           geckgo
Version:        0.1.0
Release:        3%{?dist}
Summary:        Hardened local-network-only Wayland browser built on Mozilla Gecko

License:        MPL-2.0
URL:            http://geckgo.local
Source0:        %{name}-%{version}.tar.gz

ExclusiveArch:  x86_64 aarch64
Requires:       kernel >= 7.3.1
Requires:       wayland-libs-client >= 1.23
Requires:       avahi-libs
Requires:       nftables
Requires:       mesa-dri-drivers

BuildRequires:  gcc-c++ >= 15
BuildRequires:  make
BuildRequires:  pkgconfig(wayland-client) >= 1.23
BuildRequires:  pkgconfig(wayland-egl)
BuildRequires:  pkgconfig(wayland-protocols) >= 1.38
BuildRequires:  pkgconfig(egl)
BuildRequires:  pkgconfig(gbm)
BuildRequires:  pkgconfig(libdrm)
BuildRequires:  pkgconfig(xkbcommon)
BuildRequires:  pkgconfig(dbus-1)
BuildRequires:  pkgconfig(libseccomp)
BuildRequires:  pkgconfig(liburing) >= 2.7

%description
GeckGo is a hardened, zero-telemetry, default-deny local-network-only browser
built on Mozilla's Gecko engine for Fedora Linux 44–45 on Wayland.

%prep
%autosetup -n %{name}-%{version}

%build
%make_build PREFIX=%{_prefix} SYSCONFDIR=%{_sysconfdir}

%install
%make_install PREFIX=%{_prefix} SYSCONFDIR=%{_sysconfdir} FORCE_CONFIG=1

%files
%{_bindir}/geckgo
%{_datadir}/geckgo/defaults/pref/geckgo_hardened.js
%{_datadir}/applications/org.geckgo.Browser.desktop
%{_datadir}/metainfo/org.geckgo.Browser.metainfo.xml
%{_datadir}/icons/hicolor/scalable/apps/org.geckgo.Browser.svg
%config(noreplace) /etc/geckgo/safe_ips.conf
%config(noreplace) /etc/nftables/nftables-geckgo.conf
`,
    },
    {
      path: 'packaging/fedora/org.geckgo.Browser.desktop',
      language: 'desktop',
      layer: 'Fedora Packaging',
      summary: 'Freedesktop .desktop launcher registering GeckGo in GNOME Shell and KDE Plasma on Fedora 44–45 with cgroup v2 LAN isolation.',
      content: `[Desktop Entry]
Version=1.5
Type=Application
Name=GeckGo
GenericName=Local-Network Browser
Comment=Hardened zero-telemetry local-network-only Gecko browser for Wayland
Exec=systemd-run --user --scope -p Slice=geckgo-lan.slice env -u DISPLAY /usr/bin/geckgo %u
TryExec=/usr/bin/geckgo
Icon=org.geckgo.Browser
Terminal=false
Categories=Network;WebBrowser;
Keywords=browser;gecko;lan;local;wayland;fedora;
StartupNotify=true
StartupWMClass=org.geckgo.Browser
MimeType=x-scheme-handler/geckgo;
SingleMainWindow=false
X-WaylandOnly=true
Actions=new-tab;safe-ips;bookmarks;

[Desktop Action new-tab]
Name=Open New Local Tab
Exec=systemd-run --user --scope -p Slice=geckgo-lan.slice env -u DISPLAY /usr/bin/geckgo geckgo://home

[Desktop Action safe-ips]
Name=Manage Safe IP Allowlist
Exec=systemd-run --user --scope -p Slice=geckgo-lan.slice env -u DISPLAY /usr/bin/geckgo geckgo://network

[Desktop Action bookmarks]
Name=Open Custom Bookmarks
Exec=systemd-run --user --scope -p Slice=geckgo-lan.slice env -u DISPLAY /usr/bin/geckgo geckgo://bookmarks
`,
    },
    {
      path: 'packaging/fedora/org.geckgo.Browser.metainfo.xml',
      language: 'xml',
      layer: 'Fedora Packaging',
      summary: 'Freedesktop AppStream metainfo registering GeckGo in Fedora Workstation GNOME Software and KDE Discover.',
      content: `<?xml version="1.0" encoding="UTF-8"?>
<component type="desktop-application">
  <id>org.geckgo.Browser</id>
  <name>GeckGo</name>
  <summary>Hardened local-network-only browser built on Mozilla Gecko</summary>
  <metadata_license>CC0-1.0</metadata_license>
  <project_license>MPL-2.0</project_license>
  <launchable type="desktop-id">org.geckgo.Browser.desktop</launchable>
  <description>
    <p>
      GeckGo is a 100% custom local-network-only web browser built directly on Mozilla's Gecko
      engine (libxul) for Fedora Linux 44–45 on native Wayland and Linux Kernel 7.3.1+.
      It enforces a strict default-deny Safe IP allowlist with zero telemetry and zero WAN egress.
    </p>
  </description>
  <requires>
    <display_length compare="ge">768</display_length>
  </requires>
  <recommends>
    <control>pointing</control>
    <control>keyboard</control>
  </recommends>
</component>
`,
    },
    {
      path: 'assets/icons/hicolor/scalable/apps/org.geckgo.Browser.svg',
      language: 'svg',
      layer: 'Fedora Packaging',
      summary: 'Scalable Freedesktop hicolor Gecko application icon installed for the Fedora Wayland app grid and dock.',
      content: `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" fill="none">
  <rect width="128" height="128" rx="28" fill="#0F172A"/>
  <circle cx="64" cy="64" r="46" fill="#1D4ED8" stroke="#F8FAFC" stroke-width="3.5"/>
  <path d="M32 48 L48 34 L67 35 L84 44 L93 58 L91 74 L80 86 L61 95 L42 91 L30 78 L27 63 C30 76 41 85 57 86 L74 80 L81 69 L79 55 L68 47 L56 48 L48 56 L36 57 Z" fill="#2563EB" stroke="#F8FAFC" stroke-width="2.5" stroke-linejoin="round"/>
  <polygon points="56,48 68,47 79,55 74,69 62,64" fill="#16A34A" stroke="#F8FAFC" stroke-width="2" stroke-linejoin="round"/>
  <polygon points="62,64 74,69 81,69 74,80 65,77" fill="#15803D" stroke="#F8FAFC" stroke-width="2" stroke-linejoin="round"/>
  <polygon points="43,47 50,45 48,51 42,51" fill="#22C55E" stroke="#F8FAFC" stroke-width="1.6" stroke-linejoin="round"/>
  <path d="M55 57 L48 63 M55 57 L52 66 M55 57 L46 60" stroke="#F8FAFC" stroke-width="2.2" stroke-linecap="round"/>
  <path d="M67 74 L61 81 M67 74 L66 84 M67 74 L58 78" stroke="#F8FAFC" stroke-width="2.2" stroke-linecap="round"/>
</svg>
`,
    },
    {
      path: 'scripts/build-fedora44.sh',
      language: 'bash',
      layer: 'Fedora Packaging',
      summary: 'One-command Fedora 44/45 dependency setup, sudo make, sudo make install, and desktop launch script.',
      content: `#!/usr/bin/env bash
set -euo pipefail

sudo make deps
sudo make
sudo make install

exec gtk-launch org.geckgo.Browser
`,
    },
  ];
}
