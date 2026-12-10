/* SPDX-License-Identifier: MPL-2.0 */
#include <graphics/modeid.h>
#include <intuition/screens.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/Picasso96.h>
#include <proto/rtg3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Library* P96Base;
struct Library* RTG3DBase;

enum { WIDTH = 16, HEIGHT = 12, ROW_BYTES = 16 };

static void readScreen(struct Screen* screen, UBYTE pixels[3])
{
    struct RenderInfo info = {.Memory = pixels, .BytesPerRow = 3, .RGBFormat = RGBFB_R8G8B8};
    p96ReadPixelArray(&info, 0, 0, &screen->RastPort, 5, 6, 1, 1);
}

static int checkReadback(struct Screen* screen, const struct RTG3DBinding* binding)
{
    const struct RTG3DOperations* ops = binding->operations;
    APTR context = binding->context;
    struct RTG3DCaps caps = {.size = sizeof(caps)};
    LONG status = ops->getCaps(context, &caps);
    if (status != RTG3D_OK || !(caps.features & RTG3D_CAP_DRAWABLE_READBACK)) {
        printf("Drawable readback unavailable (caps status %ld).\n", status);
        return 10;
    }

    UBYTE before[3] = {0, 0, 0};
    UBYTE after[3] = {255, 255, 255};
    readScreen(screen, before);

    const struct RTG3DCommand clears[] = {
        {.size = sizeof(*clears), .kind = RTG3D_CLEAR,
            .data.clear = {.rect = {0, 0, WIDTH, HEIGHT}, .mask = 0x4000,
                .color = {1, 0, 0, 1}, .colorWriteMask = 15}},
        {.size = sizeof(*clears), .kind = RTG3D_CLEAR,
            .data.clear = {.rect = {0, 6, WIDTH, HEIGHT - 6}, .mask = 0x4000,
                .color = {0, 1, 0, 1}, .colorWriteMask = 15}},
    };
    for (unsigned i = 0; i < sizeof(clears) / sizeof(*clears); ++i) {
        RTG3DFence fence = 0;
        status = ops->submit(context, &clears[i], 1, &fence);
        if (status != RTG3D_OK || !fence) {
            printf("Clear %u failed (%ld).\n", i, status);
            return 20;
        }
    }

    UBYTE pixels[2 * ROW_BYTES];
    memset(pixels, 0xa5, sizeof(pixels));
    struct RTG3DTransfer transfer = {.size = sizeof(transfer), .resource = RTG3D_DEFAULT_DRAWABLE,
        .x = 5, .y = 5, .width = 2, .height = 2, .rowBytes = ROW_BYTES,
        .byteCount = ROW_BYTES + 8, .data = pixels};
    status = ops->readback(context, &transfer);
    if (status != RTG3D_OK) {
        printf("Reading the unpresented color buffer failed (%ld).\n", status);
        return 20;
    }

    static const UBYTE expected[2][8] = {
        {255, 0, 0, 255, 255, 0, 0, 255},
        {0, 255, 0, 255, 0, 255, 0, 255},
    };
    for (unsigned row = 0; row < 2; ++row) {
        if (memcmp(pixels + row * ROW_BYTES, expected[row], sizeof(expected[row]))) {
            printf("Wrong RGBA pixels on row %u.\n", row);
            return 20;
        }
        for (unsigned i = sizeof(expected[row]); i < ROW_BYTES; ++i) {
            if (pixels[row * ROW_BYTES + i] != 0xa5) {
                puts("Readback changed bytes outside the requested pixels.");
                return 20;
            }
        }
    }

    memset(pixels, 0xa5, sizeof(pixels));
    --transfer.byteCount;
    status = ops->readback(context, &transfer);
    if (status != RTG3D_INVALID) {
        printf("Short readback buffer returned %ld.\n", status);
        return 20;
    }
    for (unsigned i = 0; i < sizeof(pixels); ++i) {
        if (pixels[i] != 0xa5) {
            puts("A rejected readback changed destination bytes.");
            return 20;
        }
    }
    readScreen(screen, after);
    if (memcmp(before, after, sizeof(before))) {
        puts("Could not verify the Picasso96 bitmap stayed unchanged.");
        return 20;
    }

    puts("PASS ordered drawable readback, RGBA row order, padding and bitmap isolation.");
    return 0;
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        puts("Usage: RTG3DDrawableTest <Picasso96 mode ID in hexadecimal>");
        return 20;
    }

    char* end;
    ULONG mode = strtoul(argv[1], &end, 16);
    if (end == argv[1] || *end || mode == (ULONG)INVALID_ID) {
        puts("Invalid mode ID.");
        return 20;
    }

    int result = 20;
    P96Base = OpenLibrary("Picasso96API.library", 2);
    RTG3DBase = OpenLibrary("rtg3d.library", 1);
    if (P96Base && RTG3DBase && p96GetModeIDAttr(mode, P96IDA_ISP96)) {
        struct Screen* screen = OpenScreenTags(NULL, SA_DisplayID, mode,
            SA_Depth, p96GetModeIDAttr(mode, P96IDA_DEPTH), SA_Quiet, TRUE, SA_ShowTitle, FALSE, TAG_DONE);
        if (screen) {
            const struct RTG3DOpenInfo info = {.size = sizeof(info), .abiVersion = RTG3D_ABI_VERSION,
                .bitmap = screen->RastPort.BitMap, .modeID = mode, .drawableWidth = WIDTH, .drawableHeight = HEIGHT};
            struct RTG3DBinding binding = {.size = sizeof(binding), .abiVersion = RTG3D_ABI_VERSION};
            LONG status = RTG3DOpen(&info, &binding);
            if (status == RTG3D_OK) {
                result = checkReadback(screen, &binding);
                RTG3DClose(&binding);
            } else {
                printf("Could not bind the Picasso96 drawable (%ld).\n", status);
            }
            CloseScreen(screen);
        } else {
            puts("Could not open the requested Picasso96 mode.");
        }
    } else {
        puts("Picasso96, RTG3D or the requested mode is unavailable.");
    }
    if (RTG3DBase) {
        CloseLibrary(RTG3DBase);
    }
    if (P96Base) {
        CloseLibrary(P96Base);
    }
    return result;
}
