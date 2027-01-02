/* sysconf (_SC_LEVEL3_CACHE_SIZE) on AMD CPUs with several L3 caches. The
   function is a copy of get_cpu_cache_amd() in sysconf.cc; run this on Linux,
   on a CPU with more than one CCX, or on Windows. */
#include <stdio.h>
#include <unistd.h>
#include <cpuid.h>
#include <string.h>

static long
cygwin_l3_size (void)
{
  unsigned eax, ebx, ecx, edx;
  __cpuid (0x80000006, eax, ebx, ecx, edx);
  return (long) ((edx & 0xfffc0000) >> 18) * 512 * 1024;
}

int main (void)
{
  unsigned a, b, c, d, v[4] = { 0 };
  setvbuf (stdout, NULL, _IONBF, 0);
  __cpuid (0, a, v[0], v[2], v[1]);
  if (strcmp ((char *) v, "AuthenticAMD"))
    return puts ("not an AMD CPU"), 2;
  __cpuid_count (0x8000001d, 3, a, b, c, d);
  long one = (long) ((b >> 22) + 1) * (((b >> 12) & 0x3ff) + 1) * ((b & 0xfff) + 1) * (c + 1);
#ifdef __CYGWIN__
  long got = sysconf (_SC_LEVEL3_CACHE_SIZE);
#else
  long got = cygwin_l3_size ();
#endif
  printf ("%s: _SC_LEVEL3_CACHE_SIZE of Cygwin is %ld KB, but an L3 cache has %ld KB, and sysconf() here says %ld KB\n",
	  got == one ? "ok" : "BUG", got >> 10, one >> 10, sysconf (_SC_LEVEL3_CACHE_SIZE) >> 10);
  return 0;
}
