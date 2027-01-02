/* acl_from_text() doesn't check the number of entries, and writes behind its
   buffer of 32 KB, which has room for 2730 entries.  This corrupts the heap of
   the thread, and Windows ends the process at the next allocation there.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>
#include <sys/acl.h>
#include <acl/libacl.h>

static void *thread (void *arg)
{
  int n = (int) (long) arg;
  char *s = malloc (n * 20 + 100), *p = s;
  for (int i = 0; i < n; ++i)
    p += sprintf (p, "%su::rwx", i ? "," : "");
  acl_free (acl_to_text (acl_from_mode (0755), NULL));
  acl_t a = acl_from_text (s);
  printf ("  %d entries: %s\n", n, a ? "an ACL" : strerror (errno));
  a = acl_from_text ("u::rwx,g::r-x,o::r-x");
  acl_cmp (a, a);
  return NULL;
}

int main (void)
{
  static const int count[] = { 2730, 2800, 9000 };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 3; i++)
    {
      int st;
      pid_t pid = fork ();
      if (!pid)
	{
	  pthread_t t;
	  pthread_create (&t, NULL, thread, (void *) (long) count[i]);
	  pthread_join (t, NULL);
	  _exit (0);
	}
      waitpid (pid, &st, 0);
      printf ("%s: after acl_from_text() with %d entries, the process ended with status 0x%x, expected 0\n", st ? "BUG" : "ok", count[i], st);
    }
  return 0;
}
