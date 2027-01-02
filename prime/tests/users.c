/* users.c: Do getpwnam(), getgrgid() etc. find the right users and groups, and
   does getusershell() find the right shells?

   On Cygwin, they ask /etc/passwd and /etc/group first, if these exist, then
   Windows, or cygserver, which asks Windows.  What needs such files, or
   cygserver, runs in a Cygwin of its own, see run_inside(). */

#include "test.h"
#include <alloca.h>
#include <grp.h>
#include <pwd.h>
#ifdef __CYGWIN__
#include <sys/msg.h>
#endif

/* Fill the stack with something that looks like the begin of a SID. */
static void __attribute__ ((noinline))
fill_stack (void)
{
  enum { SIZE = 60000 };
  volatile char *stack = alloca (SIZE);
  for (int i = 0; i < SIZE; i++)
    {
      stack[i] = 1;
    }
}

static bool
user_exists (const char *name)
{
  fill_stack ();
  return getpwnam (name);
}

static bool
group_exists (const char *name)
{
  fill_stack ();
  return getgrnam (name);
}

/* Cygwin calls the user DOMAIN+User(5) if it doesn't know their name, and
   has some special groups, some of which only exist for some users. */
FIX (made_up_names, 30, "There are no users and groups of unknown domains")
{
  char host[256], name[300];
  CHECK (gethostname (host, sizeof host) == 0);
  for (size_t i = 0; i <= strlen (host); i++)
    {
      snprintf (name, sizeof name, "%.*s+User(5)", (int) i, host);
      CHECK (!user_exists (name));
    }
  CHECK (!user_exists ("WORKGROUP+User(5)"));
  getpwnam ("CurrentSession");
  CHECK (!group_exists ("AzureAD+Group"));
  CHECK (!group_exists ("IIS APPPOOL+Group"));
}

FIX (special_ids, 30, "Ids that only some users have don't crash others")
{
  for (int id = 0xffe; id <= 0x1004; id++)
    {
      struct passwd *user = getpwuid (id);
      struct group *group = getgrgid (id);
      CHECK (!user || *user->pw_name);
      CHECK (!group || *group->gr_name);
    }
}

#ifdef __CYGWIN__

/* The exit status of a program that run_inside() has started, if all went well.
   It isn't 0, because that is what cmd.exe returns if a signal ended it. */
enum { PASSED = 3 };

