#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <dlfcn.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <pthread.h>

static void copy (const char *from, const char *to)
{
  char buf[65536]; ssize_t n;
  unlink (to);
  int in = open (from, O_RDONLY), out = open (to, O_WRONLY | O_CREAT | O_TRUNC, 0755);
  if (in < 0 || out < 0) { printf ("copy %s %s: %s\n", from, to, strerror (errno)); exit (2); }
  while ((n = read (in, buf, sizeof buf)) > 0) write (out, buf, n);
  close (in); close (out);
}
