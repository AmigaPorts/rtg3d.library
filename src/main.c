/* SPDX-License-Identifier: MPL-2.0 */
#include <rtg3d/driver.h>

#include <stddef.h>
#include <dos/dos.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <exec/resident.h>
#include <graphics/displayinfo.h>

#define __NOLIBBASE__
#include <proto/exec.h>
#include <proto/Picasso96.h>

struct Registry {
    struct Library library;
    struct ExecBase* exec;
    BPTR segList;
    struct SignalSemaphore lock;
    struct List providers;
};

struct ProviderEntry {
    struct Node node;
    const struct RTG3DProvider* provider;
    ULONG users;
};

struct Lease {
    struct ProviderEntry* entry;
    struct Library* card;
};

LONG __attribute__((used, section(".text.entry"))) doNotExecute(void)
{
    return -1;
}

extern const char rom_end;
static const char name[] = LIBRARY_NAME;
static const char version[] = VERSION_STRING;
static const ULONG initTable[];

const struct Resident registryResident __attribute__((used, aligned(2))) = {
    RTC_MATCHWORD,
    (struct Resident*)&registryResident,
    (APTR)&rom_end,
    RTF_AUTOINIT,
    LIBRARY_VERSION,
    NT_LIBRARY,
    0,
    (APTR)name,
    (APTR)version,
    (APTR)initTable
};

static APTR initLib(struct Registry* registry asm("d0"), BPTR segList asm("a0"), struct ExecBase* SysBase asm("a6"))
{
    registry->library.lib_Revision = LIBRARY_REVISION;
    registry->exec = SysBase;
    registry->segList = segList;
    registry->providers.lh_Head = (APTR)&registry->providers.lh_Tail;
    registry->providers.lh_TailPred = (APTR)&registry->providers.lh_Head;
    InitSemaphore(&registry->lock);
    return registry;
}

static APTR openLib(ULONG versionRequested asm("d0"), struct Registry* registry asm("a6"))
{
    (void)versionRequested;

    ++registry->library.lib_OpenCnt;
    registry->library.lib_Flags &= ~LIBF_DELEXP;
    return registry;
}

static BPTR expungeLib(struct Registry* registry asm("a6"))
{
    registry->library.lib_Flags |= LIBF_DELEXP;

    if (registry->library.lib_OpenCnt || registry->providers.lh_Head->ln_Succ) {
        return 0;
    }

    struct ExecBase* SysBase = registry->exec;
    BPTR segList = registry->segList;
    ULONG negative = registry->library.lib_NegSize;
    Remove(&registry->library.lib_Node);
    FreeMem((UBYTE*)registry - negative, negative + registry->library.lib_PosSize);
    return segList;
}

static BPTR closeLib(struct Registry* registry asm("a6"))
{
    if (registry->library.lib_OpenCnt) {
        --registry->library.lib_OpenCnt;
    }

    return registry->library.lib_Flags & LIBF_DELEXP ? expungeLib(registry) : 0;
}

static ULONG reserved(void)
{
    return 0;
}

static struct ProviderEntry* findProvider(struct Registry* registry, APTR boardMemoryBase)
{
    for (struct Node* node = registry->providers.lh_Head; node->ln_Succ; node = node->ln_Succ) {
        struct ProviderEntry* entry = (APTR)node;

        if (entry->provider->boardMemoryBase == boardMemoryBase) {
            return entry;
        }
    }

    return NULL;
}

static ULONG providerBoardNumber(const struct RTG3DProvider* provider)
{
    return provider->size >= sizeof(*provider) ? provider->boardNumber : RTG3D_BOARD_UNKNOWN;
}

