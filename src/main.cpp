// GeckGo — Hardened Zero-Telemetry Local-Network-Only Browser (Native Wayland)
// Built with GTK4 + WebKitGTK 6.0 and strict default-deny Safe-IP LAN enforcement.

#include "chrome/BrowserWindow.hpp"
#include "net/LanGuardObserver.hpp"

#include <gtk/gtk.h>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

namespace {

struct AppState {
  geckgo::LanGuardObserver lan_guard;
  geckgo::BookmarkStore bookmarks;
  std::string user_safe_ips_path;
  std::string user_bookmarks_path;
  std::string initial_uri = "geckgo://home";
  std::unique_ptr<geckgo::BrowserWindow> window;
};

void enforce_wayland_and_zero_telemetry() {
  const char* wayland_display = std::getenv("WAYLAND_DISPLAY");
  if (wayland_display && wayland_display[0] != '\0') {
    setenv("GDK_BACKEND", "wayland", 1);
    unsetenv("DISPLAY");
  } else {
    std::fprintf(stderr, "geckgo: warning: WAYLAND_DISPLAY is not set; falling back to default GDK backend\n");
  }
  unsetenv("MOZ_TELEMETRY_REPORTING");
  setenv("WEBKIT_DISABLE_TELEMETRY", "1", 1);
}

void init_config_and_stores(AppState& state) {
  const char* home = std::getenv("HOME");
  const std::string cfg_dir = (home && home[0] != '\0') ? (std::string(home) + "/.config/geckgo") : "/tmp/geckgo";
  state.user_safe_ips_path = cfg_dir + "/safe_ips.conf";
  state.user_bookmarks_path = cfg_dir + "/bookmarks.tsv";

  const bool loaded_sys = state.lan_guard.load_safe_ips_file("/etc/geckgo/safe_ips.conf", false, false);
  const bool loaded_user = state.lan_guard.load_safe_ips_file(state.user_safe_ips_path, loaded_sys, true);

  if (!loaded_sys && !loaded_user) {
    state.lan_guard.add_user_rule("localhost", "*", "Localhost");
    state.lan_guard.add_user_rule("127.0.0.1", "*", "Loopback IPv4");
    state.lan_guard.add_user_rule("::1", "*", "Loopback IPv6");
    state.lan_guard.add_user_rule("192.168.1.1", "80,443", "Router Admin");
    state.lan_guard.save_user_rules(state.user_safe_ips_path);
  }

  if (!state.bookmarks.load(state.user_bookmarks_path)) {
    state.bookmarks.add("Home", "geckgo://home", "GeckGo");
    state.bookmarks.add("Safe-IPs", "geckgo://network", "GeckGo");
    state.bookmarks.add("Localhost :3000", "http://localhost:3000", "Dev");
    state.bookmarks.add("Router", "http://192.168.1.1", "LAN");
    state.bookmarks.save(state.user_bookmarks_path);
  }
}

void on_activate(GtkApplication* app, gpointer user_data) {
  auto* state = static_cast<AppState*>(user_data);
  if (!state->window) {
    state->window = std::make_unique<geckgo::BrowserWindow>(
        app, state->lan_guard, state->bookmarks, state->user_safe_ips_path, state->user_bookmarks_path);
    state->window->open_tab(state->initial_uri, true);
  }
  state->window->show();
}

void on_open(GtkApplication* app, GFile** files, gint n_files, const gchar*, gpointer user_data) {
  auto* state = static_cast<AppState*>(user_data);
  if (!state->window) {
    state->window = std::make_unique<geckgo::BrowserWindow>(
        app, state->lan_guard, state->bookmarks, state->user_safe_ips_path, state->user_bookmarks_path);
  }
  for (gint i = 0; i < n_files; ++i) {
    char* uri = g_file_get_uri(files[i]);
    if (uri) {
      state->window->open_tab(uri, i == n_files - 1);
      g_free(uri);
    }
  }
  state->window->show();
}

}  // namespace

int main(int argc, char** argv) {
  enforce_wayland_and_zero_telemetry();

  AppState state;
  init_config_and_stores(state);

  if (argc > 1 && argv[1] && argv[1][0] != '\0' && argv[1][0] != '-') {
    state.initial_uri = argv[1];
  }

  GtkApplication* app = gtk_application_new("org.geckgo.Browser", G_APPLICATION_HANDLES_OPEN);
  g_signal_connect(app, "activate", G_CALLBACK(on_activate), &state);
  g_signal_connect(app, "open", G_CALLBACK(on_open), &state);

  // Pass only argv[0] so custom URLs like geckgo://home or 192.168.1.1 don't trigger GFile path mangling
  char* gtk_argv[] = {argv[0], nullptr};
  const int status = g_application_run(G_APPLICATION(app), 1, gtk_argv);
  state.window.reset();
  g_object_unref(app);
  return status;
}
