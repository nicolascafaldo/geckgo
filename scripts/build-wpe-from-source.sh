#!/usr/bin/env bash
# GeckGo — Build WPE WebKit (libwpe + WPEBackend-fdo + WPEWebKit) from official upstream source
# Installs cleanly into /opt/geckgo-wpe (or $WPE_PREFIX) with zero GTK/GDK/Qt dependencies.
set -euo pipefail

WPE_PREFIX="${WPE_PREFIX:-/opt/geckgo-wpe}"
LIBWPE_VERSION="${LIBWPE_VERSION:-1.16.3}"
WPEFDO_VERSION="${WPEFDO_VERSION:-1.16.1}"
WPEWEBKIT_VERSION="${WPEWEBKIT_VERSION:-}"
WORK_DIR="${WORK_DIR:-/tmp/geckgo-wpe-build}"
JOBS="${JOBS:-$(nproc)}"

echo "=== GeckGo WPE WebKit Source Builder ==="
echo "Install prefix : ${WPE_PREFIX}"
echo "Work directory : ${WORK_DIR}"
echo "Parallel jobs  : ${JOBS}"
echo ""

# 1. Install Fedora / Debian build dependencies (zero GTK/GDK/Qt)
if command -v dnf >/dev/null 2>&1; then
  echo "[1/5] Installing Fedora WPE WebKit build dependencies..."
  sudo dnf install -y --skip-unavailable \
    gcc gcc-c++ cmake ninja-build meson pkgconf-pkg-config curl tar xz \
    gperf bison flex ruby python3 perl unifdef \
    wayland-devel wayland-protocols-devel mesa-libEGL-devel mesa-libGLES-devel \
    libepoxy-devel libdrm-devel mesa-libgbm-devel libxkbcommon-devel \
    freetype-devel fontconfig-devel cairo-devel harfbuzz-devel \
    glib2-devel libicu-devel libsoup3-devel libgcrypt-devel libtasn1-devel \
    sqlite-devel libxml2-devel libxslt-devel libjpeg-turbo-devel libpng-devel \
    libwebp-devel lcms2-devel woff2-devel libavif-devel libjxl-devel \
    gstreamer1-devel gstreamer1-plugins-base-devel gstreamer1-plugins-bad-free-devel \
    libseccomp-devel bubblewrap xdg-dbus-proxy libcurl-devel
elif command -v apt-get >/dev/null 2>&1; then
  echo "[1/5] Installing Debian/Ubuntu WPE WebKit build dependencies..."
  sudo apt-get update
  sudo apt-get install -y \
    gcc g++ cmake ninja-build meson pkg-config curl tar xz-utils \
    gperf bison flex ruby python3 perl unifdef \
    libwayland-dev wayland-protocols libegl-dev libgles-dev \
    libepoxy-dev libdrm-dev libgbm-dev libxkbcommon-dev \
    libfreetype-dev libfontconfig-dev libcairo2-dev libharfbuzz-dev \
    libglib2.0-dev libicu-dev libsoup-3.0-dev libgcrypt20-dev libtasn1-6-dev \
    libsqlite3-dev libxml2-dev libxslt1-dev libjpeg-dev libpng-dev \
    libwebp-dev liblcms2-dev libwoff-dev libavif-dev \
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev \
    libseccomp-dev bubblewrap xdg-dbus-proxy libcurl4-openssl-dev
fi

mkdir -p "${WORK_DIR}"
sudo mkdir -p "${WPE_PREFIX}"
sudo chown -R "$(id -u):$(id -g)" "${WPE_PREFIX}"

export PKG_CONFIG_PATH="${WPE_PREFIX}/lib64/pkgconfig:${WPE_PREFIX}/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
export LD_LIBRARY_PATH="${WPE_PREFIX}/lib64:${WPE_PREFIX}/lib:${LD_LIBRARY_PATH:-}"

# 2. Build libwpe
echo "[2/5] Building libwpe ${LIBWPE_VERSION}..."
cd "${WORK_DIR}"
if [ ! -d "libwpe-${LIBWPE_VERSION}" ]; then
  curl -fL "https://github.com/WebPlatformForEmbedded/libwpe/archive/refs/tags/${LIBWPE_VERSION}.tar.gz" -o "libwpe-${LIBWPE_VERSION}.tar.gz"
  tar -xzf "libwpe-${LIBWPE_VERSION}.tar.gz"
