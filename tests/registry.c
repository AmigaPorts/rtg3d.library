/* SPDX-License-Identifier: MPL-2.0 */
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/Picasso96.h>
#include <proto/rtg3d.h>

#include <stddef.h>
#include <stdio.h>

struct Library* P96Base;
struct Library* RTG3DBase;

static unsigned opened, closed;

static LONG openTest(APTR board, const struct RTG3DOpenInfo* info, APTR* context)
{
    if (!board || !info->bitmap) {
        return RTG3D_INVALID;
    }

    ++opened;
    *context = board;
    return RTG3D_OK;
}

static VOID closeTest(APTR context)
{
    if (context == &opened) {
        ++closed;
    }
}

static LONG capsTest(APTR context, struct RTG3DCaps* caps)
{
    return RTG3D_UNSUPPORTED;
}

static LONG createTest(APTR context, const struct RTG3DResourceInfo* info, RTG3DHandle* handle)
{
    return RTG3D_UNSUPPORTED;
}

static VOID destroyTest(APTR context, RTG3DHandle handle)
{
}

static LONG transferTest(APTR context, const struct RTG3DTransfer* transfer)
{
    return RTG3D_UNSUPPORTED;
}

static LONG compileTest(APTR context, const struct RTG3DProgramInfo* info, RTG3DHandle* handle)
{
    return RTG3D_UNSUPPORTED;
}

static LONG reflectTest(APTR context, RTG3DHandle program, ULONG interface, ULONG index, char* name, ULONG length,
    struct RTG3DReflection* reflection)
{
    return RTG3D_UNSUPPORTED;
}

static LONG submitTest(APTR context, const struct RTG3DCommand* commands, ULONG count, RTG3DFence* fence)
{
    return RTG3D_UNSUPPORTED;
}

static LONG fenceTest(APTR context, RTG3DFence fence)
{
    return RTG3D_UNSUPPORTED;
}

static LONG presentTest(APTR context, const struct RTG3DPresentInfo* info, RTG3DFence* fence)
{
    return RTG3D_UNSUPPORTED;
}

static const struct RTG3DOperations ops = {
    sizeof(ops), RTG3D_ABI_VERSION, openTest, closeTest, capsTest,
    createTest, destroyTest, transferTest, transferTest, compileTest, destroyTest, reflectTest,
    submitTest, fenceTest, fenceTest, presentTest
};

#define CHECK(expr)                            \
    do {                                       \
        if (!(expr)) {                         \
            printf("Failed %s\n", #expr);       \
            goto cleanup;                      \
        }                                      \
        ++checks;                              \
    } while (0)

static int test(struct Screen* screen)
{
    unsigned checks = 0;
    int result = 20;
    BOOL registered = FALSE;
    struct BitMap* bitmap = screen->RastPort.BitMap;
    ULONG mode = GetVPModeID(&screen->ViewPort);
    ULONG number = p96GetModeIDAttr(mode, P96IDA_BOARDNUMBER);
    struct RenderInfo surface;
    LONG lock = p96LockBitMap(bitmap, (UBYTE*)&surface, sizeof(surface));

    if (!lock) {
        puts("Could not lock the real screen bitmap.");
        return 20;
    }

    APTR memory = (APTR)p96GetBitMapAttr(bitmap, P96BMA_BOARDMEMBASE);
    p96UnlockBitMap(bitmap, lock);

    struct RTG3DOpenInfo info = {.size = sizeof(info), .abiVersion = RTG3D_ABI_VERSION, .bitmap = bitmap, .modeID = mode};
    struct RTG3DBinding binding = {sizeof(binding), RTG3D_ABI_VERSION, NULL, NULL, NULL};
    struct RTG3DProvider provider = {sizeof(provider), RTG3D_ABI_VERSION, (CONST_STRPTR)"graphics.library", memory,
        &opened, &ops, number + 1};

    CHECK(memory && p96GetModeIDAttr(mode, P96IDA_ISP96));
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_NO_PROVIDER && !binding.lease);
    LONG status = RTG3DRegisterProvider(&provider);
    registered = status == RTG3D_OK;
    CHECK(registered);
    CHECK(RTG3DRegisterProvider(&provider) == RTG3D_INVALID);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_NO_PROVIDER && opened == 0);
    CHECK(RTG3DUnregisterProvider(&provider) == RTG3D_OK);
    registered = FALSE;

    provider.boardNumber = number;
    status = RTG3DRegisterProvider(&provider);
    registered = status == RTG3D_OK;
    CHECK(registered);
    info.size = offsetof(struct RTG3DOpenInfo, drawableWidth) - sizeof(ULONG);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_INVALID && opened == 0);
    info.size = offsetof(struct RTG3DOpenInfo, drawableWidth);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_OK && binding.context == &opened && opened == 1);
    CHECK(binding.lease && binding.operations == &ops);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_INVALID && opened == 1);
    CHECK(RTG3DUnregisterProvider(&provider) == RTG3D_BUSY);

    RTG3DClose(&binding);
    CHECK(!binding.lease && !binding.operations && !binding.context && closed == 1);
    RTG3DClose(&binding);
    CHECK(closed == 1);
    CHECK(RTG3DUnregisterProvider(&provider) == RTG3D_OK);
    registered = FALSE;
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_NO_PROVIDER && opened == 1);
    printf("%u registry checks passed, Picasso96 board %lu, aperture %08lx.\n", checks, number, (ULONG)memory);
    result = 0;

cleanup:
    RTG3DClose(&binding);
    if (registered) {
        RTG3DUnregisterProvider(&provider);
    }

    return result;
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        return 20;
    }

    RTG3DBase = OpenLibrary(argv[1], 1);
    P96Base = OpenLibrary("Picasso96API.library", 2);
    struct Screen* screen = P96Base ? LockPubScreen(NULL) : NULL;

    int result = 20;
    if (RTG3DBase && screen) {
        result = test(screen);
    } else {
        puts("Could not open the test registry or Workbench screen.");
    }

    if (screen) {
        UnlockPubScreen(NULL, screen);
    }
    if (P96Base) {
        CloseLibrary(P96Base);
    }
    if (RTG3DBase) {
        RemLibrary(RTG3DBase);
        CloseLibrary(RTG3DBase);
    }

    return result;
}
