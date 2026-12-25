int strncmp(const char *s1, const char *s2, size_t n);
int strcmp(const char *s1, const char *s2);
APTR GetProcessCodeStart(const char *procName);

extern char *hexDigits;
void dumpMemory(BYTE *start, int len);
void printHex(int value, int len);
