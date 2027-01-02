/* dlfcn.c: dlopen() and its relatives */

#include "test.h"
#include <dlfcn.h>

/* A library that this program doesn't use */
#ifdef __CYGWIN__
#define LIBRARY "cygz.dll"
#else
#define LIBRARY "libresolv.so.2"
#endif

FIX (noload, 10, "RTLD_NOLOAD only finds libraries that are already loaded")
{
  CHECK (dlopen (LIBRARY, RTLD_LAZY | RTLD_NOLOAD) == NULL);
  void *handle = dlopen (LIBRARY, RTLD_LAZY);
  CHECK (handle);
  CHECK (dlopen (LIBRARY, RTLD_LAZY | RTLD_NOLOAD) == handle);
  CHECK (dlclose (handle) == 0);
  CHECK (dlopen (LIBRARY, RTLD_LAZY | RTLD_NOLOAD) == handle);
  CHECK (dlclose (handle) == 0);
  CHECK (dlclose (handle) == 0);
  CHECK (dlopen (LIBRARY, RTLD_LAZY | RTLD_NOLOAD) == NULL);
}

FIX (noload_nodelete, 10, "RTLD_NOLOAD with RTLD_NODELETE works after fork()")
{
  void *handle = dlopen (LIBRARY, RTLD_LAZY);
  CHECK (handle);
  CHECK (dlopen (LIBRARY, RTLD_LAZY | RTLD_NOLOAD | RTLD_NODELETE) == handle);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  CHECK (dlclose (handle) == 0 && dlclose (handle) == 0);
  CHECK (dlopen (LIBRARY, RTLD_LAZY | RTLD_NOLOAD) == handle);
  if (pid > 0)
    {
      CHECK (succeeds (pid));
    }
}

FIX (dlsym_default, 10, "RTLD_DEFAULT finds the functions of the C library")
{
  static const char *const names[] = { "atol", "exit", "qsort", "sscanf",
				       "strtol" };
  Dl_info first, info;
#ifdef __CYGWIN__
  CHECK (dlopen ("ntdll.dll", RTLD_LAZY));
  CHECK (dlsym (RTLD_DEFAULT, "GetCurrentProcessId"));
#endif
  CHECK (dladdr (dlsym (RTLD_DEFAULT, "fork"), &first));
  for (size_t i = 0; i < sizeof names / sizeof *names; i++)
    {
      CHECK (dladdr (dlsym (RTLD_DEFAULT, names[i]), &info));
      CHECK (info.dli_fbase == first.dli_fbase);
    }
  long (*function) (const char *, char **, int);
  function = (typeof (function)) dlsym (RTLD_DEFAULT, "strtol");
  CHECK (function ("5000000000", NULL, 10) == 5000000000);
  CHECK (dlsym (RTLD_DEFAULT, "no_such_symbol") == NULL);
}

#ifdef __CYGWIN__
/* DLLs that don't use cygwin1.dll */

#define VERSION "/cygdrive/c/Windows/System32/version.dll"

FIX (fork_after_close, 20, "fork() works after dlclose() of a Windows DLL")
{
  void *handle = dlopen (VERSION, RTLD_LAZY);
  CHECK (handle);
  CHECK (dlclose (handle) == 0);
  CHECK (!GetModuleHandle ("version.dll"));
  pid_t pid = fork ();
  CHECK (pid >= 0);
  CHECK (!GetModuleHandle ("version.dll"));
  if (pid > 0)
    {
      CHECK (succeeds (pid));
    }
}

FIX (same_name, 20, "Two Windows DLLs can have the same file name")
{
  CHECK (system ("mkdir a b && cp " VERSION " a && cp " VERSION " b") == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      void *a = dlopen ("a/version.dll", RTLD_LAZY);
      void *b = dlopen ("b/version.dll", RTLD_LAZY);
      CHECK (a && b && a != b);
      CHECK (dlclose (a) == 0);
      pid = fork ();
      CHECK (pid >= 0);
      CHECK (!dlsym (a, "VerQueryValueW") && dlsym (b, "VerQueryValueW"));
      CHECK (pid == 0 || succeeds (pid));
      /* Without the fix, dlopen() ended the process with the status 0. */
      _exit (pid ? 3 : 0);
    }
  int status;
  CHECK (waitpid (pid, &status, 0) == pid);
  CHECK (WIFEXITED (status) && WEXITSTATUS (status) == 3);
}
#endif
