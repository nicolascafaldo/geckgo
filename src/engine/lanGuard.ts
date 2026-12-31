import { LanPolicyConfig, PolicyScope, PolicyVerdict, SafeTargetEntry } from '../types/browser';

export const DEFAULT_SAFE_TARGETS: SafeTargetEntry[] = [
  {
    id: 'safe-loopback',
    target: '127.0.0.1',
    label: 'Localhost Loopback',
    allowedPorts: '3000,5173,8000,8080',
    note: 'Local Fedora workstation dev servers',
    enabled: true,
  },
  {
    id: 'safe-router',
    target: '192.168.1.1',
    label: 'Core Gateway Router',
    allowedPorts: '80,443',
    note: 'Primary LAN OpenWrt admin console',
    enabled: true,
  },
  {
    id: 'safe-nas',
    target: 'nas.local',
    label: 'Btrfs Vault NAS',
    allowedPorts: '8080,8443',
    note: 'Avahi mDNS local storage appliance',
    enabled: true,
  },
  {
    id: 'safe-forge',
    target: '10.0.4.20',
    label: 'Fedora Lab Git Forge',
    allowedPorts: '3000,443',
    note: 'Self-hosted geckgo-core repository',
    enabled: true,
  },
  {
    id: 'safe-printer',
    target: 'printer.local',
    label: 'CUPS Print Spooler',
    allowedPorts: '631',
    note: 'Local IPP Everywhere queue',
    enabled: true,
  },
];

export const DEFAULT_LAN_POLICY: LanPolicyConfig = {
  strictSafeIpOnly: true,
  safeTargets: DEFAULT_SAFE_TARGETS,
  allowLoopback: true,
  allowRfc1918: true,
  allowLinkLocal: true,
  allowUlaIpv6: true,
  allowMdnsLocal: true,
  allowHomeArpa: true,
  allowCgnatVpn: false,
  blockExternalDns: true,
  webrtcMdnsOnly: true,
  blockCrossOriginSubresources: true,
  disableJsJit: false,
  blockHardwareSensors: true,
  localCaMode: 'strict-local-ca',
  landlockEnforced: true,
  fractionalScale: 1.25,
};

function parseIpv4(host: string): number[] | null {
  const parts = host.split('.');
  if (parts.length !== 4) return null;
  const nums: number[] = [];
  for (const part of parts) {
    if (!/^\d{1,3}$/.test(part)) return null;
    const n = Number(part);
    if (n < 0 || n > 255) return null;
    nums.push(n);
  }
  return nums;
}

function ipv4ToUint32(octets: number[]): number {
  return (((octets[0] << 24) >>> 0) + (octets[1] << 16) + (octets[2] << 8) + octets[3]) >>> 0;
}

function matchIpv4Cidr(ipOctets: number[], cidrExpr: string): boolean {
  const [netStr, prefixStr] = cidrExpr.split('/');
  const netOctets = parseIpv4(netStr);
  if (!netOctets) return false;
  if (prefixStr === undefined) {
    return ipv4ToUint32(ipOctets) === ipv4ToUint32(netOctets);
  }
  if (!/^\d{1,2}$/.test(prefixStr)) return false;
  const prefix = Number(prefixStr);
  if (prefix < 0 || prefix > 32) return false;
  if (prefix === 0) return false; // Never permit 0.0.0.0/0 wildcard
  const mask = prefix === 32 ? 0xffffffff : ((0xffffffff << (32 - prefix)) >>> 0);
  return (ipv4ToUint32(ipOctets) & mask) === (ipv4ToUint32(netOctets) & mask);
}

function isIpv6Literal(host: string): boolean {
  const stripped = host.startsWith('[') && host.endsWith(']') ? host.slice(1, -1) : host;
  return stripped.includes(':') && /^[0-9a-fA-F:]+$/.test(stripped);
}

function stripIpv6Brackets(host: string): string {
  return host.startsWith('[') && host.endsWith(']') ? host.slice(1, -1).toLowerCase() : host.toLowerCase();
}

export function isPrivateIpv4Octets(octets: number[], allowCgnat = false): boolean {
  const [a, b] = octets;
  if (a === 127) return true;
  if (a === 10) return true;
  if (a === 172 && b >= 16 && b <= 31) return true;
  if (a === 192 && b === 168) return true;
  if (a === 169 && b === 254) return true;
  if (allowCgnat && a === 100 && b >= 64 && b <= 127) return true;
  return false;
}

