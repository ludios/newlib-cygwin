/* connect() on a datagram socket never frees the name of the last peer.  It is in the Cygwin heap, which starts at
   0x800000000, and which fork() and exec() copy to each child. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "u.h"
static long heap (void)
{
  long size = 0; MEMORY_BASIC_INFORMATION m;
  for (char *p = (char *) 0x800000000; VirtualQuery (p, &m, sizeof m) && m.AllocationBase == (void *) 0x800000000; p += m.RegionSize) if (m.State == MEM_COMMIT) size += m.RegionSize;
  return size;
}
int main (void)
{
  START ();
  enum { N = 100000 };
  char name[101]; memset (name, 'n', 100); name[100] = 0; unlink (name);
  int s = socket (AF_UNIX, SOCK_DGRAM, 0); bind_to (s, name); int c = socket (AF_UNIX, SOCK_DGRAM, 0);
  connect_to (c, name); long before = heap ();
  for (int i = 0; i < N; i++) if (connect_to (c, name)) { perror ("connect"); break; }
  long after = heap ();
  printf ("%s: %d connect() calls: the Cygwin heap has grown from %ld to %ld KB, expected no growth\n", after - before > 1000000 ? "BUG" : "ok", N, before / 1024, after / 1024);
  double t = now (); for (int i = 0; i < 5; i++) { pid_t p = fork (); if (!p) _exit (0); waitpid (p, 0, 0); } printf ("fork takes %.0f ms now\n", (now () - t) / 5);
  unlink (name);
}
