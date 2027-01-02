/* Protections of MAP_NORESERVE memory. */
#include "common.h"

static void
none (void)
{
  char *p = map (NULL, 4 * page, PROT_NONE, NORES, -1, 0);
  int sig = try_read (p);
  printf ("%s: read of PROT_NONE memory gets signal %d, expected %d\n",
	  sig == SIGSEGV ? "ok" : "BUG", sig, SIGSEGV);
}

static void
recycled (void)
{
  char *p = map (NULL, 4 * page, PROT_NONE, NORES, -1, 0);
  munmap (p + 2 * page, 2 * page);
  p = map (NULL, 2 * page, RW, NORES, -1, 0);
  int sig = try_write (p);
  printf ("%s: write to new PROT_READ|PROT_WRITE memory gets signal %d, "
	  "expected none\n", sig ? "BUG" : "ok", sig);
}

int
main ()
{
  setup ();
  if (in_child (none) == -1)
    puts ("BUG: a read of PROT_NONE memory hangs, expected SIGSEGV");
  if (in_child (recycled) == -1)
    puts ("BUG: a write to new PROT_READ|PROT_WRITE memory hangs, "
	  "expected success");

  char *p = map (NULL, 4 * page, RW, NORES, -1, 0);
  p[0] = 1;
  mprotect (p, page, PROT_READ);
  int sig = try_write (p);
  printf ("%s: write after mprotect(PROT_READ) gets signal %d, expected %d\n",
	  sig == SIGSEGV ? "ok" : "BUG", sig, SIGSEGV);
  munmap (p + 2 * page, 2 * page);
  sig = try_write (p + 2 * page);
  printf ("%s: write after munmap() gets signal %d, expected %d\n",
	  sig == SIGSEGV ? "ok" : "BUG", sig, SIGSEGV);
}
