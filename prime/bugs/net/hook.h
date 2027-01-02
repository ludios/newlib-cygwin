/* Replaces a function of a Windows DLL in this process only, by a jump at its start
   (Windows then copies the page, so other processes don't notice). */
#include <windows.h>
#include <string.h>
static void hook (const char *dll, const char *name, void *to)
{
  unsigned char code[12] = {0x48, 0xb8}; DWORD old;		/* mov rax, TO; jmp rax */
  void *f = (void *) GetProcAddress (LoadLibraryA (dll), name);
  memcpy (code + 2, &to, 8); code[10] = 0xff; code[11] = 0xe0;
  VirtualProtect (f, 12, PAGE_EXECUTE_READWRITE, &old);
  memcpy (f, code, 12);
  VirtualProtect (f, 12, old, &old);
  FlushInstructionCache (GetCurrentProcess (), f, 12);
}
