/* A queue's name may have 255 bytes, but mq_open() overflows a buffer. */
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int len = 236; len <= 255; len++)
    {
      char name[300];
      memset (name, 'n', sizeof name);
      name[0] = '/';
      name[len] = 0;
      fflush (stdout);
      pid_t pid = fork ();
      if (!pid)
	{
	  mqd_t m = mq_open (name, O_CREAT | O_RDWR, 0600, NULL);
	  char b[8192];
	  if (m == (mqd_t) -1)
	    printf ("BUG: name of %d bytes: mq_open: %s, expected success\n", len, strerror (errno));
	  else
	    printf ("ok: name of %d bytes\n", len);
	  _exit (m == (mqd_t) -1);
	}
      int st = reap (pid, 10);
      if (st && st != 0x100)
	printf ("BUG: name of %d bytes: status of the process %#x\n", len, st);
      mq_unlink (name);
    }
}
