#ifdef __cplusplus
extern "C" {
#endif

#define ADJUST_SHIFT 4

static const int NUM_SINGLE_CONTEXTS = 1;
static const int NUM_CONTEXT_GROUPS = 4;
static const int CONTEXT_GROUP_SIZE = 256;

static const int CONTEXT_KIND = 0;
static const int CONTEXT_REPEATED = -1;

static const int CONTEXT_GROUP_LIT = 0;
static const int CONTEXT_GROUP_OFFSET = 2;
static const int CONTEXT_GROUP_LENGTH = 3;

static const int KIND_LIT = 0;
static const int KIND_REF = 1;

static const int NUM_CONTEXTS = (NUM_SINGLE_CONTEXTS + NUM_CONTEXT_GROUPS * CONTEXT_GROUP_SIZE);
static const int NUMBER_CONTEXT_OFFSET = (NUM_SINGLE_CONTEXTS + CONTEXT_GROUP_OFFSET * CONTEXT_GROUP_SIZE);
static const int NUM_NUMBER_CONTEXTS = 2;

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

typedef signed int s32;
typedef signed short s16;
typedef signed char s8;

#define GBA_E_OK					0
#define GBA_E_ERROR					(-1)
#define GBA_E_INVALID_ARGUMENT		(-2)
#define GBA_E_OUT_OF_MEMORY			(-3)

int DecompressV(const u8 *source,u32 sourceLen,u8 *dest,u32 *destLen);

#ifdef __cplusplus
}
#endif
