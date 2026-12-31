export type PolicyScope =
  | 'internal'
  | 'safe-allowlist'
  | 'loopback'
  | 'rfc1918'
  | 'link-local'
  | 'ula-ipv6'
  | 'mdns-local'
  | 'home-arpa'
  | 'cgnat-vpn'
  | 'untrusted-lan'
  | 'wan-blocked'
  | 'invalid';

export interface SafeTargetEntry {
  id: string;
  target: string; // Exact IPv4 (192.168.1.1), IPv4 CIDR (192.168.1.0/28), IPv6 (::1), or local host (nas.local)
  label: string; // User-defined custom name, e.g. "Core Gateway Router"
  allowedPorts: string; // Optional comma-separated ports e.g. "80,443,8080" or "" for any port
  note: string;
  enabled: boolean;
}

export interface LanPolicyConfig {
  strictSafeIpOnly: boolean; // Hardened default-deny: ONLY explicitly approved SafeTargetEntry hosts/IPs may connect
  safeTargets: SafeTargetEntry[];
  allowLoopback: boolean; // 127.0.0.0/8, ::1, localhost
  allowRfc1918: boolean; // 10.0.0.0/8, 172.16.0.0/12, 192.168.0.0/16
  allowLinkLocal: boolean; // 169.254.0.0/16, fe80::/10
  allowUlaIpv6: boolean; // fc00::/7
  allowMdnsLocal: boolean; // *.local via Avahi D-Bus
  allowHomeArpa: boolean; // *.home.arpa, *.lan, *.internal
  allowCgnatVpn: boolean; // 100.64.0.0/10 (RFC 6598 / WireGuard / Tailscale mesh)
  blockExternalDns: boolean;
  webrtcMdnsOnly: boolean;
  blockCrossOriginSubresources: boolean;
  disableJsJit: boolean;
  blockHardwareSensors: boolean;
  localCaMode: 'tofu' | 'strict-local-ca' | 'permissive-lan';
  landlockEnforced: boolean;
  fractionalScale: number;
}

export interface PolicyVerdict {
  allowed: boolean;
  canAddToSafeList: boolean;
  normalizedUrl: string;
  hostname: string;
  port: string;
  protocol: string;
  scope: PolicyScope;
  matchedRule: string;
  cidrOrSuffix: string;
  enforcementLayer: string;
  reason: string;
}

export interface BrowserTab {
  id: string;
  title: string;
  url: string;
  history: string[];
  historyIndex: number;
  pinned: boolean;
  isLoading: boolean;
  lastVerdict: PolicyVerdict;
}

export interface BookmarkItem {
  id: string;
  title: string;
  url: string;
  folder: string;
  note: string;
  showInBar: boolean;
}

export interface NativeSourceFile {
  path: string;
  language: 'cpp' | 'hpp' | 'meson' | 'makefile' | 'js' | 'spec' | 'conf' | 'bash' | 'md' | 'desktop' | 'xml' | 'svg' | 'html' | 'text';
  layer: 'Wayland Shell' | 'Gecko Core Glue' | 'LAN Guard' | 'Kernel 7.3 Sandbox' | 'Custom Chrome' | 'Fedora Packaging' | 'Documentation';
  summary: string;
  content: string;
}

export type TabLayoutMode = 'horizontal' | 'vertical';
export type ThemeMode = 'dark' | 'light';
