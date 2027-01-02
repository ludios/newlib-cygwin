/* strcoll() and strxfrm() set errno to EILSEQ if a string has an invalid
   byte, so sort gives up. */
#include <errno.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

int main ()
{
  char b[100];
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "en_US.UTF-8");
  errno = 0;
  strcoll ("K\xe4se", "Kuchen");
  int e1 = errno;
  errno = 0;
  strxfrm (b, "K\xe4se", sizeof b);
  printf ("%s errno after strcoll(): %s, after strxfrm(): %s, expected Success twice\n", e1 || errno ? "BUG" : "ok", strerror (e1), strerror (errno));
}
