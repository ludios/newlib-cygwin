/* The same for ltp/alarm07.c: a fork() whose child inherits the alarm.

   CC_ARGS="-isystem /src/winsup/testsuite/libltp/include \
     -isystem /src/prime/tests \
     /build/x86_64-pc-cygwin/winsup/testsuite/libltp.a" \
     ./run ltp-getppid02/alarm07_too.c  */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

static pid_t
test_fork (void)
{
  pid_t pid = fork ();
  if (pid == 0)
    alarm (1);
  return pid;
}

#define fork test_fork
#define main test_main
#include "/src/winsup/testsuite/winsup.api/ltp/alarm07.c"
#undef main
#undef fork

int
main (void)
{
  int status;
  char *args[] = { "alarm07", NULL };

  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    exit (test_main (1, args));
  waitpid (pid, &status, 0);
  printf ("%s exit status of alarm07 if the child inherits the alarm: 0x%x "
	  "(expected: not 0)\n", status ? "ok" : "BUG", status);
  return 0;
}
