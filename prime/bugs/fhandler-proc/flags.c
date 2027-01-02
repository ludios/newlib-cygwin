/* The flags in /proc/cpuinfo must be those that CPUID reports, with the names
   that Linux uses.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cpuid.h>

static struct { unsigned leaf, sub; int reg, bit; const char *name; } f[] = {
  { 1, 0, 2, 1, "pclmulqdq" },
  { 0x80000001, 0, 3, 11, "syscall" },
  { 0x80000001, 0, 3, 20, "nx" },
  { 0x80000001, 0, 3, 27, "rdtscp" },
  { 0x80000001, 0, 3, 29, "lm" },
  { 0x80000001, 0, 2, 5, "abm" },
  { 7, 0, 2, 1, "avx512vbmi" },
  { 7, 0, 2, 2, "umip" },
  { 7, 0, 2, 6, "avx512_vbmi2" },
  { 7, 0, 2, 8, "gfni" },
  { 7, 0, 2, 9, "vaes" },
  { 7, 0, 2, 10, "vpclmulqdq" },
  { 7, 0, 2, 11, "avx512_vnni" },
  { 7, 0, 2, 12, "avx512_bitalg" },
  { 7, 0, 2, 14, "avx512_vpopcntdq" },
  { 7, 0, 2, 22, "rdpid" },
  { 7, 0, 3, 4, "fsrm" },
};

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char line[10000], missing[1000], word[50];
  FILE *p = fopen ("/proc/cpuinfo", "r");
  while (fgets (line, sizeof line, p) && strncmp (line, "flags", 5))
    ;
  strcpy (strchr (line, '\n'), " ");
  for (int i = 0; i < sizeof f / sizeof *f; i++)
    {
      unsigned r[4] = { 0 };
      __get_cpuid_count (f[i].leaf, f[i].sub, &r[0], &r[1], &r[2], &r[3]);
      sprintf (word, " %s ", f[i].name);
      if (r[f[i].reg] >> f[i].bit & 1 && !strstr (line, word))
	strcat (strcat (missing, " "), f[i].name);
    }
  printf ("%s: the CPU has, but /proc/cpuinfo doesn't show:%s, expected nothing\n", *missing ? "BUG" : "ok", missing);
}
