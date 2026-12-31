Name:           geckgo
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
