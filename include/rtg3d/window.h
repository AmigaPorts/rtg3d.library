/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RTG3D_WINDOW_H
#define RTG3D_WINDOW_H

#include <exec/memory.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/layers.h>
#include <proto/Picasso96.h>
#include <rtg3d/driver.h>
#include <utility/hooks.h>

/* Classic AmigaOS client helper. The binding owns the render target. Layers
 * supplies the visible screen pieces and any smart-refresh backing bitmaps. */
struct RTG3DWindow {
    struct Library* layers;
    struct Library* p96;
    struct Window* window;
    struct RTG3DBinding* binding;
    ULONG features;
    ULONG width;
    ULONG height;
};

static inline void rtg3dFreeWindow(struct RTG3DWindow* target)
{
    if (target) {
        if (target->layers) {
            CloseLibrary(target->layers);
        }
        if (target->p96) {
            CloseLibrary(target->p96);
        }
        FreeVec(target);
    }
}

static inline struct RTG3DWindow* rtg3dAllocWindow(struct Window* window, struct RTG3DBinding* binding,
    ULONG features, ULONG width, ULONG height)
{
    struct RTG3DWindow* target = AllocVec(sizeof(*target), MEMF_ANY | MEMF_CLEAR);
    if (!target) {
        return NULL;
    }

    target->layers = OpenLibrary("layers.library", 39);
    target->p96 = OpenLibrary("Picasso96API.library", 2);
    if (!target->layers || !target->p96) {
        rtg3dFreeWindow(target);
        return NULL;
    }
    target->window = window;
    target->binding = binding;
    target->features = features;
    target->width = width;
    target->height = height;
    return target;
}

struct RTG3DClipMessage {
    struct Layer* layer;
    struct Rectangle bounds;
    LONG offsetX;
    LONG offsetY;
};

struct RTG3DWindowFrame {
    struct RTG3DWindow* target;
    struct Rectangle bounds;
    RTG3DFence fence;
    LONG result;
};

/* A smart-refresh bitmap can be in system RAM. Read back only the hidden
 * rectangle. The provider returns RGBA rows starting at the lower left. */
static inline LONG rtg3dSaveClip(struct RTG3DWindow* target, const struct RTG3DPresentInfo* info)
{
    if (!(target->features & RTG3D_CAP_DRAWABLE_READBACK)) {
        return RTG3D_UNSUPPORTED;
    }

    const struct RTG3DRect* rect = &info->sourceRect;
    ULONG pitch = rect->width * 4;
    if (pitch > 32767 || rect->height > ~0UL / pitch) {
        return RTG3D_INVALID;
    }
    UBYTE* data = AllocVec(pitch * rect->height, MEMF_ANY);
    if (!data) {
        return RTG3D_NO_MEMORY;
    }

    struct RTG3DTransfer transfer = {.size = sizeof(transfer), .resource = RTG3D_DEFAULT_DRAWABLE,
        .x = rect->x, .y = target->height - rect->y - rect->height, .width = rect->width,
        .height = rect->height, .rowBytes = pitch, .byteCount = pitch * rect->height, .data = data};
    struct RTG3DBinding* binding = target->binding;
    LONG rc = binding->operations->readback(binding->context, &transfer);
    if (rc == RTG3D_OK) {
        struct Library* P96Base = target->p96;
        struct RastPort backing;
        InitRastPort(&backing);
        backing.BitMap = info->bitmap;
        struct RenderInfo ri = {.Memory = data, .BytesPerRow = pitch, .RGBFormat = RGBFB_R8G8B8A8};
        for (ULONG row = 0; row < rect->height; ++row) {
            p96WritePixelArray(&ri, 0, rect->height - row - 1, &backing, info->destX, info->destY + row,
                rect->width, 1);
        }
    }
    FreeVec(data);
    return rc;
}

static ULONG rtg3dPresentClip(struct Hook* hook asm("a0"), const struct RTG3DClipMessage* msg asm("a1"),
    struct RastPort* port asm("a2"))
{
    struct RTG3DWindowFrame* frame = hook->h_Data;
    struct RTG3DWindow* target = frame->target;
    if (frame->result != RTG3D_OK) {
        return 0;
    }

    LONG x = msg->layer ? msg->offsetX - frame->bounds.MinX : 0;
    LONG y = msg->layer ? msg->offsetY - frame->bounds.MinY : 0;
    LONG width = msg->bounds.MaxX - msg->bounds.MinX + 1;
    LONG height = msg->bounds.MaxY - msg->bounds.MinY + 1;
    if (x < 0 || y < 0 || width <= 0 || height <= 0 || (ULONG)(x + width) > target->width ||
        (ULONG)(y + height) > target->height) {
        frame->result = RTG3D_INVALID;
        return 0;
    }

    struct RTG3DPresentInfo info = {.size = sizeof(info), .bitmap = port->BitMap,
        .sourceRect = {x, y, width, height}, .destX = msg->bounds.MinX, .destY = msg->bounds.MinY,
        .after = frame->fence};
    if (port->BitMap != target->window->WScreen->RastPort.BitMap) {
        frame->result = rtg3dSaveClip(target, &info);
        return 0;
    }

    struct RTG3DBinding* binding = target->binding;
    const struct RTG3DOperations* ops = binding->operations;
    RTG3DFence fence = 0;
    LONG rc = ops->present(binding->context, &info, &fence);
    if (rc == RTG3D_BUSY && info.after) {
        rc = ops->wait(binding->context, info.after);
        if (rc == RTG3D_OK) {
            rc = ops->present(binding->context, &info, &fence);
        }
    }

    /* Complete the screen write before Layers can move or uncover the window. */
    if (rc == RTG3D_OK) {
        frame->fence = fence;
        rc = fence ? ops->wait(binding->context, fence) : RTG3D_INVALID;
    }
    frame->result = rc;
    return 0;
}

static inline LONG rtg3dPresentWindow(struct RTG3DWindow* target, RTG3DFence* latest)
{
    struct Window* w = target->window;
    BOOL inner = (w->Flags & WFLG_GIMMEZEROZERO) != 0;
    LONG x = inner ? 0 : w->BorderLeft;
    LONG y = inner ? 0 : w->BorderTop;
    LONG width = w->Width - w->BorderLeft - w->BorderRight;
    LONG height = w->Height - w->BorderTop - w->BorderBottom;
    if (width <= 0 || height <= 0) {
        return RTG3D_OK;
    }
    if ((ULONG)width > target->width) {
        width = target->width;
    }
    if ((ULONG)height > target->height) {
        height = target->height;
    }

    struct Library* LayersBase = target->layers;
    struct RTG3DWindowFrame frame = {target, {x, y, x + width - 1, y + height - 1}, *latest, RTG3D_OK};
    struct Hook hook = {.h_Entry = (APTR)rtg3dPresentClip, .h_Data = &frame};
    DoHookClipRects(&hook, w->RPort, &frame.bounds);
    *latest = frame.fence;
    return frame.result;
}
#endif
