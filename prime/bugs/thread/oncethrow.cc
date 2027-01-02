/* If the function of std::call_once(), which uses pthread_once(), throws an
   exception, the caller must get it, and the next call must run the function
   again. */
#include <cstdio>
#include <mutex>
#include <sys/wait.h>
#include <unistd.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fds[2], status = 0, n = 0;
  char got[2] = { 0, 0 };
  pipe (fds);
  pid_t pid = fork ();
  if (!pid)
    {
      static std::once_flag flag;
      alarm (5);
      for (int i = 0; i < 2; i++)
	try
	  {
	    std::call_once (flag, [i] { if (!i) throw 1; });
	    write (fds[1], "r", 1);	/* returned */
	  }
	catch (int)
	  {
	    write (fds[1], "c", 1);	/* caught */
	  }
      _exit (0);
    }
  close (fds[1]);
  while (n < 2 && read (fds[0], got + n, 1) == 1)
    n++;
  waitpid (pid, &status, 0);
  printf ("%s: the first std::call_once() %s, the second one %s, the process ended with status %#x; expected that the exception is caught, then a return, and 0\n",
	  got[0] == 'c' && got[1] == 'r' && !status ? "ok" : "BUG",
	  got[0] == 'c' ? "threw the exception" : "never came back",
	  got[1] == 'r' ? "returned" : "didn't return", status);
  return 0;
}
