/* Helpers for the tests of login() etc.  They replace /var/run/utmp and
   /var/log/wtmp, so run them only in a Cygwin of your own, or on Linux with
   unshare -rm and tmpfs on /run and /var/log.  */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utmp.h>

#define UTMP "/var/run/utmp"
#define WTMP "/var/log/wtmp"

static void
fresh (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink (UTMP);
  unlink (WTMP);
  close (open (UTMP, O_RDWR | O_CREAT, 0666));
  close (open (WTMP, O_RDWR | O_CREAT, 0666));
}

static void
fill (struct utmp *u, const char *line, const char *id, const char *user)
{
  memset (u, 0, sizeof *u);
  u->ut_type = USER_PROCESS;
  u->ut_pid = getpid ();
  strncpy (u->ut_line, line, sizeof u->ut_line);
  strncpy (u->ut_id, id, sizeof u->ut_id);
  strncpy (u->ut_user, user, sizeof u->ut_user);
  u->ut_time = time (NULL);
}

/* Append a record without the functions under test.  */
static void
append (const char *line, const char *id, const char *user)
{
  struct utmp u;
  int fd = open (UTMP, O_WRONLY | O_APPEND);
  fill (&u, line, id, user);
  write (fd, &u, sizeof u);
  close (fd);
}

/* The records of a file, as "LINE:USER:TYPE ...".  */
static char *
records (const char *file)
{
  static char buf[4][1000];
  static int next;
  char *b = buf[next++ % 4], *p = b;
  struct utmp u;
  int fd = open (file, O_RDONLY);
  *p = 0;
  while (read (fd, &u, sizeof u) == sizeof u)
    p += sprintf (p, "%s%.16s:%.16s:%d", p == b ? "" : " ", u.ut_line,
		  u.ut_user, u.ut_type);
  close (fd);
  return b;
}

static void
result (int bad, const char *what, const char *got, const char *want)
{
  printf ("%s %s: \"%s\"; expected \"%s\"\n", bad ? "BUG" : "ok", what, got,
	  want);
}
