#ifndef __ALGO_UTILS_H__
#define __ALGO_UTILS_H__

// -----------------------------------------------------------
// Common Macros for Algo Modules
// -----------------------------------------------------------
#ifndef MAX
#define MAX(NUM1, NUM2) (((NUM1) >= (NUM2)) ? (NUM1) : (NUM2))
#endif

#ifndef MIN
#define MIN(NUM1, NUM2) (((NUM1) <= (NUM2)) ? (NUM1) : (NUM2))
#endif

#include <stdio.h>

/* newlib-nano printf has no %f. Print three digits after the decimal point. */
static inline void printf_f3(float v)
{
	int neg = (v < 0.0f);
	float a = neg ? -v : v;
	int ip = (int)a;
	int fp = (int)((a - (float)ip) * 1000.0f + 0.5f);

	if (fp >= 1000) {
		ip += 1;
		fp -= 1000;
	}
	printf("%s%d.%03d", neg ? "-" : "", ip, fp);
}

#endif // __ALGO_UTILS_H__
