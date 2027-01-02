/* A program opens a terminal that exists for a moment, writes to it and closes it, while another one is in read() of the master */
#include "pt.h"
int main (void)
{
  int rounds = 0, lost = 0;
  char c, name[100];
  start ();
  raw (1, 0, 0);
  strcpy (name, ptsname (m));
  close (s);
  volatile int *turn = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t p = fork ();
  if (p == 0)
    for (;;)
      {
	while (*turn != 0);
	s = open (name, O_RDWR | O_NOCTTY);
	*turn = 1;
	for (volatile int i = random () % 20000; i > 0; i--);
	write (s, "x", 1);
	close (s);
	while (*turn != 2);
	*turn = 0;
      }
  for (double end = now () + 10000; now () < end; rounds++)
    {
      while (*turn != 1);
      if (read (m, &c, 1) != 1)
	lost += read (m, &c, 1) == 1;
      *turn = 2;
    }
  result (lost > rounds / 1000, "read() said EIO (the end) %d times in %d rounds although there was still output (expected: almost never, Linux: 0.02 %%)", lost, rounds);
  kill (p, SIGKILL);
}
