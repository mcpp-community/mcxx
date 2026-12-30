// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <sched.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <unistd.h>

#define SHOW(x) do { errno = 0; long r = (long)(x); printf("%s: %ld %d\n", #x, r, r < 0 ? errno : 0); } while (0)

int main(void) {
  struct stat st;
  struct timeval tv[2] = {{1000, 0}, {2000, 0}};
  SHOW(mkdirat(AT_FDCWD, "sub", 0755));
  SHOW(mknod("fifo", S_IFIFO | 0600, 0));
  stat("fifo", &st);
  printf("fifo %d\n", S_ISFIFO(st.st_mode) != 0);
  symlink("missing", "ln");
  SHOW(lutimes("ln", tv));
  lstat("ln", &st);
  printf("ln %ld %ld\n", (long)st.st_atime, (long)st.st_mtime);
  SHOW(futimesat(AT_FDCWD, "fifo", tv));
  stat("fifo", &st);
  printf("fifo %ld %ld\n", (long)st.st_atime, (long)st.st_mtime);
  char a[8] = "", b[8] = "payload";
  struct iovec here = {a, 8}, there = {b, 8};
  SHOW(process_vm_readv(getpid(), &here, 1, &there, 1, 0));
  printf("read %s\n", a);
  SHOW(unshare(0));
  SHOW(setns(-1, 0));
  /* whether these are refused for the path or for the permission depends on who runs the test */
  printf("mount %d\n", mount("none", "/nonexistent", "tmpfs", MS_NOSUID | MS_NODEV, 0));
  printf("umount2 %d\n", umount2("/nonexistent", MNT_DETACH));
  struct ifreq req = {0};
  snprintf(req.ifr_name, IFNAMSIZ, "lo");
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  SHOW(ioctl(fd, SIOCGIFFLAGS, &req));
  printf("lo loopback %d, ifreq %zu bytes\n", (req.ifr_flags & IFF_LOOPBACK) != 0, sizeof req);
  printf("calls %d %d %d %d\n", SYS_renameat2, SYS_seccomp, SYS_sendmmsg, SYS_execveat);
  printf("flags %x %x %x\n", CLONE_NEWUSER | CLONE_NEWNS | CLONE_NEWNET, MS_REC | MS_PRIVATE, CLONE_IO);
  return 0;
}
