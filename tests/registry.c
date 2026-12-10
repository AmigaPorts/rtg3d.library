/* SPDX-License-Identifier: MPL-2.0 */
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/Picasso96.h>
#include <proto/rtg3d.h>

#include <graphics/modeid.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

struct Library* P96Base;
struct Library* RTG3DBase;

static unsigned opened, closed;
static unsigned contexts[2];

static LONG openTest(APTR board, const struct RTG3DOpenInfo* info, APTR* context)
{
    if (board != &opened || !info->bitmap || opened >= 2) {
        return RTG3D_INVALID;
    }

    *context = &contexts[opened++];
    return RTG3D_OK;
}

static VOID closeTest(APTR context)
{
    if (context == &contexts[0] || context == &contexts[1]) {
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
    BOOL foreignRegistered = FALSE;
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
    struct RTG3DBinding second = {sizeof(second), RTG3D_ABI_VERSION, NULL, NULL, NULL};
    struct RTG3DProvider provider = {sizeof(provider), RTG3D_ABI_VERSION, (CONST_STRPTR)"graphics.library", memory,
        &opened, &ops, number + 1};
    struct RTG3DProvider foreign = provider;
    foreign.boardMemoryBase = &foreign;
    foreign.board = &foreign;
    foreign.boardNumber = number;

    CHECK(memory && p96GetModeIDAttr(mode, P96IDA_ISP96));
    CHECK(RTG3DQueryMode(INVALID_ID) == RTG3D_INVALID);
    CHECK(RTG3DQueryMode(HIRES_KEY) == RTG3D_INVALID);
    CHECK(RTG3DQueryMode(mode) == RTG3D_NO_PROVIDER);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_NO_PROVIDER && !binding.lease);

    foreign.size = offsetof(struct RTG3DProvider, boardNumber);
    LONG status = RTG3DRegisterProvider(&foreign);
    foreignRegistered = status == RTG3D_OK;
    CHECK(foreignRegistered);
    CHECK(RTG3DQueryMode(mode) == RTG3D_UNSUPPORTED && opened == 0);
    CHECK(RTG3DUnregisterProvider(&foreign) == RTG3D_OK);
    foreignRegistered = FALSE;

    foreign.size = sizeof(foreign);
    status = RTG3DRegisterProvider(&foreign);
    foreignRegistered = status == RTG3D_OK;
    CHECK(foreignRegistered);
    CHECK(RTG3DQueryMode(mode) == RTG3D_OK && opened == 0);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_NO_PROVIDER && !binding.lease);

    status = RTG3DRegisterProvider(&provider);
    registered = status == RTG3D_OK;
    CHECK(registered);
    CHECK(RTG3DQueryMode(mode) == RTG3D_OK && opened == 0);
    CHECK(RTG3DRegisterProvider(&provider) == RTG3D_INVALID);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_NO_PROVIDER && opened == 0);
    CHECK(RTG3DUnregisterProvider(&provider) == RTG3D_OK);
    registered = FALSE;

    provider.boardNumber = number;
    status = RTG3DRegisterProvider(&provider);
    registered = status == RTG3D_OK;
    CHECK(registered);
    CHECK(RTG3DQueryMode(mode) == RTG3D_UNSUPPORTED && opened == 0);
    info.size = offsetof(struct RTG3DOpenInfo, drawableWidth) - sizeof(ULONG);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_INVALID && opened == 0);
    info.size = offsetof(struct RTG3DOpenInfo, drawableWidth);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_OK && binding.context == &contexts[0] && opened == 1);
    CHECK(binding.lease && binding.operations == &ops);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_INVALID && opened == 1);
    CHECK(RTG3DOpen(&info, &second) == RTG3D_OK && second.context == &contexts[1] && opened == 2);
    CHECK(second.lease && second.lease != binding.lease && second.operations == &ops);
    CHECK(RTG3DUnregisterProvider(&provider) == RTG3D_BUSY);
    CHECK(RTG3DUnregisterProvider(&foreign) == RTG3D_OK);
    foreignRegistered = FALSE;
    CHECK(RTG3DQueryMode(mode) == RTG3D_OK && opened == 2 && closed == 0);

    RTG3DClose(&binding);
    CHECK(!binding.lease && !binding.operations && !binding.context && closed == 1);
    RTG3DClose(&binding);
    CHECK(closed == 1);
    CHECK(RTG3DUnregisterProvider(&provider) == RTG3D_BUSY);
    RTG3DClose(&second);
    CHECK(!second.lease && !second.operations && !second.context && closed == 2);
    CHECK(RTG3DUnregisterProvider(&provider) == RTG3D_OK);
    registered = FALSE;
    CHECK(RTG3DQueryMode(mode) == RTG3D_NO_PROVIDER && opened == 2);
    CHECK(RTG3DOpen(&info, &binding) == RTG3D_NO_PROVIDER && opened == 2);
    printf("%u registry checks passed, Picasso96 board %lu, aperture %08lx.\n", checks, number, (ULONG)memory);
    result = 0;

cleanup:
    RTG3DClose(&binding);
    RTG3DClose(&second);
    if (registered) {
        RTG3DUnregisterProvider(&provider);
    }
    if (foreignRegistered) {
        RTG3DUnregisterProvider(&foreign);
    }

    return result;
}

int main(int argc, char** argv)
{
    if (argc != 2 && argc != 4) {
        puts("Usage: RTG3DRegistryTest <registry path> [<mode ID in hex> <depth>]");
        return 20;
    }

    RTG3DBase = OpenLibrary(argv[1], 1);
    if (RTG3DBase && RTG3DBase->lib_NegSize < 54) {
        CloseLibrary(RTG3DBase);
        puts("rtg3d.library 1.1 or later is required.");
        return 20;
    }
    P96Base = OpenLibrary("Picasso96API.library", 2);
    struct Screen* screen = NULL;
    BOOL custom = argc == 4;

    if (RTG3DBase && P96Base) {
        if (custom) {
            ULONG mode = strtoul(argv[2], NULL, 16);
            ULONG depth = strtoul(argv[3], NULL, 10);

            if (depth && p96GetModeIDAttr(mode, P96IDA_ISP96)) {
                screen = OpenScreenTags(NULL, SA_DisplayID, mode, SA_Depth, depth, SA_Quiet, TRUE, TAG_DONE);
            }
        } else {
            screen = LockPubScreen(NULL);
        }
    }

    int result = 20;
    if (RTG3DBase && screen) {
        result = test(screen);
    } else {
        puts("Could not open the test registry or Picasso96 screen.");
    }

    if (screen) {
        if (custom) {
            CloseScreen(screen);
        } else {
            UnlockPubScreen(NULL, screen);
        }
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
