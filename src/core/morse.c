#include "morse.h"

typedef struct {
    char c;
    const char *p;
} morse_entry_t;

static const morse_entry_t TABLE[] = {
    {'A', ".-"},    {'B', "-..."},  {'C', "-.-."},  {'D', "-.."},
    {'E', "."},     {'F', "..-."},  {'G', "--."},   {'H', "...."},
    {'I', ".."},    {'J', ".---"},  {'K', "-.-"},   {'L', ".-.."},
    {'M', "--"},    {'N', "-."},    {'O', "---"},   {'P', ".--."},
    {'Q', "--.-"},  {'R', ".-."},   {'S', "..."},   {'T', "-"},
    {'U', "..-"},   {'V', "...-"},  {'W', ".--"},   {'X', "-..-"},
    {'Y', "-.--"},  {'Z', "--.."},
    {'0', "-----"}, {'1', ".----"}, {'2', "..---"}, {'3', "...--"},
    {'4', "....-"}, {'5', "....."}, {'6', "-...."}, {'7', "--..."},
    {'8', "---.."}, {'9', "----."},
    {'.', ".-.-.-"}, {',', "--..--"}, {'?', "..--.."}, {'/', "-..-."},
    {'=', "-...-"},
};

#define TABLE_LEN (sizeof(TABLE) / sizeof(TABLE[0]))

static uint8_t streq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

const char *morse_pattern(char c)
{
    uint8_t i;
    if (c >= 'a' && c <= 'z')
        c = (char)(c - 32);
    for (i = 0; i < TABLE_LEN; i++)
        if (TABLE[i].c == c)
            return TABLE[i].p;
    return 0;
}

char morse_lookup(const char *pattern)
{
    uint8_t i;
    for (i = 0; i < TABLE_LEN; i++)
        if (streq(TABLE[i].p, pattern))
            return TABLE[i].c;
    return 0;
}
