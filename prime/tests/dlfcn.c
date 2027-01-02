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
