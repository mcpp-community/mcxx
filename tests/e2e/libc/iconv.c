// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <errno.h>
#include <iconv.h>
#include <stdio.h>
#include <string.h>

static void run(const char* to, const char* from, const char* in, unsigned long len, unsigned long room) {
  iconv_t cd = iconv_open(to, from);
  if (cd == (iconv_t)-1) { printf("open %s %s: %d\n", to, from, errno); return; }
  char out[64];
  char* ip = (char*)in;
  char* op = out;
  unsigned long il = len, ol = room;
  errno = 0;
  long r = (long)iconv(cd, &ip, &il, &op, &ol);
  printf("%s <- %s room %lu: %ld %d used %lu:", to, from, room, r, r < 0 ? errno : 0, len - il);
  for (char* p = out; p < op; p++) printf(" %02x", (unsigned char)*p);
  printf("\n");
  iconv_close(cd);
}

/* "A", e-acute, the euro sign and a character outside the BMP */
static const char text[] = "A\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";

int main(void) {
  static const char* names[] = {"UTF-8", "UTF-16", "UTF-16LE", "UTF-16BE", "UTF-32", "UTF-32LE", "UTF-32BE", "WCHAR_T"};
  for (int i = 0; i < 8; i++) run(names[i], "utf8", text, sizeof text - 1, 64);
  run("UTF-8", "UTF-16", "\xfe\xff\0A", 4, 64);
  run("UTF-8", "UTF-16", "\xff\xfe\x41\0", 4, 64);
  run("UTF-8", "UTF-16", "A\0B\0", 4, 64);
  run("UTF-8", "UTF-16BE", "\xd8\x3d\xde\0", 4, 64);
  run("UTF-8", "UTF-16LE", "\x3d\xd8", 2, 64);
  run("UTF-8", "UTF-16LE", "\0\xdc", 2, 64);
  run("UTF-16LE", "UTF-8", text, sizeof text - 1, 5);
  run("UTF-16LE", "UTF-8", "a\xc3", 2, 64);
  run("UTF-16LE", "UTF-8", "a\xed\xa0\x80", 4, 64);
  run("ASCII", "UTF-8", text, sizeof text - 1, 64);
  run("ASCII//IGNORE", "UTF-8", text, sizeof text - 1, 64);
  run("ISO-8859-1", "UTF-8", text, sizeof text - 1, 64);
  run("UTF-8", "ISO-8859-1", "\xe9z", 2, 64);
  run("ASCII", "ASCII", "a\x80", 2, 64);
  run("ISO-8859-1", "UTF-8", "ab\xe2\x82\xac", 5, 2);
  run("UTF-8", "no-such-set", "a", 1, 8);
  return 0;
}
