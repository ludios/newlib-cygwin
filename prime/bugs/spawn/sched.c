/* SCHED_RESET_ON_FORK must also work for system() and popen(). Runs on Linux, too (as root). */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sched.h>
#include <sys/wait.h>
#include <sys/resource.h>
#ifndef SCHED_RESET_ON_FORK
#define SCHED_RESET_ON_FORK 0x40000000
#endif
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1) return sched_getscheduler (0) & 0xff;
  struct sched_param sp = { 1 };
  if (sched_setscheduler (0, SCHED_FIFO | SCHED_RESET_ON_FORK, &sp))
    return printf ("sched_setscheduler: %s\n", strerror (errno)), 1;
  printf ("parent: policy 0x%x\n", sched_getscheduler (0));
  int st;
  pid_t p = fork (); if (!p) _exit (sched_getscheduler (0) & 0xff);
  waitpid (p, &st, 0); int f = WEXITSTATUS (st);
  char cmd[500]; snprintf (cmd, sizeof cmd, "%s x", argv[0]);
  int s = WEXITSTATUS (system (cmd));
  FILE *fp = popen (cmd, "r"); int o = WEXITSTATUS (pclose (fp));
  printf ("%s policy of the child after fork() %d, system() %d, popen() %d (expected SCHED_OTHER, %d)\n", f == SCHED_OTHER && s == SCHED_OTHER && o == SCHED_OTHER ? "ok " : "BUG", f, s, o, SCHED_OTHER);
  return 0;
}
