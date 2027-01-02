/* waitpid.c: waitpid()  */

#include "test.h"

/* Wait until somebody kills this process, but not forever: if a test fails, it
   doesn't end a child in another process group. */
static void
wait_long (void *arg UNUSED)
{
  sleep (20);
}

static void
exit_soon (void *status)
{
  sleep_ms (100);
  _exit (*(int *) status);
}

/* Start a child in a process group of its own. */
static pid_t
start_group (void (*run) (void *), void *arg)
{
  pid_t pid = start_child (run, arg);
  CHECK (setpgid (pid, pid) == 0);
  return pid;
}

/* Return whether waitpid() fails at once, as no child matches. */
static bool
no_child (pid_t pid)
{
  return waitpid (pid, NULL, WNOHANG) == -1 && errno == ECHILD
	 && waitpid (pid, NULL, 0) == -1 && errno == ECHILD;
}

FIX (process_group, 10, "waitpid() can wait for a process group")
{
  int status = 7;
  pid_t other = start_group (wait_long, NULL);
  pid_t pid = start_group (exit_soon, &status);
  CHECK (waitpid (-pid, &status, WNOHANG) == 0);
  CHECK (waitpid (-pid, &status, 0) == pid);
  CHECK (WIFEXITED (status) && WEXITSTATUS (status) == 7);
  /* Programs do this until there is no other one in the group. */
  CHECK (no_child (-pid));
  CHECK (kill (other, SIGKILL) == 0 && waitpid (-other, &status, 0) == other);
  CHECK (WIFSIGNALED (status) && WTERMSIG (status) == SIGKILL);
}

FIX (no_match, 10, "waitpid() fails at once if no child matches")
{
  pid_t other = start_group (wait_long, NULL);
  CHECK (no_child (0) && no_child (getpid ()) && no_child (-getpid ()));
  CHECK (waitpid (-1, NULL, WNOHANG) == 0);
  CHECK (waitpid (other, NULL, WNOHANG) == 0);
  CHECK (kill (other, SIGKILL) == 0);
}

/* Return NULL if waitpid() has found the child, or a pointer if there was no
   such child. */
static void *
wait_for (void *pid)
{
  pid_t result = waitpid (*(pid_t *) pid, NULL, 0);
  CHECK (result == *(pid_t *) pid || (result == -1 && errno == ECHILD));
  return result == -1 ? pid : NULL;
}

FIX (two_threads, 10, "waitpid() ends if another thread has got the child")
{
  int status = 0;
  void *results[2];
  start_child (wait_long, NULL);
  pid_t pid = start_child (exit_soon, &status);
  pthread_t threads[2] = { start_thread (wait_for, &pid),
			   start_thread (wait_for, &pid) };
  for (int i = 0; i < 2; i++)
    {
      CHECK (pthread_join (threads[i], &results[i]) == 0);
    }
  CHECK (!results[0] != !results[1]);
}
