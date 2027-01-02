/* Each acl_get_file() or acl_set_file() that fails because of its path, e.g.
   with ENOTDIR or ELOOP, leaks an fhandler.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/acl.h>
#include <acl/libacl.h>
#include <cygwin/acl.h>
#include <windows.h>
#include <psapi.h>

static long long mem (void)
{
  PROCESS_MEMORY_COUNTERS pmc;
  K32GetProcessMemoryInfo (GetCurrentProcess (), &pmc, sizeof pmc);
  return pmc.PagefileUsage;
}
#define COUNT 20000
static double ms (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("file", O_CREAT | O_RDWR, 0644));
  acl_t a = acl_from_text ("u::rwx,g::r-x,o::r-x");
  for (int test = 0; test < 4; ++test)
    {
      static const char *name[] = { "stat", "acl", "acl_get_file", "acl_set_file" };
      struct stat st;
      int err = 0;
      long long before = 0;
      for (int i = -100; i < COUNT; ++i)
	{
	  if (!i)
	    before = mem ();
	  errno = 0;
	  switch (test)
	    {
	    case 0: stat ("file/x", &st); break;
	    case 1: acl ("file/x", GETACLCNT, 0, NULL); break;
	    case 2: acl_get_file ("file/x", ACL_TYPE_ACCESS); break;
	    case 3: acl_set_file ("file/x", ACL_TYPE_ACCESS, a); break;
	    }
	  err = errno;
	}
      long long leak = (mem () - before) / COUNT;
      printf ("%s: %s() of a path in a file (%s) leaks %lld bytes per call, expected 0\n", leak >= 16 ? "BUG" : "ok", name[test], strerror (err), leak);
    }
  double t = ms ();
  for (int i = 0; i < 5; ++i) { if (!fork ()) _exit (0); wait (NULL); }
  printf ("fork afterwards: %.0f ms\n", (ms () - t) / 5);
  return 0;
}
