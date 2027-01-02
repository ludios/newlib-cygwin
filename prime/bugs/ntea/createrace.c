/* XATTR_CREATE isn't atomic. */
#include "xa.h"
int main (void)
{
  start ();
  volatile int *go = mmap (0, 4096, PROT_READ|PROT_WRITE, MAP_SHARED|MAP_ANONYMOUS, -1, 0);
  int both = 0;
  for (int i = 0; i < 30; i++)
    {
      int st, ok = 0; removexattr ("f", "user.a"); *go = 0;
      for (int k = 0; k < 2; k++)
	if (!fork ()) { __sync_fetch_and_add (go, 1); while (*go < 2); _exit (setxattr ("f", "user.a", "x", 1, XATTR_CREATE) ? 1 : 0); }
      for (int k = 0; k < 2; k++) { wait (&st); ok += st == 0; }
      both += ok == 2;
    }
  printf ("%s: 2 processes call setxattr (XATTR_CREATE) at once: both succeed in %d of 30 tries, expected 0\n", both ? "BUG" : "ok", both);
}
