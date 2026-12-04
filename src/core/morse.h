#ifndef MORSE_H
#define MORSE_H

#include <stdint.h>

/* Longest pattern in the table ("..--.." etc. are 6; leave headroom). */
#define MORSE_MAX_ELEMENTS 7

/* Pattern for a character as a string of '.' and '-', or 0 if unknown.
 * Lowercase letters are folded to uppercase. */
const char *morse_pattern(char c);

/* Character for a '.'/'-' pattern, or 0 if unknown. */
char morse_lookup(const char *pattern);

#endif
