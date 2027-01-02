/* What "newgrp -l" makes of variables that a user has defined in Windows.
   CreateEnvironmentBlock() is replaced, because the real settings can't be
   changed here; the rest is the real newgrp.c. Build with CC_ARGS=-luserenv.
   Arguments:
   home             HOME is defined in Windows, too
   path             PATH has an element in quotes
   charset LOCALE   a value has a character that LOCALE lacks */
#include <w32api/windows.h>
#include <w32api/userenv.h>
static WCHAR *windows_env (void);
#define main newgrp_main
#define CreateEnvironmentBlock(block, token, inherit) (*(block) = windows_env (), TRUE)
#define DestroyEnvironmentBlock(block) ((void) (block))
#include "/src/winsup/utils/newgrp.c"
#undef main

static WCHAR *
windows_env (void)
{
  static WCHAR blk[5000];
  WCHAR *p = blk;
  const char *test = getenv ("TEST");
  if (!strcmp (test, "home"))
    p = wcpcpy (p, L"HOME=C:\\Users") + 1;
  p = wcpcpy (p, L"Path=C:\\Windows;\"C:\\Program Files\\Internet Explorer\"") + 1;
  if (!strcmp (test, "charset"))
    p = wcpcpy (p, L"USERPROFILE=C:\\Users\\\u0141ukasz") + 1;
  *p = 0;
  return blk;
}

int
main (int argc, const char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 2 && !strcmp (argv[1], "show"))
    return puts (getenv (argv[2]));
  if (argc > 1 && !strcmp (argv[1], "-l"))
    return newgrp_main (argc, argv);

  const char *test = argc > 1 ? argv[1] : "home";
  const char *want, *cmd;
  char got[2000] = "";
  setenv ("TEST", test, 1);
  if (!strcmp (test, "home"))
    {
      want = getpwuid (getuid ())->pw_dir;
      cmd = "/test/winenv -l Users /test/winenv show HOME 2>&1";
    }
  else if (!strcmp (test, "path"))
    {
      want = "/usr/bin:/cygdrive/c/Windows:/cygdrive/c/Program Files/Internet Explorer";
      cmd = "/test/winenv -l Users /test/winenv show PATH 2>&1";
    }
  else
    {
      want = "started";
      setenv ("LC_ALL", argv[2], 1);
      cmd = "/test/winenv -l Users /bin/echo started 2>&1";
    }
  FILE *p = popen (cmd, "r");
  fread (got, 1, sizeof got - 1, p);
  int status = pclose (p);
  got[strcspn (got, "\n")] = 0;
  printf ("%s: %s: got \"%s\" with status %d, expected \"%s\"\n",
	  strcmp (got, want) ? "BUG" : "ok", test, got, WEXITSTATUS (status), want);
  return 0;
}
