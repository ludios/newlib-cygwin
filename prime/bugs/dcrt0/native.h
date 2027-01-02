/* For Windows programs without Cygwin's or any other C library. Compile with
   CC_ARGS="-nostdlib -Wl,-e,start -lkernel32 -luser32 -lgcc". start() calls
   work() with the stack space below it that Cygwin needs, see the comment before
   cygwin_dll_init() in dcrt0.cc. */
#include <windows.h>

static HMODULE cygwin;
#define GET(type, name, args) \
  type (*name) args = (type (*) args) GetProcAddress (cygwin, #name)

static void
print (const char *format, ...)
{
  char buf[1024];
  va_list ap;
  DWORD n;

  va_start (ap, format);
  n = wvsprintfA (buf, format, ap);
  va_end (ap);
  WriteFile (GetStdHandle (STD_OUTPUT_HANDLE), buf, n, &n, NULL);
}

static void work (void);

static __attribute__ ((noinline)) void
load_cygwin (void)
{
  cygwin = LoadLibraryA ("cygwin1.dll");
  if (!cygwin)
    {
      print ("LoadLibrary: error %lu\n", GetLastError ());
      ExitProcess (1);
    }
  GET (void, cygwin_dll_init, (void));
  cygwin_dll_init ();
}

static __attribute__ ((noinline)) void
call_work (void)
{
  work ();
}

void
start (void)
{
  char pad[20000];

  __asm__ volatile ("" : : "r" (pad) : "memory");
  call_work ();
  __asm__ volatile ("" : : "r" (pad) : "memory");
  ExitProcess (0);
}
