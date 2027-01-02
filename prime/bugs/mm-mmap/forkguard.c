/* A guard page in malloc()ed memory: after fork(), the child lacks the
   contents of the heap behind it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>

int
main ()
{
  size_t page = sysconf (_SC_PAGESIZE);
  char *stack, *text;
  int status;

  setvbuf (stdout, NULL, _IONBF, 0);
  if (posix_memalign ((void **) &stack, page, 2 * page))
    return 2;
  /* The usual guard page below a stack of a coroutine, for example. */
  if (mprotect (stack, page, PROT_NONE))
    return 2;
  text = malloc (page);
  strcpy (text, "parent's text");
  strcpy (stack + page, "stack");

  pid_t pid = fork ();
  if (pid == 0)
    {
      if (strcmp (text, "parent's text") || strcmp (stack + page, "stack"))
	{
	  printf ("BUG: the child's heap has \"%s\" and \"%s\", "
		  "expected \"parent's text\" and \"stack\"\n",
		  text, stack + page);
	  _exit (1);
	}
      puts ("ok: the child has the whole heap");
      _exit (0);
    }
  if (pid < 0)
    {
      perror ("BUG: fork() failed");
      return 1;
    }
  waitpid (pid, &status, 0);
  if (!WIFEXITED (status))
    printf ("BUG: the child ended with status 0x%x\n", status);
  return 0;
}