/* Define what such a program does. */
#define INSIDE(name) \
  static void inside_##name (void); \
  static void __attribute__ ((constructor)) try_##name (void) \
  { \
    const char *inside = getenv ("INSIDE"); \
    if (inside && strcmp (inside, #name) == 0) \
      { \
	inside_##name (); \
	_exit (PASSED); \
      } \
  } \
  static void inside_##name (void)

/* Make a Cygwin of its own in the current directory, which is its root. */
static void
make_cygwin (void)
{
  CHECK (system ("mkdir bin etc && cp /bin/cygwin1.dll bin"
		 " && cp /proc/$PPID/exe bin/users.exe") == 0);
}

/* Start a program there.  cmd.exe does it, because two programs with different
   DLLs don't work together as parent and child, nor in the same console. */
static pid_t
start_inside (const char *command)
{
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (dup2 (open ("/dev/null", O_RDONLY), 0) == 0);
      execl (getenv ("COMSPEC"), "cmd.exe", "/c", command, NULL);
      _exit (FAILED);
    }
  return pid;
}

/* Call inside_NAME() there, and return its exit status. */
static int
status_inside (const char *name)
{
  int status;
  CHECK (setenv ("INSIDE", name, 1) == 0);
  pid_t pid = start_inside ("bin\\users.exe");
  CHECK (waitpid (pid, &status, 0) == pid);
  CHECK (WIFEXITED (status));
  return WEXITSTATUS (status);
}

static void
run_inside (const char *name)
{
  int status = status_inside (name);
  if (status == SKIPPED)
    {
      _exit (SKIPPED);
    }
  CHECK (status == PASSED);
}

static void
write_file (const char *path, const char *text)
{
  FILE *file = fopen (path, "w");
  CHECK (file && fputs (text, file) >= 0 && fclose (file) == 0);
}

/* Return the SID of this user, as text. */
static const char *
own_sid (void)
{
  struct passwd *user = getpwuid (getuid ());
  CHECK (user);
  const char *sid = strstr (user->pw_gecos, "S-1-");
  CHECK (sid);
  return sid;
}

INSIDE (comments)
{
  struct passwd *user = getpwuid (getuid ());
  CHECK (user && user->pw_name[0] != '#');
  CHECK (!getpwuid (5001));
  CHECK (!getpwnam ("#old"));
  CHECK (!getpwnam ("  #older"));
  CHECK (!getgrgid (7001));
  CHECK (!getgrnam ("#old"));
  CHECK (getpwnam ("one") && getpwuid (5003));
  CHECK (getgrnam ("one") && getgrgid (7002));
  CHECK (!getpwnam ("one:*"));

  setpwent ();
  CHECK ((user = getpwent ()) && strcmp (user->pw_name, "one") == 0);
  CHECK ((user = getpwent ()) && strcmp (user->pw_name, "two") == 0);
  CHECK (!getpwent ());
  struct group *group;
  setgrent ();
  CHECK ((group = getgrent ()) && strcmp (group->gr_name, "one") == 0);
  CHECK ((group = getgrent ()) && strcmp (group->gr_name, "two") == 0);
  CHECK (!getgrent ());
}

FIX (comments, 30, "/etc/passwd and group can have comments and empty lines")
{
  char passwd[1000];
  snprintf (passwd, sizeof passwd,
	    "#old:*:5001:545:U-HOST\\old,%s:/home/old:/bin/sh\n"
	    "  #older:*:5002:545::/home/older:/bin/sh\n"
	    "one:*:5003:545::/home/one:/bin/sh\n"
	    "\n"
	    "# Another one\n"
	    "two:*:5004:545::/home/two:/bin/sh\n", own_sid ());
  make_cygwin ();
  write_file ("etc/passwd", passwd);
  write_file ("etc/group", "#old:S-1-5-32-546:7001:\n"
			   "one::7002:\n"
			   "\n"
			   "# Another one\n"
			   "two::7003:\n");
  write_file ("etc/nsswitch.conf", "db_enum: files\n");
  run_inside ("comments");
}

INSIDE (no_sid)
{
  /* S-1-5-32-546 */
  struct
  {
    BYTE revision, count, authority[6];
    DWORD rids[2];
  } guests = { 1, 2, { 0, 0, 0, 0, 0, 5 }, { 32, 546 } };

  CHECK (getgrnam ("guests"));
  CHECK (cygwin_internal (CW_GET_GID_FROM_SID, &guests) == 7000);
  /* Cygwin reads the file again if its time is another one. */
  sleep_ms (1100);
  write_file ("/etc/group", "posix::5000:\nguests:S-1-5-32-546:7000:\n");
  CHECK (getgrnam ("posix"));
  CHECK (cygwin_internal (CW_GET_GID_FROM_SID, &guests) == 7000);

  CHECK (close (creat ("/file", 0600)) == 0);
  CHECK (chown ("/file", -1, 5000) == -1 && errno == EINVAL);
}

FIX (no_sid, 30, "A new group without a SID doesn't get that of another one")
{
  make_cygwin ();
  write_file ("etc/group", "guests:S-1-5-32-546:7000:\n");
  run_inside ("no_sid");
}

INSIDE (no_home)
{
  char home[300];
  struct passwd *user = getpwuid (getuid ());
  CHECK (user && strlen (user->pw_dir) > 7);
  CHECK (strcmp (strrchr (user->pw_dir, '/'), "/cygwin") == 0);
  CHECK (strncmp (user->pw_dir, "//", 2) != 0);
  /* Guest, whatever the name is, unless this machine is in a domain */
  if (!(user = getpwuid (0x30000 + 501)))
    {
      SKIP ("There is no user Guest");
    }
  snprintf (home, sizeof home, "/home/%s", user->pw_name);
  CHECK (strcmp (user->pw_dir, home) == 0);
}

FIX (no_home, 30, "\"db_home: /%H/cygwin\" is ignored for users without a home")
{
  make_cygwin ();
  write_file ("etc/nsswitch.conf", "db_home: /%H/cygwin\n");
  run_inside ("no_home");
}

/* A process only asks cygserver for users if cygserver was there when the
   first of its parents started. */
INSIDE (cygserver_runs)
{
  int queue = msgget (IPC_PRIVATE, 0600);
  CHECK (queue >= 0 || errno == ENOSYS);
  if (queue < 0)
    {
      _exit (SKIPPED);
    }
  CHECK (msgctl (queue, IPC_RMID, NULL) == 0);
}

INSIDE (long_names)
{
  enum { MAX = 5000 };
  char name[MAX + 1];
  CHECK (getpwuid (getuid ()) && getgrgid (getgid ()));
  for (int length = 200; length <= MAX; length += length < 300 ? 1 : 500)
    {
      memset (name, 'a', length);
      name[length] = 0;
      CHECK (!getpwnam (name));
      CHECK (!getgrnam (name));
    }
}

FIX (long_names, 60, "cygserver isn't asked for names that are too long")
{
  make_cygwin ();
  CHECK (system ("cp /usr/sbin/cygserver.exe bin") == 0);
  start_inside ("bin\\cygserver.exe -E -Y");
  double end = now () + 20000;
  int status;
  while ((status = status_inside ("cygserver_runs")) == SKIPPED)
    {
      if (now () > end)
	{
	  SKIP ("cygserver doesn't start");
	}
      sleep_ms (100);
    }
  CHECK (status == PASSED);
  run_inside ("long_names");
}

INSIDE (shells)
{
  static const char *const shells[] = { "/bin/sh", "/bin/a", "/bin/b",
					"/bin/c" };
  for (int i = 0; i < 2; i++)
    {
      for (size_t j = 0; j < sizeof shells / sizeof *shells; j++)
	{
	  const char *shell = getusershell ();
	  CHECK (shell && strcmp (shell, shells[j]) == 0);
	}
      CHECK (!getusershell ());
      CHECK (!getusershell ());
      setusershell ();
    }
  endusershell ();
}

FIX (shells, 30, "getusershell() ignores comments in /etc/shells")
{
  make_cygwin ();
  write_file ("etc/shells", "# Shells that users may have:\n"
			    "/bin/sh\n"
			    "# /bin/zsh\n"
			    "\n"
			    "  /bin/a  # and a comment\n"
			    "/bin/b#another\n"
			    "nothing\n"
			    "/bin/c");
  run_inside ("shells");
}
#endif
