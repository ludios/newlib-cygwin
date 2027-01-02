/* mq_open ("/.") uses an object of another class as a queue. */
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *names[] = { "/.", "/.." };
  for (int i = 0; i < 2; i++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  mqd_t m = mq_open (names[i], O_CREAT | O_RDWR, 0600, NULL);
	  int e = errno;
	  printf ("%s: mq_open (\"%s\", O_CREAT): %d, %s, expected -1, EACCES\n",
		  m == (mqd_t) -1 && e == EACCES ? "ok" : "BUG", names[i], (int) m, strerror (e));
	  if (m != (mqd_t) -1)
	    {
	      struct mq_attr a;
	      int n = mq_getattr (m, &a); printf ("   mq_getattr %d %s\n", n, strerror (errno));
	      n = mq_send (m, "x", 1, 0); printf ("   mq_send %d %s\n", n, strerror (errno));
	      n = close (m); printf ("   close %d %s\n", n, strerror (errno));
	    }
	  for (int i = 0; i < 20; i++) open ("/dev/null", O_RDWR);
	  _exit (0);
	}
      int st = reap (pid, 5);
      if (st)
	printf ("BUG: the process ended with status %#x\n", st);
    }
}
