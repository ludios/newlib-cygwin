/* Replaces a function that cygwin1.dll imports, in this process only, so that
   the unchanged DLL gets what Windows would answer on another computer. */
#include <windows.h>
#include <string.h>
static void *hook (const char *dll, const char *func, void *repl)
{
  char *base = (char *) GetModuleHandleA ("cygwin1.dll");
  IMAGE_NT_HEADERS *nt = (void *) (base + ((IMAGE_DOS_HEADER *) base)->e_lfanew);
  IMAGE_IMPORT_DESCRIPTOR *d = (void *) (base + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
  for (; d->Name; d++)
    if (!strcasecmp (base + d->Name, dll))
      {
	IMAGE_THUNK_DATA *o = (void *) (base + d->OriginalFirstThunk), *t = (void *) (base + d->FirstThunk);
	for (; o->u1.AddressOfData; o++, t++)
	  if (!IMAGE_SNAP_BY_ORDINAL (o->u1.Ordinal)
	      && !strcmp ((char *) ((IMAGE_IMPORT_BY_NAME *) (base + o->u1.AddressOfData))->Name, func))
	    {
	      DWORD old;
	      void *orig = (void *) t->u1.Function;
	      VirtualProtect (t, sizeof *t, PAGE_READWRITE, &old);
	      t->u1.Function = (ULONG_PTR) repl;
	      VirtualProtect (t, sizeof *t, old, &old);
	      return orig;
	    }
      }
  return NULL;
}
