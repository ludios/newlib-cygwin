/* msync(MS_SYNC) gives the wrong handle to FlushFileBuffers(). This replaces
   the import of FlushFileBuffers() in cygwin1.dll by a function that records the
   result. */
#include "common.h"
#include <windows.h>

static BOOL (WINAPI *flush) (HANDLE);
static int calls;
static BOOL result;
static DWORD error;

static BOOL WINAPI
record (HANDLE h)
{
  BOOL r = flush (h);
  error = r ? 0 : GetLastError ();
  result = r;
  calls++;
  return r;
}

static void
patch (void)
{
  char *dll = (char *) GetModuleHandleA ("cygwin1.dll");
  IMAGE_NT_HEADERS *nt = (void *) (dll + ((IMAGE_DOS_HEADER *) dll)->e_lfanew);
  IMAGE_IMPORT_DESCRIPTOR *d = (void *) (dll + nt->OptionalHeader.DataDirectory
				 [IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
  for (; d->Name; d++)
    {
      IMAGE_THUNK_DATA *name = (void *) (dll + d->OriginalFirstThunk);
      IMAGE_THUNK_DATA *func = (void *) (dll + d->FirstThunk);
      for (; name->u1.AddressOfData; name++, func++)
	if (!(name->u1.Ordinal & IMAGE_ORDINAL_FLAG)
	    && !strcmp (((IMAGE_IMPORT_BY_NAME *) (dll + name->u1.AddressOfData))
			->Name, "FlushFileBuffers"))
	  {
	    DWORD old;
	    flush = (void *) func->u1.Function;
	    VirtualProtect (func, 8, PAGE_READWRITE, &old);
	    func->u1.Function = (ULONGLONG) record;
	    VirtualProtect (func, 8, old, &old);
	    return;
	  }
    }
  puts ("FlushFileBuffers not found");
  exit (2);
}

int
main ()
{
  setup ();
  patch ();
  int fd = temp_file (4 * page);
  char *p = map (NULL, 4 * page, RW, MAP_SHARED, fd, 0);
  p[0] = 'x';
  fsync (fd);
  printf ("fsync(): FlushFileBuffers() was called %d times, returned %d\n",
	  calls, result);
  calls = 0;
  int r = msync (p, 4 * page, MS_SYNC);
  printf ("%s: msync() = %d: FlushFileBuffers() was called %d times, returned "
	  "%d, error %lu, expected 1 and no error\n",
	  calls && !error ? "ok" : "BUG", r, calls, result, error);
}