fi
meson setup "libwpe-${LIBWPE_VERSION}/build" "libwpe-${LIBWPE_VERSION}" \
  --prefix="${WPE_PREFIX}" --buildtype=release -Dbuild_docs=false --wipe 2>/dev/null || \
meson setup "libwpe-${LIBWPE_VERSION}/build" "libwpe-${LIBWPE_VERSION}" \
  --prefix="${WPE_PREFIX}" --buildtype=release -Dbuild_docs=false
ninja -C "libwpe-${LIBWPE_VERSION}/build" -j "${JOBS}"
ninja -C "libwpe-${LIBWPE_VERSION}/build" install

# 3. Build WPEBackend-fdo
echo "[3/5] Building WPEBackend-fdo ${WPEFDO_VERSION}..."
cd "${WORK_DIR}"
if [ ! -d "WPEBackend-fdo-${WPEFDO_VERSION}" ]; then
  curl -fL "https://github.com/Igalia/WPEBackend-fdo/archive/refs/tags/${WPEFDO_VERSION}.tar.gz" -o "WPEBackend-fdo-${WPEFDO_VERSION}.tar.gz"
  tar -xzf "WPEBackend-fdo-${WPEFDO_VERSION}.tar.gz"
fi
meson setup "WPEBackend-fdo-${WPEFDO_VERSION}/build" "WPEBackend-fdo-${WPEFDO_VERSION}" \
  --prefix="${WPE_PREFIX}" --buildtype=release -Dbuild_docs=false --wipe 2>/dev/null || \
meson setup "WPEBackend-fdo-${WPEFDO_VERSION}/build" "WPEBackend-fdo-${WPEFDO_VERSION}" \
  --prefix="${WPE_PREFIX}" --buildtype=release -Dbuild_docs=false
ninja -C "WPEBackend-fdo-${WPEFDO_VERSION}/build" -j "${JOBS}"
ninja -C "WPEBackend-fdo-${WPEFDO_VERSION}/build" install

# 4. Resolve latest stable WPEWebKit release if not pinned
if [ -z "${WPEWEBKIT_VERSION}" ]; then
  echo "[4/5] Discovering latest stable WPEWebKit release from wpewebkit.org..."
  WPEWEBKIT_VERSION="$(curl -fsSL https://wpewebkit.org/releases/ | \
    grep -oE 'wpewebkit-2\.[0-9]+\.[0-9]+\.tar\.xz' | \
    sed -E 's/^wpewebkit-(.*)\.tar\.xz$/\1/' | \
    sort -V | tail -n 1 || true)"
  if [ -z "${WPEWEBKIT_VERSION}" ]; then
    WPEWEBKIT_VERSION="2.48.5"
  fi
fi
echo "Building WPEWebKit ${WPEWEBKIT_VERSION} (this is a full browser engine build and may take 20-60 min)..."
cd "${WORK_DIR}"
if [ ! -d "wpewebkit-${WPEWEBKIT_VERSION}" ]; then
  curl -fL "https://wpewebkit.org/releases/wpewebkit-${WPEWEBKIT_VERSION}.tar.xz" -o "wpewebkit-${WPEWEBKIT_VERSION}.tar.xz"
  tar -xJf "wpewebkit-${WPEWEBKIT_VERSION}.tar.xz"
fi

cmake -S "wpewebkit-${WPEWEBKIT_VERSION}" -B "wpewebkit-${WPEWEBKIT_VERSION}/build" -G Ninja \
  -DPORT=WPE \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="${WPE_PREFIX}" \
  -DENABLE_DOCUMENTATION=OFF \
  -DENABLE_INTROSPECTION=OFF \
  -DENABLE_WEBDRIVER=OFF \
  -DENABLE_MINIBROWSER=OFF \
  -DENABLE_GAMEPAD=OFF \
  -DENABLE_JOURNALD_LOG=OFF \
  -DENABLE_BUBBLEWRAP_SANDBOX=ON \
  -DUSE_SYSTEM_MALLOC=ON

ninja -C "wpewebkit-${WPEWEBKIT_VERSION}/build" -j "${JOBS}"
ninja -C "wpewebkit-${WPEWEBKIT_VERSION}/build" install

echo ""
echo "[5/5] WPE WebKit installed to ${WPE_PREFIX}!"
echo "Now rebuild GeckGo with:"
echo "  make clean && make && sudo make install"
