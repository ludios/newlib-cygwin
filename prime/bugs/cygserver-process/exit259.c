/* A client of cygserver that ends with the Windows exit code 259. */
#include "server.h"
#include <sys/times.h>

static double
server_cpu (void)
{
  FILETIME c, e, k, u;
  HANDLE h = OpenProcess (PROCESS_QUERY_INFORMATION, FALSE,
			  cygwin_internal (CW_CYGWIN_PID_TO_WINPID, server));
  GetProcessTimes (h, &c, &e, &k, &u);
  CloseHandle (h);
  return (((ULONGLONG) k.dwHighDateTime << 32 | k.dwLowDateTime)
	  + ((ULONGLONG) u.dwHighDateTime << 32 | u.dwLowDateTime)) / 1e7;
}

int
main (void)
{
  static const int code[2] = { 258, 259 };
  for (int i = 0; i < 2; i++)
    {
      start_server ("-p", "1");
      if (!fork ())
	{
	  msgget (4711, IPC_CREAT | 0600);
	  cygwin_internal (CW_EXIT_PROCESS, code[i], 1);
	}
      wait (NULL);
      sleep (1);
      double before = server_cpu ();
      sleep (5);
      double used = server_cpu () - before;
      printf ("%s: a client exited with %d, then cygserver used %.1f s of CPU time in 5 s, expected 0.0\n",
	      used > 1 ? "BUG" : "ok", code[i], used);
      if (!fork ())
	{
	  int id = msgget (4711, IPC_CREAT | 0600);
	  printf ("%s: with -p 1, the next client %s\n", id == -1 ? "BUG" : "ok",
		  id == -1 ? "is refused, because the one that ended still counts" : "can use it");
	  _exit (0);
	}
      sleep (1);
      stop_server ();
    }
}
