project(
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
