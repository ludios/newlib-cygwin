/* waitpid.c: waitpid(), and what SIGCHLD tells about a child  */

#include "test.h"
#include <sys/resource.h>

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

#ifdef __CYGWIN__
static void
dump_core (void *arg UNUSED)
{
  /* Only a small core dump, which is a text file */
  struct rlimit limit = { 1 << 20, 1 << 20 };
  CHECK (setrlimit (RLIMIT_CORE, &limit) == 0);
  abort ();
}
#endif

/* Wait for a SIGCHLD about this child. */
static siginfo_t
wait_for_sigchld (pid_t pid)
{
  siginfo_t info;
  sigset_t set;
  sigemptyset (&set);
  sigaddset (&set, SIGCHLD);
  CHECK (sigwaitinfo (&set, &info) == SIGCHLD && info.si_pid == pid);
  return info;
}

FIX (sigchld, 20, "SIGCHLD tells the exit status or signal of a child")
{
  int status = 3;
  sigset_t set;
  siginfo_t info;
  sigemptyset (&set);
  sigaddset (&set, SIGCHLD);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);

  pid_t pid = start_child (exit_soon, &status);
  info = wait_for_sigchld (pid);
  CHECK (info.si_code == CLD_EXITED && info.si_status == 3);
  CHECK (waitpid (pid, NULL, 0) == pid);

  pid = start_child (wait_long, NULL);
  CHECK (kill (pid, SIGSTOP) == 0);
  info = wait_for_sigchld (pid);
  CHECK (info.si_code == CLD_STOPPED && info.si_status == SIGSTOP);
  CHECK (kill (pid, SIGKILL) == 0);
  info = wait_for_sigchld (pid);
  CHECK (info.si_code == CLD_KILLED && info.si_status == SIGKILL);
  CHECK (waitpid (pid, NULL, 0) == pid);

#ifdef __CYGWIN__
  /* On Linux, this takes seconds if a program saves the core dump. */
  pid = start_child (dump_core, NULL);
  info = wait_for_sigchld (pid);
  CHECK (info.si_code == CLD_DUMPED && info.si_status == SIGABRT);
#endif
}
