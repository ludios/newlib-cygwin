/* pread() and pwrite() on anything that isn't a file on a disk */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

static void
try (const char *name)
{
  char a[10], b[10];
  int fd = open (name, O_RDONLY);
  if (fd < 0)
    {
      printf ("   open (%s): %s\n", name, strerror (errno));
      return;
    }
  long m = read (fd, a, 10);
  errno = 0;
  long n = pread (fd, b, 10, 0);
  printf ("%s pread (%s): %ld, %s; expected %ld like read ()\n",
	  m == n ? "ok" : "BUG", name, n, strerror (errno), m);
  close (fd);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("/proc/self/stat");
  try ("/proc/meminfo");
  try ("/dev/zero");
  try ("/dev/null");
  try ("/dev/urandom");
  for (int i = 1; i < argc; i++)
    try (argv[i]);
  int fd = open ("/dev/null", O_WRONLY);
  errno = 0;
  long n = pwrite (fd, "abc", 3, 0);
  printf ("%s pwrite (/dev/null): %ld, %s; expected 3\n", n == 3 ? "ok" : "BUG",
	  n, strerror (errno));
  return 0;
}
