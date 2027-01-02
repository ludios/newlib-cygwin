/* inet_network() checks the number of parts and the range of a part only if
   a dot follows the part, so not for the last part. */
#include <arpa/inet.h>
#include <stdio.h>

static unsigned char below[512];

/* Calls inet_network(), and copies what it left behind on the stack. */
static __attribute__ ((noinline)) in_addr_t
call (const char *s)
{
  in_addr_t ret = inet_network (s);
  unsigned char *p;
  __asm__ volatile ("mov %%rsp, %0" : "=r" (p));
  for (int i = 0; i < (int) sizeof below; i++)
    below[i] = ((volatile unsigned char *) p)[i - (int) sizeof below];
  return ret;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);

  static const char *const bad[] = { "256", "192.168.300", "1.2.3.400",
				     "10.65535", "4294967297", "4294967297.1" };
  for (int i = 0; i < 6; i++)
    {
      in_addr_t a = inet_network (bad[i]);
      printf ("%s: inet_network(\"%s\") returned 0x%08x, expected 0xffffffff\n",
	      a == INADDR_NONE ? "ok" : "BUG", bad[i], a);
    }

  /* Five parts get rejected, but is the fifth stored behind parts[3]? */
  in_addr_t a = call ("161.162.163.164.305419896");
  int stored = 0;
  for (int i = 0; i + 20 <= (int) sizeof below; i++)
    {
      unsigned *u = (unsigned *) (below + i);
      if (u[0] == 161 && u[1] == 162 && u[2] == 163 && u[3] == 164)
	{
	  printf ("stack: %u %u %u %u | 0x%x\n", u[0], u[1], u[2], u[3], u[4]);
	  stored = u[4] == 0x12345678;
	}
    }
  printf ("%s: with five parts, it returned 0x%08x and %s the fifth behind "
	  "the array of four\n", stored ? "BUG" : "ok", a,
	  stored ? "stored" : "did not store");
}
