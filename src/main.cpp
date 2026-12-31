// GeckGo — Hardened Local-Network-Only Browser Host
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
  if (!wayland_display || wayland_display[0] == '\0') return false;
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
    if (!path || path[0] == '\0') continue;
    if (void* handle = dlopen(path, RTLD_LAZY | RTLD_LOCAL)) {
      return handle;
    }
  }
  return nullptr;
}

}  // namespace

int main(int argc, char** argv) {
  if (!verify_kernel_version(GECKGO_MIN_KERNEL_MAJOR, GECKGO_MIN_KERNEL_MINOR, GECKGO_MIN_KERNEL_PATCH)) {
    struct utsname uts {};
    const char* rel = (uname(&uts) == 0) ? uts.release : "unknown";
    std::fprintf(stderr,
                 "geckgo: warning: kernel %s is older than target %d.%d.%d; continuing in compatibility mode\n",
                 rel, GECKGO_MIN_KERNEL_MAJOR, GECKGO_MIN_KERNEL_MINOR, GECKGO_MIN_KERNEL_PATCH);
    const char* strict = std::getenv("GECKGO_STRICT_KERNEL_VERSION");
    if (strict && std::string(strict) == "1") {
      std::fprintf(stderr, "geckgo: aborting because GECKGO_STRICT_KERNEL_VERSION=1\n");
      return EXIT_FAILURE;
    }
  }

  if (!verify_wayland_and_zero_telemetry()) {
    std::fprintf(stderr, "geckgo: error: WAYLAND_DISPLAY is not set (GeckGo requires a Wayland session)\n");
    return EXIT_FAILURE;
  }

  geckgo::WaylandShell shell;
  if (!shell.connect_and_create_toplevel("GeckGo", 1440, 900)) {
    std::fprintf(stderr, "geckgo: error: failed to connect to Wayland compositor or create toplevel window\n");
    return EXIT_FAILURE;
  }

  void* libxul_handle = nullptr;
#if defined(GECKGO_HAS_GECKO_SDK) && GECKGO_HAS_GECKO_SDK == 1
  nsCOMPtr<nsIFile> gre_dir;
  if (NS_FAILED(NS_NewNativeLocalFile("/usr/lib64/geckgo-gre"_ns, true, getter_AddRefs(gre_dir)))) {
    std::fprintf(stderr, "geckgo: error: failed to locate /usr/lib64/geckgo-gre\n");
    return EXIT_FAILURE;
  }
  if (NS_FAILED(XRE_InitEmbedding2(gre_dir, gre_dir, nullptr))) {
    std::fprintf(stderr, "geckgo: error: XRE_InitEmbedding2 failed\n");
    return EXIT_FAILURE;
  }
#else
  libxul_handle = load_gecko_libxul_runtime();
#endif

  geckgo::LanGuardObserver lan_guard;
  lan_guard.load_safe_ips_file("/etc/geckgo/safe_ips.conf");

  geckgo::Kernel73Sandbox sandbox;
  if (!sandbox.apply_strict_lan_confinement()) {
    std::fprintf(stderr, "geckgo: warning: failed to apply full kernel sandbox confinement\n");
    const char* strict_sb = std::getenv("GECKGO_STRICT_SANDBOX");
    if (strict_sb && std::string(strict_sb) == "1") {
      return EXIT_FAILURE;
    }
  }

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
