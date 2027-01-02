#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <windows.h>
#include <winternl.h>
NTSTATUS NTAPI NtCreateDirectoryObject (PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES);
NTSTATUS NTAPI NtOpenDirectoryObject (PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES);
NTSTATUS NTAPI NtCreateEvent (PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, int, BOOLEAN);
NTSTATUS NTAPI NtCreateSymbolicLinkObject (PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PUNICODE_STRING);

static inline HANDLE
make (int type, HANDLE root, const wchar_t *name, const wchar_t *target)
{
  HANDLE h = NULL;
  UNICODE_STRING n, t;
  OBJECT_ATTRIBUTES a;
  RtlInitUnicodeString (&n, name);
  InitializeObjectAttributes (&a, &n, OBJ_CASE_INSENSITIVE, root, NULL);
  NTSTATUS s;
  if (type == 'd')
    s = NtCreateDirectoryObject (&h, 0xf000f, &a);
  else if (type == 'e')
    s = NtCreateEvent (&h, EVENT_ALL_ACCESS, &a, 0, FALSE);
  else
    {
      RtlInitUnicodeString (&t, target);
      s = NtCreateSymbolicLinkObject (&h, 0xf0001, &a, &t);
    }
  if (s)
    printf ("creating %ls: status %#lx\n", name, s);
  return h;
}
