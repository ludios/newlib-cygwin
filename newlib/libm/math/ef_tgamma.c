/* ef_tgamma.c -- float version of e_tgamma.c.
 * Conversion to float by Ian Lance Taylor, Cygnus Support, ian@cygnus.com.
 */

/*
 * ====================================================
 * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
 *
 * Developed at SunPro, a Sun Microsystems, Inc. business.
 * Permission to use, copy, modify, and distribute this
 * software is freely granted, provided that this notice 
 * is preserved.
 * ====================================================
 *
 */

/* __ieee754_tgammaf(x)
 * Float version the Gamma function. Returns gamma(x)
 *
 * Method: See __ieee754_lgammaf_r. If possible, use double, because a small
 * error of the logarithm becomes a big one of the result.
 */

#include "fdlibm.h"
#include "math_config.h"

#ifdef __STDC__
	float __ieee754_tgammaf(float x)
#else
	float __ieee754_tgammaf(x)
#endif
{
#ifndef _DOUBLE_IS_32BITS
	return (float) __ieee754_tgamma((double) x);
#else
	int signgam_local;
	float y;
	if (x < 0.0f && floorf(x) == x)
		return __math_invalidf(x);
	y = __ieee754_expf(__ieee754_lgammaf_r(x, &signgam_local));
	if (signgam_local < 0)
		y = -y;
	return y;
#endif
}
