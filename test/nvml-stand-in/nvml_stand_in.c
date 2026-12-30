#include <string.h>

typedef struct { unsigned int gpu, memory; } Utilization;
typedef struct { unsigned long long total, free, used; } Memory;
typedef struct
{
    char         busIdLegacy[16];
    unsigned int domain, bus, device, pciDeviceId, pciSubSystemId;
    char         busId[32];
} PciInfo;

static int cards[2];

unsigned int nvmlInit_v2(void)
{
    return 0;
}

unsigned int nvmlDeviceGetCount_v2(unsigned int* count)
{
    *count = 2;
    return 0;
}

unsigned int nvmlDeviceGetHandleByIndex_v2(unsigned int index, void** card)
{
    if (index > 1)
        return 2;
    *card = &cards[index];
    return 0;
}

unsigned int nvmlDeviceGetPciInfo_v3(void* card, PciInfo* info)
{
    memset(info, 0, sizeof(*info));
    info->bus = card == &cards[0] ? 0x01 : 0x41;
    return 0;
}

unsigned int nvmlDeviceGetUtilizationRates(void* card, Utilization* rates)
{
    rates->gpu    = card == &cards[0] ? 11 : 87;
    rates->memory = 0;
    return 0;
}

unsigned int nvmlDeviceGetMemoryInfo(void* card, Memory* memory)
{
    const unsigned long long megabyte = 1024ull * 1024ull;
    memory->total                     = 6144 * megabyte;
    memory->used                      = (card == &cards[0] ? 512 : 3072) * megabyte;
    memory->free                      = memory->total - memory->used;
    return 0;
}