static LONG registerProvider(const struct RTG3DProvider* provider asm("a0"), struct Registry* registry asm("a6"))
{
    if (!provider || provider->size < offsetof(struct RTG3DProvider, boardNumber) ||
        provider->abiVersion != RTG3D_ABI_VERSION || !provider->boardMemoryBase || !provider->cardName) {
        return RTG3D_INVALID;
    }

    const struct RTG3DOperations* ops = provider->operations;
    if (!ops || ops->size < sizeof(*ops) || ops->abiVersion != RTG3D_ABI_VERSION || !ops->open || !ops->close ||
        !ops->getCaps || !ops->createResource || !ops->destroyResource || !ops->upload || !ops->readback ||
        !ops->createProgram || !ops->destroyProgram || !ops->reflect || !ops->submit || !ops->poll ||
        !ops->wait || !ops->present) {
        return RTG3D_INVALID;
    }

    struct ExecBase* SysBase = registry->exec;
    struct ProviderEntry* entry = AllocMem(sizeof(*entry), MEMF_PUBLIC | MEMF_CLEAR);

    if (!entry) {
        return RTG3D_NO_MEMORY;
    }

    ObtainSemaphore(&registry->lock);

    if (findProvider(registry, provider->boardMemoryBase)) {
        ReleaseSemaphore(&registry->lock);
        FreeMem(entry, sizeof(*entry));
        return RTG3D_INVALID;
    }

    entry->provider = provider;
    AddTail(&registry->providers, &entry->node);
    ReleaseSemaphore(&registry->lock);
    return RTG3D_OK;
}

static LONG unregisterProvider(const struct RTG3DProvider* provider asm("a0"), struct Registry* registry asm("a6"))
{
    if (!provider || provider->size < offsetof(struct RTG3DProvider, boardNumber)) {
        return RTG3D_INVALID;
    }

    struct ExecBase* SysBase = registry->exec;
    ObtainSemaphore(&registry->lock);

    struct ProviderEntry* entry = findProvider(registry, provider->boardMemoryBase);
    if (!entry || entry->provider != provider) {
        ReleaseSemaphore(&registry->lock);
        return RTG3D_NO_PROVIDER;
    }
    if (entry->users) {
        ReleaseSemaphore(&registry->lock);
        return RTG3D_BUSY;
    }

    Remove(&entry->node);
    ReleaseSemaphore(&registry->lock);
    FreeMem(entry, sizeof(*entry));
    return RTG3D_OK;
}

static struct ProviderEntry* acquireProvider(struct Registry* registry, const struct RTG3DOpenInfo* info)
{
    struct ExecBase* SysBase = registry->exec;
    struct Library* P96Base = OpenLibrary("Picasso96API.library", 2);

    if (!P96Base) {
        return NULL;
    }

    struct RenderInfo surface;
    APTR boardMemoryBase = NULL;
    ULONG boardNumber = RTG3D_BOARD_UNKNOWN;
    LONG lock = p96LockBitMap(info->bitmap, (UBYTE*)&surface, sizeof(surface));

    if (lock) {
        if (p96GetBitMapAttr(info->bitmap, P96BMA_ISP96) && p96GetBitMapAttr(info->bitmap, P96BMA_ISONBOARD)) {
            boardMemoryBase = (APTR)p96GetBitMapAttr(info->bitmap, P96BMA_BOARDMEMBASE);
        }
        p96UnlockBitMap(info->bitmap, lock);
    }

    if (info->modeID != (ULONG)INVALID_ID) {
        if (p96GetModeIDAttr(info->modeID, P96IDA_ISP96)) {
            boardNumber = p96GetModeIDAttr(info->modeID, P96IDA_BOARDNUMBER);
        } else {
            boardMemoryBase = NULL;
        }
    }

    CloseLibrary(P96Base);
    if (!boardMemoryBase) {
        return NULL;
    }

    ObtainSemaphore(&registry->lock);
    struct ProviderEntry* entry = findProvider(registry, boardMemoryBase);

    if (entry && boardNumber != RTG3D_BOARD_UNKNOWN) {
        ULONG expected = providerBoardNumber(entry->provider);
        if (expected != RTG3D_BOARD_UNKNOWN && expected != boardNumber) {
            entry = NULL;
        }
    }
    if (entry) {
        ++entry->users;
    }

    ReleaseSemaphore(&registry->lock);
    return entry;
}

static void releaseProvider(struct Registry* registry, struct ProviderEntry* entry)
{
    struct ExecBase* SysBase = registry->exec;
    ObtainSemaphore(&registry->lock);
    --entry->users;
    ReleaseSemaphore(&registry->lock);
}

