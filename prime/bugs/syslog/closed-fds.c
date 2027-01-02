/* A daemon that closes all descriptors after its first syslog() */
#include "log.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = fcntl (start_syslogd (SOCK_DGRAM), F_DUPFD_CLOEXEC, 200);
  syslog (LOG_INFO, "first");
  printf ("first: %s\n", next_message (s));
  for (int i = 3; i < 100; i++)
    close (i);
  syslog (LOG_INFO, "second");
  char *msg = next_message (s);
  printf ("%s: after closing all descriptors, syslogd got \"%s\", expected the message \"second\"\n",
	  strstr (msg, "second") ? "ok" : "BUG", msg);
  for (int i = 3; i < 100; i++)
    close (i);
  int fd[3];
  char name[20];
  off_t size = 0;
  for (int i = 0; i < 3; i++)
    {
      sprintf (name, "data%d", i);
      fd[i] = open (name, O_RDWR | O_CREAT | O_TRUNC, 0644);
    }
  syslog (LOG_INFO, "third");
  for (int i = 0; i < 3; i++)
    {
      struct stat st;
      char text[100] = "";
      sprintf (name, "data%d", i);
      stat (name, &st);
      size += st.st_size;
      if (st.st_size)
	{
	  int f = open (name, O_RDONLY);
	  read (f, text, 99);
	  printf ("%s contains \"%s\"\n", name, text);
	}
      unlink (name);
    }
  printf ("%s: syslog() wrote %d bytes into the program's own files, expected 0\n", size ? "BUG" : "ok", (int) size);
}
