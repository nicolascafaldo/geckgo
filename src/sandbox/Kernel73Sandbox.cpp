// GeckGo Kernel 7.3.1+ Isolation Layer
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
