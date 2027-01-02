/* libc.c: tests of functions of the C library that have no file of their own

   test.h describes how to run them. */

#include "test.h"
#include <ctype.h>
#include <langinfo.h>
#include <locale.h>
#include <sys/mman.h>
#include <wchar.h>

FIX (mrand48, 5, "mrand48() and jrand48() also return negative numbers")
{
  unsigned short seed[3] = { 0, 0, 0x8000 };
  CHECK (jrand48 (seed) == -2147483648);
  CHECK (seed[0] == 0xb && seed[1] == 0 && seed[2] == 0x8000);
  srand48 (0);
  CHECK (mrand48 () == 733700828 && mrand48 () == -1074162815);
  int negative = 0;
  for (int i = 0; i < 1000; i++)
    {
      long number = mrand48 ();
      CHECK (number >= INT_MIN && number <= INT_MAX);
      negative += number < 0;
    }
  CHECK (negative > 400 && negative < 600);
}

FIX (wcsnlen, 5, "wcsnlen() only reads the given number of characters")
{
  long page = sysconf (_SC_PAGESIZE);
  char *memory = mmap (NULL, 2 * page, PROT_READ | PROT_WRITE,
		       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK (memory != MAP_FAILED);
  CHECK (mprotect (memory + page, page, PROT_NONE) == 0);
  wchar_t *end = (wchar_t *) (memory + page);
  wmemset (end - 4, L'x', 4);
  CHECK (wcsnlen (end - 4, 4) == 4);
  CHECK (wcsnlen (end, 0) == 0);
  end[-2] = 0;
  CHECK (wcsnlen (end - 4, 4) == 2);
  CHECK (wcsnlen (end - 4, 1) == 1);
}

FIX (l64a, 5, "l64a() ends its result with a NUL, also after six characters")
{
  char *string = l64a (0x7fffffff);
  CHECK (strcmp (string, "zzzzz/") == 0);
  string[6] = '\n';
  CHECK (strcmp (l64a (0x40000000), "...../") == 0);
  CHECK (strcmp (l64a (0), "") == 0);
  CHECK (strcmp (l64a (65), "//") == 0);
  CHECK (a64l ("//") == 65);
}

static void
use_collation (void)
{
  if (!setlocale (LC_ALL, "en_US.UTF-8"))
    {
      SKIP ("the locale en_US.UTF-8 doesn't exist");
    }
}

/* That's how a program sees that strcoll() has failed. */
FIX (collate_errno, 5, "strcoll() and strxfrm() don't fail at invalid bytes")
{
  char key[100];
  use_collation ();
  errno = 0;
  CHECK (strcoll ("K\xe4se", "Kuchen") < 0 && errno == 0);
  CHECK (strcoll ("Kuchen", "K\xe4se") > 0 && errno == 0);
  CHECK (strxfrm (key, "K\xe4se", sizeof key) > 0 && errno == 0);
}

FIX (collate_end, 5, "strcoll() doesn't read on after the end of a string")
{
  /* Three of the four bytes of an emoji */
  static const char a[] = "x\xf0\x9f\x98\0aaa", b[] = "x\xf0\x9f\x98\0zzz";
  char key[2][100];
  use_collation ();
  CHECK (strcoll (a, b) == 0);
  CHECK (strxfrm (key[0], a, 100) < 100 && strxfrm (key[1], b, 100) < 100);
  CHECK (strcmp (key[0], key[1]) == 0);
}

FIX (iso_8859_10, 5, "ISO-8859-10 has its own name and letters")
{
  if (!setlocale (LC_ALL, "lg_UG.ISO-8859-10"))
    {
      SKIP ("the locale lg_UG.ISO-8859-10 doesn't exist");
    }
  CHECK (strcmp (nl_langinfo (CODESET), "ISO-8859-10") == 0);
  /* U with a tilde. ISO-8859-1 has a multiplication sign there. */
  CHECK (isalpha (0xd7));
}

FIX (errno_unchanged, 10, "functions with a relative path leave errno alone")
{
  char name[] = "errno-XXXXXX", path[PATH_MAX];
  struct stat st;
  CHECK (chdir ("/tmp") == 0);
  int fd = mkstemp (name);
  CHECK (fd >= 0 && close (fd) == 0);

  errno = EDOM;
  CHECK (stat (name, &st) == 0 && errno == EDOM);
  CHECK ((fd = open (name, O_RDWR)) >= 0 && errno == EDOM);
  CHECK (close (fd) == 0 && errno == EDOM);
  CHECK (getcwd (path, sizeof path) == path && errno == EDOM);
  CHECK (unlink (name) == 0 && errno == EDOM);
}

FIX (strptime_seconds, 5, "strptime() reads %s, whatever errno is")
{
  struct tm tm = { 0 };
  char *end;
  setenv ("TZ", "UTC0", 1);
  errno = EDOM;
  CHECK ((end = strptime ("1700000000 x", "%s", &tm)) != NULL);
  CHECK (strcmp (end, " x") == 0);
  CHECK (tm.tm_year == 123 && tm.tm_mon == 10 && tm.tm_mday == 14);
  CHECK (tm.tm_hour == 22 && tm.tm_min == 13 && tm.tm_sec == 20);
}

/* Wait until the other end of a pipe gets closed. */
static void *
wait_for_close (void *arg)
{
  char c;
  return read (*(int *) arg, &c, 1) == 0 ? arg : NULL;
}

FIX (timedjoin, 10, "pthread_timedjoin_np() joins an ended thread at any time")
{
  struct timespec past = { 1, 0 }, invalid = { 1, 1000000000 };
  int ends[2];
  void *result;
  CHECK (pipe (ends) == 0);
  pthread_t thread = start_thread (wait_for_close, &ends[0]);
  CHECK (pthread_timedjoin_np (thread, &result, &past) == ETIMEDOUT);
  CHECK (close (ends[1]) == 0);
  int error;
  for (int i = 0; i < 100; i++)
    {
      CHECK (pthread_timedjoin_np (thread, &result, &invalid) == EINVAL);
      error = pthread_timedjoin_np (thread, &result, &past);
      if (error != ETIMEDOUT)
	break;
      usleep (10000);
    }
  CHECK (error == 0 && result == &ends[0]);
}
