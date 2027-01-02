/* The pid of an ended process stays registered in the queue's file, so a later
   process with the same pid gets the signal, and is killed by it.
   Run it with "register", and then, when no process of this Cygwin is left,
   with "check". */
#include "common.h"
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!strcmp (argv[1], "register"))
    {
      struct sigevent ev = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
      mqd_t m = make ("/stalepid", 4, 64, 0);
      /* Get a pid that is not too low. */
      for (int i = 0; i < 40; i++)
	if (fork ())
	  {
	    wait (NULL);
	    return 0;
	  }
      int n = mq_notify (m, &ev);
      printf ("process %d: mq_notify() = %d, ends now\n", getpid (), n);
      return 0;
    }
  char b[100] = "";
  int fd = open ("/dev/mqueue/stalepid", O_RDONLY);
  read (fd, b, 80);
  int pid = atoi (strstr (b, "_PID:") + 5);
  printf ("registered: %d, this is process %d\n", pid, getpid ());
  for (int i = 0; i < 300; i++)
    {
      pid_t p = fork ();
      if (!p)
	{
	  if (getpid () == pid)
	    sleep (5);
	  _exit (0);
	}
      int st;
      if (p == pid)
	{
	  sleep (1);
	  mqd_t m = mq_open ("/stalepid", O_RDWR);
	  mq_send (m, "x", 1, 0);
	  waitpid (p, &st, 0);
	  printf ("%s: an unrelated process with pid %d ended with status %d, expected 0 (signal %d is SIGUSR1)\n",
		  st ? "BUG" : "ok", p, st, SIGUSR1);
	  mq_unlink ("/stalepid");
	  return 0;
	}
      waitpid (p, &st, 0);
    }
  printf ("did not get the pid\n");
}
