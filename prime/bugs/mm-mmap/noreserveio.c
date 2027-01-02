/* System calls and stdio with memory from MAP_NORESERVE that wasn't used yet. */
#include "common.h"
#include <sys/socket.h>

static char *
fresh ()
{
  return map (NULL, 16 * page, RW, NORES, -1, 0);
}

static void
check (const char *what, long result, long expected)
{
  printf ("%s: %s = %ld (%s), expected %ld\n",
	  result == expected ? "ok" : "BUG", what, result,
	  result == -1 ? strerror (errno) : "", expected);
}

static __attribute__ ((noinline)) void
stdio (void)
{
  volatile char local[200];
  memset ((char *) local, 1, sizeof local);
  FILE *fp = fdopen (temp_file (1000), "r");
  rewind (fp);
  char *p = fresh ();
  if (fread (p, 1, 100, fp) != 100 || local[7] != 1)
    _exit (1);
}

int
main ()
{
  int p[2], s[2];
  setup ();
  signal (SIGSEGV, SIG_DFL);
  pipe (p);
  write (p[1], "hello", 5);
  check ("read() from a pipe", read (p[0], fresh (), 5), 5);
  check ("write() to a pipe", write (p[1], fresh (), 5), 5);
  socketpair (AF_UNIX, SOCK_STREAM, 0, s);
  write (s[1], "hello", 5);
  check ("recv()", recv (s[0], fresh (), 5, 0), 5);
  check ("stat()", stat (".", (struct stat *) fresh ()), 0);
  int status = in_child (stdio);
  printf ("%s: fread() ended the process with wait status 0x%x, expected 0\n",
	  status ? "BUG" : "ok", status);
}
