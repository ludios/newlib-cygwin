/* The ids of DNS queries must be random, because they protect against forged answers. */
#include "dns.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  write_conf ("options timeout:3\n");		/* and the DNS server that Windows knows */
  unsigned char a[512], b[512]; int ids[5], zero = 0, same = 1;
  for (int i = 0; i < 5; i++)
    {
      int p[2]; pipe (p);
      if (!fork ())
	{
	  int r = i ? res_mkquery (QUERY, "www.example.com", 1, 1, NULL, 0, NULL, a, sizeof a)
		    : res_query ("www.example.com", 1, 1, a, sizeof a);
	  int id = r < 0 ? -1 : a[0] << 8 | a[1];
	  write (p[1], &id, sizeof id); _exit (0);
	}
      read (p[0], &ids[i], sizeof ids[i]); wait (NULL);
      zero += !ids[i];
    }
  printf ("%s: ids of the first query of 5 processes: %d %d %d %d %d; expected: 5 random numbers\n",
	  zero > 1 ? "BUG" : "ok", ids[0], ids[1], ids[2], ids[3], ids[4]);
  res_init ();
  int pid = getpid (), guess = (getppid () ^ pid << 8 ^ pid >> 8) & 0xffff;
  res_mkquery (QUERY, "www.example.com", 1, 1, NULL, 0, NULL, b, sizeof b);
  printf ("%s: after res_init(), the next id is %d; computed from the pid: %d; expected: a random number\n",
	  (b[0] << 8 | b[1]) == guess ? "BUG" : "ok", b[0] << 8 | b[1], guess);
  rm_conf ();
}
