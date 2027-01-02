/* syslog() after syslogd, which uses a stream socket, was restarted */
#include "log.h"
static int to_server[2], to_client[2];
static void logger (int ignore)
{
  char c;
  if (ignore)
    signal (SIGPIPE, SIG_IGN);
  syslog (LOG_INFO, "before");
  read (to_client[0], &c, 1);	/* wait until syslogd was restarted */
  for (int i = 1; i <= 5; i++)
    {
      syslog (LOG_INFO, "after %d", i);
      usleep (200000);
    }
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int ignore = 0; ignore < 2; ignore++)
    {
      pipe (to_client);
      int s = start_syslogd (SOCK_STREAM);
      pid_t pid = fork ();
      if (!pid)
	{
	  close (s);
	  logger (ignore);
	  _exit (0);
	}
      int c = accept (s, NULL, NULL);
      next_message (c);
      close (c);
      close (s);
      s = start_syslogd (SOCK_STREAM);
      write (to_client[1], "x", 1);
      int st;
      fcntl (s, F_SETFL, O_NONBLOCK);
      char *first = "(nothing)";
      for (int i = 0; i < 50; i++, usleep (100000))
	if ((c = accept (s, NULL, NULL)) >= 0)
	  {
	    fcntl (c, F_SETFL, 0);
	    first = next_message (c);
	    break;
	  }
      waitpid (pid, &st, 0);
      if (!ignore)
	printf ("%s: after a restart of syslogd, the program that called syslog() %s, expected status 0\n",
		st ? "BUG" : "ok", status_text (st));
      else
	printf ("with SIGPIPE ignored, it %s; the new syslogd first got: %s\n", status_text (st), first);
      close (s);
    }
}
