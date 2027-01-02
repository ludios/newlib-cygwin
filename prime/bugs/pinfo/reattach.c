// Children of a process that calls exec() are children of the new program, too.
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      for (int i = 0; i < 3; i++)
	if (!fork ()) { sleep (2); _exit (i + 1); }
      execl (argv[0], argv[0], "execed", NULL);
      perror ("execl");
    }
  int status;
  pid_t pid;
  while ((pid = wait (&status)) > 0)
    printf ("pid %d: status %x\n", pid, status);
  return 0;
}
