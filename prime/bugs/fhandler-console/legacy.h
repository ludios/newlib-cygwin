/* legacy.h: make SetConsoleMode() refuse ENABLE_VIRTUAL_TERMINAL_INPUT, as the
   legacy console of Windows does, before Cygwin looks at the console.  Needs
   CC_ARGS=-Wl,-e,legacy_entry */
#include "con.h"
void mainCRTStartup (void);
void
legacy_entry (void)
{
  /* test $0x200, %edx; jz 1f; xor %eax, %eax; ret; 1: mov $target, %rax;
     jmp *%rax */
  unsigned char code[] = { 0xf7, 0xc2, 0, 2, 0, 0, 0x74, 3, 0x31, 0xc0, 0xc3,
			   0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0 };
  DWORD old;
  void *stub = (void *) GetProcAddress (GetModuleHandleA ("kernel32"),
					"SetConsoleMode");
  void *target = (void *) GetProcAddress (GetModuleHandleA ("kernelbase"),
					  "SetConsoleMode");
  for (int i = 0; i < 8; i++)
    code[13 + i] = (UINT_PTR) target >> (8 * i);
  VirtualProtect (stub, sizeof code, PAGE_EXECUTE_READWRITE, &old);
  for (int i = 0; i < sizeof code; i++)
    ((volatile unsigned char *) stub)[i] = code[i];
  mainCRTStartup ();
}
