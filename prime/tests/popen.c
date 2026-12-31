/* popen.c: popen(), also while another thread starts processes

   What popen() does with its descriptors is in descriptors.c.  */

#include "test.h"
#include <spawn.h>

/* Return whether a program that popen() has started gets, or sends, a line,
   and whether pclose() returns its status. */
static bool
popen_works (const char *type)
{
  char line[10] = "";
  FILE *program = popen (type[0] == 'r' ? "echo hello; exit 3"
			 : "read x && [ $x = hello ] && exit 3", type);
  CHECK (program);
  if (type[0] == 'r')
    {
      CHECK (fgets (line, sizeof line, program));
      CHECK (strcmp (line, "hello\n") == 0 && fgetc (program) == EOF);
    }
  else
    {
      CHECK (fputs ("hello\n", program) >= 0);
    }
  int status = pclose (program);
  return WIFEXITED (status) && WEXITSTATUS (status) == 3;
}

TEST (both_directions, 60, "popen() can read from a program and write to it")
{
  CHECK (popen_works ("r") && popen_works ("w"));
  CHECK (popen_works ("re") && popen_works ("we"));
}

static volatile bool done;

/* Open files until the main thread is done, and look at each for a while. */
static void *
open_files (void *unused UNUSED)
{
  struct stat st;
  while (!done)
    {
      int fd = open ("/dev/null", O_RDONLY);
      for (int i = 0; i < 20; i++)
	{
	  CHECK (fstat (fd, &st) == 0 && S_ISCHR (st.st_mode));
	  sleep_ms (1);
	}
      CHECK (close (fd) == 0);
    }
  return NULL;
}

/* popen() moves its pipe away from descriptor 0 while it starts the shell, and
   back.  Until then, nobody else can open a file. */
TEST (others_open, 10, "popen() leaves the files of other threads alone")
{
  CHECK (close (0) == 0);
  pthread_t thread = start_thread (open_files, NULL);
  double end = now () + 1000;
  while (now () < end)
    {
      CHECK (popen_works ("r") && popen_works ("w"));
    }
  done = true;
  CHECK (ends (thread, 5000));
}

/* Start processes until the main thread is done, with fork() and posix_spawn()
   in turn. */
static void *
start_processes (void *unused UNUSED)
{
  char *args[] = { "true", NULL };
  for (int i = 0; !done; i++)
    {
      pid_t pid = -1;
      if (i % 2)
	{
	  CHECK (posix_spawn (&pid, "/bin/true", NULL, NULL, args, environ)
		 == 0);
	}
      else if ((pid = fork ()) == 0)
	{
	  _exit (0);
	}
      CHECK (succeeds (pid));
    }
  return NULL;
}

/* fork() locks all streams, and popen() makes a new one.  On Cygwin, both also
   need the lock of the process.  With two threads that fork, one of them often
   waits for the streams while popen() waits for the process. */
FIX (others_fork, 10, "popen() works while other threads fork")
{
  pthread_t threads[2];
  for (int i = 0; i < 2; i++)
    {
      threads[i] = start_thread (start_processes, NULL);
    }
  double end = now () + 1000;
  while (now () < end)
    {
      CHECK (popen_works ("r") && popen_works ("w"));
    }
  done = true;
  for (int i = 0; i < 2; i++)
    {
      CHECK (ends (threads[i], 5000));
    }
}
