/* cygserver must not read or write the memory of other processes than the one
   that has sent the request. */
#include "server.h"
#include <aclapi.h>
#include <intrin.h>

struct m { long type; char text[32]; };
static volatile struct m secret = { 1, "nobody knows" };

int
main (void)
{
  int p[2];
  char c;
  start_server (NULL, NULL);
  pipe (p);
  pid_t victim = fork ();
  if (!victim)
    {
      /* Like the process of another user: nobody may open it. */
      ACL acl;
      InitializeAcl (&acl, sizeof acl, ACL_REVISION);
      strcpy ((char *) secret.text, "password 1234");
      SetSecurityInfo (GetCurrentProcess (), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION,
		       NULL, NULL, &acl, NULL);
      write (p[1], "x", 1);
      for (int i = 0; i < 100 && !strcmp ((char *) secret.text, "password 1234"); i++)
	usleep (100000);
      printf ("   the victim's variable is now: %s\n", secret.text);
      _exit (!!strcmp ((char *) secret.text, "password 1234"));
    }
  read (p[0], &c, 1);
  DWORD winpid = cygwin_internal (CW_CYGWIN_PID_TO_WINPID, victim), me = GetCurrentProcessId ();
  HANDLE h;
  OpenProcessToken (GetCurrentProcess (), TOKEN_ADJUST_PRIVILEGES, &h);
  AdjustTokenPrivileges (h, TRUE, NULL, 0, NULL, NULL);	/* Be a normal user */
  h = OpenProcess (PROCESS_VM_READ, FALSE, winpid);
  printf ("   OpenProcess() of the victim: %s, error %lu\n", h ? "succeeded" : "failed", h ? 0 : GetLastError ());
  int id = msgget (IPC_PRIVATE, 0600), status;
  struct m m = { 0 };
  /* GetCurrentProcessId() reads this field, and msgsnd() sends its result. */
  __writegsdword (0x40, winpid);
  int snd = msgsnd (id, (void *) &secret, sizeof secret.text, 0);
  __writegsdword (0x40, me);
  msgrcv (id, &m, sizeof m.text, 0, IPC_NOWAIT);
  printf ("%s: msgsnd() with the pid of another process returned %d and sent: \"%s\", expected: an error\n",
	  strcmp (m.text, "password 1234") ? "ok" : "BUG", snd, m.text);
  strcpy (m.text, "overwritten");
  msgsnd (id, &m, sizeof m.text, 0);
  __writegsdword (0x40, winpid);
  msgrcv (id, (void *) &secret, sizeof m.text, 0, IPC_NOWAIT);
  __writegsdword (0x40, me);
  waitpid (victim, &status, 0);
  printf ("%s: msgrcv() with the pid of another process %s\n", status ? "BUG" : "ok",
	  status ? "changed its memory" : "did not change its memory");
  msgctl (id, IPC_RMID, NULL);
  stop_server ();
}
