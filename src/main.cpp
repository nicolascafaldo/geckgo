// GeckGo — Hardened Zero-Telemetry Local-Network-Only Browser
// Pure Wayland (xdg-shell) + OpenGL ES 2 (EGL) + xkbcommon + libcurl.
// Zero GTK, zero GDK, zero Qt, zero MATE, zero X11.

#include "chrome/GlBrowserApp.hpp"
#include "net/LanGuardObserver.hpp"
#include "wayland/WaylandGlWindow.hpp"

#include <curl/curl.h>
#include <cstdio>
#include <cstdlib>
#include <string>

int main(int argc, char** argv) {
  const char* wayland_display = std::getenv("WAYLAND_DISPLAY");
  if (!wayland_display || wayland_display[0] == '\0') {
    std::fprintf(stderr, "geckgo: error: WAYLAND_DISPLAY is not set (GeckGo requires a Wayland session)\n");
    return EXIT_FAILURE;
  }
  unsetenv("DISPLAY");

  curl_global_init(CURL_GLOBAL_DEFAULT);

  const char* home = std::getenv("HOME");
  const std::string cfg_dir = (home && home[0] != '\0') ? (std::string(home) + "/.config/geckgo") : "/tmp/geckgo";
  const std::string user_safe_ips = cfg_dir + "/safe_ips.conf";
  const std::string user_bookmarks = cfg_dir + "/bookmarks.tsv";

  geckgo::LanGuardObserver lan_guard;
  const bool loaded_sys = lan_guard.load_safe_ips_file("/etc/geckgo/safe_ips.conf", false, false);
  const bool loaded_user = lan_guard.load_safe_ips_file(user_safe_ips, loaded_sys, true);
  if (!loaded_sys && !loaded_user) {
    lan_guard.add_user_rule("localhost", "*", "Localhost");
    lan_guard.add_user_rule("127.0.0.1", "*", "Loopback IPv4");
    lan_guard.add_user_rule("::1", "*", "Loopback IPv6");
    lan_guard.add_user_rule("192.168.1.1", "80,443", "Router Admin");
    lan_guard.save_user_rules(user_safe_ips);
  }

  geckgo::BookmarkStore bookmarks;
  if (!bookmarks.load(user_bookmarks)) {
    bookmarks.add("Home", "geckgo://home", "GeckGo");
    bookmarks.add("Safe-IPs", "geckgo://network", "GeckGo");
    bookmarks.add("Localhost :3000", "http://localhost:3000", "Dev");
    bookmarks.add("Router", "http://192.168.1.1", "LAN");
    bookmarks.save(user_bookmarks);
  }

  geckgo::WaylandGlWindow window;
  if (!window.open("GeckGo - Local-Network Browser", "org.geckgo.Browser", 1024, 700)) {
    curl_global_cleanup();
    return EXIT_FAILURE;
  }

  geckgo::GlBrowserApp app(window, lan_guard, bookmarks, user_safe_ips, user_bookmarks);
  const std::string initial_uri = (argc > 1 && argv[1] && argv[1][0] != '\0') ? std::string(argv[1]) : "geckgo://home";
  app.open_tab(initial_uri, true);

  const int rc = app.run();
  curl_global_cleanup();
  return rc;
}
