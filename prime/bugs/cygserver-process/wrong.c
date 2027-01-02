/* Kill clients of cygserver in the middle of msgsnd() and msgrcv().  Does it then
   go on with the memory of another process, which has just connected?
   Arguments: seconds, processes per cygserver, and an option for cygserver. */
#include "server.h"
#include <sys/mman.h>
#include <time.h>
#define N 8
#define SLOTS 128
#define SIZE 1000
struct m { long type; char text[SIZE]; };
static struct m slot[SLOTS];	/* Each process only uses its own one */
static struct shared { volatile int go, bad; } *sh;

static void
client (int i, int id)
{
  struct m *my = &slot[i % SLOTS];
  while (sh->go < i - 2)
    ;
  while (!sh->bad)
    {
      my->type = 1;
      memset (my->text, 'x', SIZE);
      msgsnd (id, my, SIZE, IPC_NOWAIT);
      if (msgrcv (id, my, SIZE, 0, IPC_NOWAIT) == SIZE)
	for (int k = 0; k < SIZE; k++)
	  if (my->text[k] != 'x')
	    {
	      printf ("BUG: bytes %d to %d of a message come from another process than its sender\n",
		      k, SIZE - 1);
	      sh->bad = 1;
	      break;
	    }
      for (int j = 0; j < SLOTS; j++)
	for (int k = 0; j != i % SLOTS && k < SIZE; k++)
	  if (slot[j].text[k])
	    {
	      int l = k;
	      while (l < SIZE && slot[j].text[l])
		l++;
	      printf ("BUG: cygserver wrote bytes %d to %d of the message for process no. %d into process no. %d\n",
		      k, l - 1, i - (i % SLOTS - j + SLOTS) % SLOTS, i);
	      sh->bad = 1;
	      return;
	    }
    }
}

/* Kill ROUNDS processes while others start, with a new cygserver. */
static int
test (int rounds, const char *option)
{
  int status = -1, i, p[2];
  char c;
  pid_t pid[rounds];
  start_server (option, NULL);
  int id = msgget (4711, IPC_CREAT | 0600);
  pipe (p);
  sh->go = 0;
  for (i = 0; i < rounds && !sh->bad; i++)
    {
      if (!(pid[i] = fork ()))
	{
	  write (p[1], "x", 1);
	  client (i, id);
	  _exit (0);
	}
      read (p[0], &c, 1);
      if (i >= N)
	{
	  int n = i - N;
	  HANDLE h = OpenProcess (PROCESS_TERMINATE, FALSE,
				  cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid[n]));
	  TerminateProcess (h, 9);
	  sh->go = i;		/* Let the next one start */
	  CloseHandle (h);
	  waitpid (pid[n], NULL, 0);
	}
    }
  for (int k = i > N ? i - N : 0; k < i; k++)
    kill (pid[k], SIGKILL), waitpid (pid[k], NULL, 0);
  stop_server ();
  close (p[0]), close (p[1]);
  return i - N;
}

int
main (int argc, char **argv)
{
  int seconds = argc > 1 ? atoi (argv[1]) : 50, rounds = argc > 2 ? atoi (argv[2]) : 60, killed = 0;
  sh = mmap (NULL, 65536, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  for (time_t end = time (NULL) + seconds; time (NULL) < end && !sh->bad; )
    killed += test (rounds, argc > 3 ? argv[3] : NULL);
  printf ("%s%d processes were killed in msgsnd() or msgrcv(), expected: no other process notices\n",
	  sh->bad ? "   " : "ok: ", killed);
}