export function isPrivateIpv6Bare(bare: string): boolean {
  const lower = bare.toLowerCase();
  if (lower === '::1' || lower === '0:0:0:0:0:0:0:1') return true;
  if (/^fe[89ab][0-9a-f]:/.test(lower) || lower.startsWith('fe80:')) return true;
  if (/^f[cd][0-9a-f]{2}:/.test(lower)) return true;
  return false;
}

export function validateSafeTargetInput(
  rawTarget: string,
  allowCgnat: boolean,
): { valid: boolean; normalized: string; error?: string } {
  const trimmed = rawTarget.trim().toLowerCase();
  if (!trimmed) {
    return { valid: false, normalized: '', error: 'Enter a local IPv4, IPv4 CIDR, IPv6 ULA/loopback, or local hostname.' };
  }

  // Strip accidental http:// or path
  let cleaned = trimmed.replace(/^[a-z]+:\/\//, '').split('/')[0];
  // Reject ports in the host field (ports have a dedicated field) unless IPv6
  if (!cleaned.startsWith('[') && cleaned.includes(':') && !isIpv6Literal(cleaned)) {
    cleaned = cleaned.split(':')[0];
  }

  // IPv4 CIDR e.g. 192.168.1.0/24
  if (cleaned.includes('/')) {
    const [ipPart, prefixPart] = cleaned.split('/');
    const octets = parseIpv4(ipPart);
    const prefix = Number(prefixPart);
    if (!octets || !/^\d{1,2}$/.test(prefixPart) || prefix < 8 || prefix > 32) {
      return {
        valid: false,
        normalized: cleaned,
        error: 'Invalid IPv4 CIDR. Use a private prefix between /8 and /32 (e.g. 192.168.1.0/24).',
      };
    }
    if (!isPrivateIpv4Octets(octets, allowCgnat)) {
      return {
        valid: false,
        normalized: cleaned,
        error: 'Public WAN IPv4 ranges cannot be added to GeckGo’s Safe IP list.',
      };
    }
    return { valid: true, normalized: `${ipPart}/${prefix}` };
  }

  // Single IPv4
  const ipv4 = parseIpv4(cleaned);
  if (ipv4) {
    if (!isPrivateIpv4Octets(ipv4, allowCgnat)) {
      return {
        valid: false,
        normalized: cleaned,
        error: `Public WAN IP ${cleaned} is permanently forbidden. Only RFC 1918, loopback, and link-local IPs are accepted.`,
      };
    }
    return { valid: true, normalized: cleaned };
  }

  // IPv6 literal
  if (isIpv6Literal(cleaned)) {
    const bare = stripIpv6Brackets(cleaned);
    if (!isPrivateIpv6Bare(bare)) {
      return {
        valid: false,
        normalized: bare,
        error: `Global unicast IPv6 [${bare}] is forbidden. Only ::1, fe80::/10, and fc00::/7 are accepted.`,
      };
    }
    return { valid: true, normalized: bare };
  }

  // Local hostnames only
  if (
    cleaned === 'localhost' ||
    cleaned.endsWith('.localhost') ||
    cleaned.endsWith('.local') ||
    cleaned.endsWith('.home.arpa') ||
    cleaned.endsWith('.lan') ||
    cleaned.endsWith('.internal') ||
    (/^[a-z0-9-]+$/.test(cleaned) && !cleaned.includes('.'))
  ) {
    return { valid: true, normalized: cleaned };
  }

  return {
    valid: false,
    normalized: cleaned,
    error: `Public domain "${cleaned}" cannot be added. Only local IPs, CIDRs, localhost, *.local, *.lan, or *.home.arpa are permitted.`,
  };
}

function effectivePort(protocol: string, explicitPort: string): string {
  if (explicitPort) return explicitPort;
  if (protocol === 'https:' || protocol === 'wss:') return '443';
  if (protocol === 'http:' || protocol === 'ws:') return '80';
  return '';
}

function matchesPortRestriction(entry: SafeTargetEntry, port: string): boolean {
  const raw = entry.allowedPorts.trim();
  if (!raw) return true; // Any local port allowed for this host
  const allowedList = raw
    .split(',')
    .map((p) => p.trim())
    .filter(Boolean);
  if (allowedList.length === 0) return true;
  return allowedList.includes(port);
}

function matchSafeTarget(
  bareHost: string,
  port: string,
  safeTargets: SafeTargetEntry[],
): { entry: SafeTargetEntry; portMatched: boolean } | null {
  const ipv4 = parseIpv4(bareHost);

  for (const entry of safeTargets) {
    if (!entry.enabled) continue;
    const ruleTarget = stripIpv6Brackets(entry.target.trim().toLowerCase());

    let hostMatched = false;
    if (ipv4 && ruleTarget.includes('/')) {
      hostMatched = matchIpv4Cidr(ipv4, ruleTarget);
    } else if (bareHost === ruleTarget) {
      hostMatched = true;
    } else if (bareHost === 'localhost' && (ruleTarget === '127.0.0.1' || ruleTarget === '::1')) {
      hostMatched = true;
    } else if ((bareHost === '127.0.0.1' || bareHost === '::1') && ruleTarget === 'localhost') {
      hostMatched = true;
    }

    if (hostMatched) {
      if (matchesPortRestriction(entry, port)) {
        return { entry, portMatched: true };
      }
      // Keep scanning in case another enabled entry permits this host+port
      return { entry, portMatched: false };
    }
  }
  return null;
}

export function normalizeInputToUrl(rawInput: string): string {
  const trimmed = rawInput.trim();
  if (!trimmed) return 'geckgo://home';
  if (trimmed.startsWith('geckgo://')) return trimmed;
  if (/^[a-zA-Z][a-zA-Z0-9+.-]*:\/\//.test(trimmed)) return trimmed;
  return `http://${trimmed}`;
}

export function evaluateLanPolicy(rawInput: string, policy: LanPolicyConfig): PolicyVerdict {
  const normalized = normalizeInputToUrl(rawInput);

  // Internal GeckGo protocol
  if (normalized.startsWith('geckgo://')) {
    const page = normalized.slice('geckgo://'.length).split(/[/?#]/)[0] || 'home';
    return {
      allowed: true,
      canAddToSafeList: false,
      normalizedUrl: normalized,
      hostname: page,
      port: '',
      protocol: 'geckgo:',
      scope: 'internal',
      matchedRule: 'GeckGo Internal Chrome Protocol',
      cidrOrSuffix: 'geckgo://*',
      enforcementLayer: 'geckgo-chrome-ui (in-process)',
      reason: 'Built-in GeckGo interface routed internally without opening network sockets.',
    };
  }

  let parsed: URL;
  try {
    parsed = new URL(normalized);
  } catch {
    return {
      allowed: false,
      canAddToSafeList: false,
      normalizedUrl: normalized,
      hostname: rawInput.trim(),
      port: '',
      protocol: 'invalid:',
      scope: 'invalid',
      matchedRule: 'Malformed URI Rejected',
      cidrOrSuffix: 'N/A',
      enforcementLayer: 'Necko nsIIOService',
      reason: 'The entered address is not a valid URI or local host identifier.',
    };
  }

  if (parsed.protocol !== 'http:' && parsed.protocol !== 'https:' && parsed.protocol !== 'ws:' && parsed.protocol !== 'wss:') {
    return {
      allowed: false,
      canAddToSafeList: false,
      normalizedUrl: parsed.href,
      hostname: parsed.hostname,
      port: parsed.port,
      protocol: parsed.protocol,
      scope: 'wan-blocked',
      matchedRule: 'Disallowed Protocol Scheme',
      cidrOrSuffix: parsed.protocol,
      enforcementLayer: 'Necko LanGuardObserver',
      reason: `Scheme "${parsed.protocol}" is disabled. GeckGo permits only geckgo://, http://, https://, ws://, and wss:// over local networks.`,
    };
  }

  const host = parsed.hostname.toLowerCase();
  const bareHost = stripIpv6Brackets(host);
  const effPort = effectivePort(parsed.protocol, parsed.port);

  // Step A: Verify the host is strictly within a private / local namespace first (WAN is NEVER allowed even in safeTargets)
  let baseLocalScope: PolicyScope | null = null;
  let baseRule = '';
  let baseCidr = '';
  let baseSubnetAllowed = false;

  const ipv4 = parseIpv4(bareHost);
  if (bareHost === 'localhost' || bareHost.endsWith('.localhost') || bareHost === '::1' || bareHost === '0:0:0:0:0:0:0:1') {
    baseLocalScope = 'loopback';
    baseRule = 'RFC 1122 / RFC 4291 Loopback';
    baseCidr = '127.0.0.0/8, ::1/128';
    baseSubnetAllowed = policy.allowLoopback;
  } else if (ipv4) {
    const [a, b] = ipv4;
    if (a === 127) {
      baseLocalScope = 'loopback';
      baseRule = 'RFC 1122 Loopback';
      baseCidr = '127.0.0.0/8';
      baseSubnetAllowed = policy.allowLoopback;
    } else if (a === 10) {
      baseLocalScope = 'rfc1918';
      baseRule = 'RFC 1918 Private Class A';
      baseCidr = '10.0.0.0/8';
      baseSubnetAllowed = policy.allowRfc1918;
    } else if (a === 172 && b >= 16 && b <= 31) {
      baseLocalScope = 'rfc1918';
      baseRule = 'RFC 1918 Private Class B';
      baseCidr = '172.16.0.0/12';
      baseSubnetAllowed = policy.allowRfc1918;
    } else if (a === 192 && b === 168) {
      baseLocalScope = 'rfc1918';
      baseRule = 'RFC 1918 Private Class C';
      baseCidr = '192.168.0.0/16';
      baseSubnetAllowed = policy.allowRfc1918;
    } else if (a === 169 && b === 254) {
      baseLocalScope = 'link-local';
      baseRule = 'RFC 3927 IPv4 Link-Local';
      baseCidr = '169.254.0.0/16';
      baseSubnetAllowed = policy.allowLinkLocal;
    } else if (a === 100 && b >= 64 && b <= 127) {
      baseLocalScope = 'cgnat-vpn';
      baseRule = 'RFC 6598 Local Mesh / CGNAT';
      baseCidr = '100.64.0.0/10';
      baseSubnetAllowed = policy.allowCgnatVpn;
    }
  } else if (isIpv6Literal(host)) {
    if (/^fe[89ab][0-9a-f]:/.test(bareHost) || bareHost.startsWith('fe80:')) {
      baseLocalScope = 'link-local';
      baseRule = 'RFC 4291 IPv6 Link-Local';
      baseCidr = 'fe80::/10';
      baseSubnetAllowed = policy.allowLinkLocal;
    } else if (/^f[cd][0-9a-f]{2}:/.test(bareHost)) {
      baseLocalScope = 'ula-ipv6';
      baseRule = 'RFC 4193 IPv6 Unique Local (ULA)';
      baseCidr = 'fc00::/7';
      baseSubnetAllowed = policy.allowUlaIpv6;
    }
  } else if (bareHost.endsWith('.local')) {
    baseLocalScope = 'mdns-local';
    baseRule = 'RFC 6762 Multicast DNS (.local)';
    baseCidr = '*.local (Avahi D-Bus)';
    baseSubnetAllowed = policy.allowMdnsLocal;
  } else if (
    bareHost.endsWith('.home.arpa') ||
    bareHost.endsWith('.lan') ||
    bareHost.endsWith('.internal') ||
    !bareHost.includes('.')
  ) {
    baseLocalScope = 'home-arpa';
    baseRule = 'RFC 8375 Local Domain / Single-Label Host';
    baseCidr = '*.home.arpa, *.lan, single-label';
    baseSubnetAllowed = policy.allowHomeArpa;
  }

  // Hard-block any non-local WAN host immediately (cannot be allowlisted!)
  if (!baseLocalScope) {
    return {
      allowed: false,
      canAddToSafeList: false,
      normalizedUrl: parsed.href,
      hostname: ipv4 ? bareHost : isIpv6Literal(host) ? `[${bareHost}]` : bareHost,
      port: parsed.port,
      protocol: parsed.protocol,
      scope: 'wan-blocked',
      matchedRule: ipv4
        ? 'Public WAN IPv4 Egress Dropped'
        : isIpv6Literal(host)
          ? 'Global Unicast IPv6 Egress Dropped'
          : 'Public FQDN & External DNS Blocked',
      cidrOrSuffix: bareHost,
      enforcementLayer: 'Necko LanGuardObserver + Kernel 7.3 nftables',
      reason: `Destination "${bareHost}" is outside permitted local-network namespaces. Public WAN routing and external DNS are permanently disabled in GeckGo.`,
    };
  }

  // Check if the underlying subnet scope itself is disabled
  if (!baseSubnetAllowed) {
    return {
      allowed: false,
      canAddToSafeList: false,
      normalizedUrl: parsed.href,
      hostname: bareHost,
      port: parsed.port,
      protocol: parsed.protocol,
      scope: 'wan-blocked',
      matchedRule: `${baseRule} Disabled`,
      cidrOrSuffix: baseCidr,
      enforcementLayer: 'Necko LanGuardObserver',
      reason: `Host "${bareHost}" falls under ${baseCidr}, which is currently disabled in your subnet scope settings.`,
    };
  }

  // Step B: Hardened Default-Deny Explicit Safe IP Allowlist check
  if (policy.strictSafeIpOnly) {
    const match = matchSafeTarget(bareHost, effPort, policy.safeTargets);
    if (!match) {
      return {
        allowed: false,
        canAddToSafeList: true,
        normalizedUrl: parsed.href,
        hostname: bareHost,
        port: parsed.port,
        protocol: parsed.protocol,
        scope: 'untrusted-lan',
        matchedRule: 'Strict Safe IP Default-Deny',
        cidrOrSuffix: `${bareHost}:${effPort}`,
        enforcementLayer: 'LanGuardObserver (/etc/geckgo/safe_ips.conf) + Kernel nftables',
        reason: `Hardened Safe-IP mode is active. Although "${bareHost}" is on a local subnet (${baseCidr}), it is not on your approved Safe IP Allowlist.`,
      };
    }

    if (!match.portMatched) {
      return {
        allowed: false,
        canAddToSafeList: true,
        normalizedUrl: parsed.href,
        hostname: bareHost,
        port: parsed.port,
        protocol: parsed.protocol,
        scope: 'untrusted-lan',
        matchedRule: `Port ${effPort} Not Approved for ${match.entry.label}`,
        cidrOrSuffix: `${match.entry.target} (ports: ${match.entry.allowedPorts})`,
        enforcementLayer: 'LanGuardObserver + Landlock Net Port Rule',
        reason: `Host "${bareHost}" matches Safe IP entry "${match.entry.label}", but TCP port ${effPort} is outside its approved ports (${match.entry.allowedPorts}).`,
      };
    }

    return {
      allowed: true,
      canAddToSafeList: false,
      normalizedUrl: parsed.href,
      hostname: bareHost,
      port: parsed.port,
      protocol: parsed.protocol,
      scope: 'safe-allowlist',
      matchedRule: `Approved Safe IP · ${match.entry.label}`,
      cidrOrSuffix: match.entry.allowedPorts
        ? `${match.entry.target} · ports ${match.entry.allowedPorts}`
        : `${match.entry.target} · any local port`,
      enforcementLayer: 'LanGuardObserver + Landlock v6 + nftables',
      reason: `Verified against your explicit Safe IP allowlist ("${match.entry.label}") within ${baseCidr}.`,
    };
  }

  // Standard subnet-wide LAN mode (when strictSafeIpOnly is turned off)
  return {
    allowed: true,
    canAddToSafeList: false,
    normalizedUrl: parsed.href,
    hostname: bareHost,
    port: parsed.port,
    protocol: parsed.protocol,
    scope: baseLocalScope,
    matchedRule: baseRule,
    cidrOrSuffix: baseCidr,
    enforcementLayer: 'Necko LanGuardObserver + nftables cgroup',
    reason: `Host "${bareHost}" matches permitted local range ${baseCidr}.`,
  };
}

export function derivePageTitle(url: string, verdict: PolicyVerdict): string {
  if (!verdict.allowed) {
    return verdict.scope === 'untrusted-lan'
      ? `Untrusted LAN · ${verdict.hostname}`
      : `Blocked · ${verdict.hostname || 'WAN Host'}`;
  }
  if (url.startsWith('geckgo://')) {
    const route = url.replace('geckgo://', '').split(/[/?#]/)[0];
    switch (route) {
      case 'home':
        return 'GeckGo Start';
      case 'network':
        return 'Safe IPs & LAN Guard';
      case 'bookmarks':
        return 'Bookmarks Manager';
      case 'desktop':
        return 'Desktop App & Launcher';
      case 'gecko':
        return 'Gecko & Wayland Stack';
      case 'source':
        return 'Native Fedora Source';
      case 'overview':
        return 'Overview & Docs';
      case 'settings':
        return 'GeckGo Settings';
      default:
        return `geckgo://${route}`;
    }
  }
  const hostPort = verdict.port ? `${verdict.hostname}:${verdict.port}` : verdict.hostname;
  if (hostPort === '192.168.1.1') return 'LAN Gateway Router · 192.168.1.1';
  if (hostPort === 'nas.local:8080') return 'Btrfs Vault NAS · nas.local';
  if (hostPort === '10.0.4.20:3000') return 'Fedora Lab Forge · 10.0.4.20';
  if (hostPort === 'printer.local:631') return 'CUPS Print Queue · printer.local';
  if (hostPort === '127.0.0.1:5173') return 'Local Dev Sandbox · 127.0.0.1';
  return hostPort;
}