static LONG openBinding(const struct RTG3DOpenInfo* info asm("a0"), struct RTG3DBinding* binding asm("a1"),
    struct Registry* registry asm("a6"))
{
    if (!info || info->size < offsetof(struct RTG3DOpenInfo, drawableWidth) ||
        info->abiVersion != RTG3D_ABI_VERSION || !info->bitmap ||
        !binding || binding->size < sizeof(*binding) || binding->abiVersion != RTG3D_ABI_VERSION || binding->lease) {
        return RTG3D_INVALID;
    }

    struct ExecBase* SysBase = registry->exec;
    struct ProviderEntry* entry = acquireProvider(registry, info);

    if (!entry) {
        return RTG3D_NO_PROVIDER;
    }

    struct Lease* lease = AllocMem(sizeof(*lease), MEMF_PUBLIC);

    if (!lease) {
        releaseProvider(registry, entry);
        return RTG3D_NO_MEMORY;
    }

    const struct RTG3DProvider* provider = entry->provider;
    struct Library* card = OpenLibrary(provider->cardName, 0);
    APTR context = NULL;
    LONG status = card ? provider->operations->open(provider->board, info, &context) : RTG3D_NO_PROVIDER;

    if (status != RTG3D_OK) {
        releaseProvider(registry, entry);
        if (card) {
            CloseLibrary(card);
        }
        FreeMem(lease, sizeof(*lease));
        return status;
    }

    lease->entry = entry;
    lease->card = card;
    binding->operations = provider->operations;
    binding->context = context;
    binding->lease = lease;
    return RTG3D_OK;
}

static VOID closeBinding(struct RTG3DBinding* binding asm("a0"), struct Registry* registry asm("a6"))
{
    if (!binding || binding->size < sizeof(*binding) || binding->abiVersion != RTG3D_ABI_VERSION || !binding->lease) {
        return;
    }

    struct ExecBase* SysBase = registry->exec;
    struct Lease* lease = binding->lease;
    APTR context = binding->context;
    binding->operations = NULL;
    binding->context = NULL;
    binding->lease = NULL;

    lease->entry->provider->operations->close(context);
    releaseProvider(registry, lease->entry);
    CloseLibrary(lease->card);
    FreeMem(lease, sizeof(*lease));
}

static LONG queryMode(ULONG modeID asm("d0"), struct Registry* registry asm("a6"))
{
    if (modeID == (ULONG)INVALID_ID) {
        return RTG3D_INVALID;
    }

    struct ExecBase* SysBase = registry->exec;
    struct Library* P96Base = OpenLibrary("Picasso96API.library", 2);

    if (!P96Base) {
        return RTG3D_NO_PROVIDER;
    }

    BOOL isPicasso96 = p96GetModeIDAttr(modeID, P96IDA_ISP96) != 0;
    ULONG boardNumber = isPicasso96 ? p96GetModeIDAttr(modeID, P96IDA_BOARDNUMBER) : RTG3D_BOARD_UNKNOWN;
    CloseLibrary(P96Base);

    if (!isPicasso96) {
        return RTG3D_INVALID;
    }
    if (boardNumber == RTG3D_BOARD_UNKNOWN) {
        return RTG3D_UNSUPPORTED;
    }

    LONG status = RTG3D_NO_PROVIDER;
    BOOL hasUnknown = FALSE;
    ObtainSemaphore(&registry->lock);

    for (struct Node* node = registry->providers.lh_Head; node->ln_Succ; node = node->ln_Succ) {
        const struct ProviderEntry* entry = (APTR)node;
        ULONG candidate = providerBoardNumber(entry->provider);

        if (candidate == boardNumber) {
            if (status == RTG3D_OK) {
                status = RTG3D_UNSUPPORTED;
                break;
            }
            status = RTG3D_OK;
        } else if (candidate == RTG3D_BOARD_UNKNOWN) {
            hasUnknown = TRUE;
        }
    }

    ReleaseSemaphore(&registry->lock);
    return hasUnknown && status == RTG3D_NO_PROVIDER ? RTG3D_UNSUPPORTED : status;
}

static const APTR vectors[] = {
    openLib, closeLib, expungeLib, reserved,
    registerProvider, unregisterProvider, openBinding, closeBinding, queryMode,
    (APTR)-1
};

static const ULONG initTable[] = {sizeof(struct Registry), (ULONG)vectors, 0, (ULONG)initLib};
