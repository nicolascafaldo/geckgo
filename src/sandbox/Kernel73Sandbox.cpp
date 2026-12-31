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
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
void allow_ro(int fd, const char* path, bool allow_exec = false) {
  int p = open(path, O_PATH | O_CLOEXEC);
  if (p < 0) return;
  uint64_t access = LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR;
  if (allow_exec) access |= LANDLOCK_ACCESS_FS_EXECUTE;
  struct landlock_path_beneath_attr a = {
      .allowed_access = access,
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
  if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) {
    std::fprintf(stderr, "geckgo: prctl(PR_SET_NO_NEW_PRIVS) failed: %s\n", std::strerror(errno));
    return false;
  }

  const int abi = ll_create(nullptr, 0, LANDLOCK_CREATE_RULESET_VERSION);
  if (abi >= 1) {
    struct landlock_ruleset_attr ruleset = {};
    ruleset.handled_access_fs = LANDLOCK_ACCESS_FS_EXECUTE | LANDLOCK_ACCESS_FS_WRITE_FILE |
                                LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR |
                                LANDLOCK_ACCESS_FS_REMOVE_FILE | LANDLOCK_ACCESS_FS_MAKE_REG;
#ifdef LANDLOCK_ACCESS_NET_BIND_TCP
    if (abi >= 4) {
      ruleset.handled_access_net = LANDLOCK_ACCESS_NET_BIND_TCP | LANDLOCK_ACCESS_NET_CONNECT_TCP;
    }
#endif

    int ruleset_fd = ll_create(&ruleset, sizeof(ruleset), 0);
    if (ruleset_fd >= 0) {
      allow_ro(ruleset_fd, "/usr/lib64", true);
      allow_ro(ruleset_fd, "/usr/lib", true);
      allow_ro(ruleset_fd, "/lib64", true);
      allow_ro(ruleset_fd, "/lib", true);
      allow_ro(ruleset_fd, "/usr/share/fonts");
      allow_ro(ruleset_fd, "/usr/share/geckgo");
      allow_ro(ruleset_fd, "/usr/share/glvnd");
      allow_ro(ruleset_fd, "/usr/share/drirc.d");
      allow_ro(ruleset_fd, "/etc/geckgo");
      allow_ro(ruleset_fd, "/etc/pki/ca-trust");
      allow_ro(ruleset_fd, "/etc/ld.so.cache");
      allow_rw(ruleset_fd, "/dev/dri");

      if (const char* xdg_runtime = std::getenv("XDG_RUNTIME_DIR")) {
        allow_rw(ruleset_fd, xdg_runtime);
      }
      if (const char* home = std::getenv("HOME")) {
        std::string cfg = std::string(home) + "/.config/geckgo";
        allow_rw(ruleset_fd, cfg.c_str());
      }

      if (ll_restrict(ruleset_fd, 0) != 0) {
        std::fprintf(stderr, "geckgo: warning: landlock_restrict_self failed: %s\n", std::strerror(errno));
      }
      close(ruleset_fd);
    } else {
      std::fprintf(stderr, "geckgo: warning: landlock_create_ruleset failed: %s\n", std::strerror(errno));
    }
  } else {
    std::fprintf(stderr, "geckgo: warning: Landlock LSM unavailable on this kernel; applying seccomp-bpf only\n");
  }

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
