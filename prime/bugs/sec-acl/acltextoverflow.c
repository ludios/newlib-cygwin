/* acl_from_text() writes its entries into a temporary buffer of 32 KB, without
   looking at its size. A text of less than 64 KB can have up to 9362 entries
   of 12 bytes each. Here, the buffer is followed by free memory of the heap. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>
#include <sys/acl.h>
#include <acl/libacl.h>

static char *text;
static int n;

static void *thread (void *arg)
{
  acl_t a = acl_from_mode (0644);
  acl_to_text (a, NULL);
  errno = 0;
  a = acl_from_text (text);
  int e = errno;
  if (!a)
    printf ("acl_from_text() failed with errno %d\n", e);
  else
    printf ("acl_from_text() returned %d entries\n", acl_entries (a));
  char *p = realpath ("/usr/bin/../bin/env", NULL);
  printf ("then realpath() returned %s\n", p ? p : "NULL");
  return NULL;
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  n = argc > 1 ? atoi (argv[1]) : 6000;
  char *p = text = malloc (7 * n + 1);
  for (int i = 0; i < n; ++i)
    p = stpcpy (p, i ? ",u::rwx" : "u::rwx");
  pid_t pid = fork ();
  if (!pid)
    {
      pthread_t t;
      pthread_create (&t, NULL, thread, NULL);
      pthread_join (t, NULL);
      _exit (0);
    }
  int st;
  waitpid (pid, &st, 0);
  if (!WIFEXITED (st) || WEXITSTATUS (st))
    printf ("BUG: after acl_from_text() with %d entries, the process ended with status 0x%x (expected: 0)\n", n, st);
  else
    printf ("ok: exit status 0\n");
  return 0;
}
