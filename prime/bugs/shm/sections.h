/* Counts this process's handles of sections (file mappings) of a given size. */
#include <windows.h>
#include <winternl.h>
NTSTATUS NTAPI NtQuerySection (HANDLE, int, PVOID, SIZE_T, PSIZE_T);
typedef struct { PVOID base; ULONG attributes; LARGE_INTEGER size; } section_info;
static int sections (long size, HANDLE *last)
{
  int n = 0;
  for (unsigned long v = 4; v < 0x4000; v += 4)
    {
      section_info b;
      if (NtQuerySection ((HANDLE) v, 0, &b, sizeof b, NULL) >= 0 && b.size.QuadPart == size)
	{
	  n++;
	  if (last) *last = (HANDLE) v;
	}
    }
  return n;
}
