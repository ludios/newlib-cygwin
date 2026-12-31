/* Copyright (C) 2002 by  Red Hat, Incorporated. All rights reserved.
 *
 * Permission to use, copy, modify, and distribute this software
 * is freely granted, provided that this notice is preserved.
 */

#include <errno.h>
#include <sys/types.h>
#include <stdlib.h>
#include <string.h>
#include <argz.h>

error_t
argz_add_sep (char **argz,
       size_t *argz_len,
       const char *str,
       int sep)
{
  char *str_argz = 0;
  size_t str_argz_len = 0;
  error_t retval;

  retval = argz_create_sep (str, sep, &str_argz, &str_argz_len);
  if (retval)
    return retval;

  retval = argz_append (argz, argz_len, str_argz, str_argz_len);
  free (str_argz);
  return retval;
}
