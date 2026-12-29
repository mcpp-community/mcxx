// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t seen;
static void on(int s) { seen = s; }

int main(void) {
  int fds[2];
  if (pipe(fds)) return 1;
  struct timespec none = {0, 0}, second = {1, 0};
  sigset_t empty, usr1;
  sigemptyset(&empty), sigemptyset(&usr1), sigaddset(&usr1, SIGUSR1);
  fd_set r;
  FD_ZERO(&r);
  FD_SET(fds[0], &r);
  printf("%d\n", pselect(fds[0] + 1, &r, 0, 0, &none, &empty));
  if (write(fds[1], "x", 1) != 1) return 1;
  FD_ZERO(&r);
  FD_SET(fds[0], &r);
  int k = pselect(fds[0] + 1, &r, 0, 0, &second, 0);
  printf("%d %d\n", k, FD_ISSET(fds[0], &r) != 0);
  // A blocked signal that is pending arrives during the call, which the mask lets in.
  signal(SIGUSR1, on);
  sigprocmask(SIG_BLOCK, &usr1, 0);
  raise(SIGUSR1);
  printf("%d\n", seen);
  k = pselect(0, 0, 0, 0, &second, &empty);
  printf("%d %d %d\n", k, errno == EINTR, seen == SIGUSR1);
}
