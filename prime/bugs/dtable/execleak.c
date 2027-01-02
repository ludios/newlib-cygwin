/* Each exec() leaks the memory of all descriptors with O_CLOEXEC, and hands it to the new
   program.  Usage: execleak [COUNT [FILES]] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>

/* The committed size of Cygwin's own heap */
static size_t cygheap_size (void)
{
  MEMORY_BASIC_INFORMATION m;
  char *p = (char *) 0x800000000;
  size_t size = 0;
  while (VirtualQuery (p, &m, sizeof m) && m.AllocationBase == (void *) 0x800000000)
    {
      if (m.State == MEM_COMMIT) size += m.RegionSize;
      p += m.RegionSize;
    }
  return size;
}
int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int count = c > 1 ? atoi (v[1]) : 200, files = c > 2 ? atoi (v[2]) : 100, i = c > 3 ? atoi (v[3]) : 0;
  size_t before = c > 4 ? strtoul (v[4], NULL, 0) : 0;
  for (int f = 0; f < files; f++)
    open ("/dev/null", O_RDONLY | O_CLOEXEC);
  if (i == 10) before = cygheap_size ();
  if (i == count)
    {
      long grown = cygheap_size () - before;
      printf ("%s: after %d times exec () with %d descriptors with O_CLOEXEC, Cygwin's heap is %ld kB larger, expected about 0\n", grown > 1 << 20 ? "BUG" : "ok", count - 10, files, grown / 1024);
      return 0;
    }
  char a[4][30];
  sprintf (a[0], "%d", count); sprintf (a[1], "%d", files); sprintf (a[2], "%d", i + 1); sprintf (a[3], "%lu", before);
  execl (v[0], v[0], a[0], a[1], a[2], a[3], NULL);
  perror ("exec");
}
