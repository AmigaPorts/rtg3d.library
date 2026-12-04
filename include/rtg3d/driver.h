/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RTG3D_DRIVER_H
#define RTG3D_DRIVER_H

#include <exec/types.h>

#define RTG3D_ABI_VERSION 1
#define RTG3D_BOARD_UNKNOWN 0xffffffffUL

#define RTG3D_OK 0
#define RTG3D_UNSUPPORTED (-1)
#define RTG3D_INVALID (-2)
#define RTG3D_BUSY (-3)
#define RTG3D_NO_MEMORY (-4)
#define RTG3D_DEVICE_LOST (-5)
#define RTG3D_NO_PROVIDER (-6)

#define RTG3D_CAP_DEPTH_STENCIL (1UL << 0)
#define RTG3D_CAP_COMPUTE (1UL << 1)

#define RTG3D_BUFFER 1
#define RTG3D_IMAGE 2

#define RTG3D_CLEAR 1
#define RTG3D_DRAW 2
#define RTG3D_DISPATCH 3

#define RTG3D_VERTEX_SHADER 1
#define RTG3D_FRAGMENT_SHADER 2
#define RTG3D_COMPUTE_SHADER 3

#define RTG3D_ATTRIB 1
#define RTG3D_UNIFORM 2
#define RTG3D_STORAGE 3

#define RTG3D_RASTER_SCISSOR (1UL << 0)
#define RTG3D_RASTER_DEPTH_TEST (1UL << 1)
#define RTG3D_RASTER_DEPTH_WRITE (1UL << 2)
#define RTG3D_RASTER_STENCIL (1UL << 3)
#define RTG3D_RASTER_CULL (1UL << 4)
#define RTG3D_RASTER_BLEND (1UL << 5)

struct BitMap;

typedef ULONG RTG3DHandle;
typedef ULONG RTG3DFence;

struct RTG3DOpenInfo {
    ULONG size;
    ULONG abiVersion;
    struct BitMap* bitmap;
    ULONG modeID;
    ULONG drawableWidth, drawableHeight;
};

struct RTG3DCaps {
    ULONG size;
    ULONG features;
    ULONG maxImageWidth;
    ULONG maxImageHeight;
    ULONG maxVertexAttributes;
    ULONG maxTextureUnits;
    ULONG maxColorAttachments;
};

struct RTG3DResourceInfo {
    ULONG size;
    ULONG kind;
    ULONG byteSize;
    ULONG width;
    ULONG height;
    ULONG levels;
    ULONG format;
};

struct RTG3DTransfer {
    ULONG size;
    RTG3DHandle resource;
    ULONG offset;
    ULONG level;
    ULONG x;
    ULONG y;
    ULONG width;
    ULONG height;
    ULONG rowBytes;
    ULONG byteCount;
    APTR data;
};

struct RTG3DShaderSource {
    ULONG stage;
    ULONG length;
    const char* source;
};

struct RTG3DAttribBinding {
    const char* name;
    ULONG location;
};

struct RTG3DProgramInfo {
    ULONG size;
    ULONG sourceCount;
    const struct RTG3DShaderSource* sources;
    ULONG glslVersion;
    ULONG attribBindingCount;
    const struct RTG3DAttribBinding* attribBindings;
};

struct RTG3DReflection {
    ULONG size;
    LONG location;
    ULONG type;
    ULONG elements;
};

struct RTG3DRect {
    LONG x;
    LONG y;
    ULONG width;
    ULONG height;
};

struct RTG3DTarget {
    const RTG3DHandle* colors;
    ULONG colorCount;
    RTG3DHandle depthStencil;
};

struct RTG3DStencilFace {
    ULONG compare;
    ULONG fail;
    ULONG depthFail;
    ULONG pass;
    ULONG reference;
    ULONG compareMask;
    ULONG writeMask;
};

struct RTG3DRasterState {
    ULONG size;
    ULONG flags;
    struct RTG3DRect viewport;
    struct RTG3DRect scissor;
    float depthNear;
    float depthFar;
    ULONG depthCompare;
    ULONG frontFace;
    ULONG cullFace;
    struct RTG3DStencilFace frontStencil;
    struct RTG3DStencilFace backStencil;
    ULONG blendSrcRGB;
    ULONG blendDestRGB;
    ULONG blendSrcAlpha;
    ULONG blendDestAlpha;
    ULONG blendEquationRGB;
    ULONG blendEquationAlpha;
    float blendColor[4];
    ULONG colorWriteMask;
};

struct RTG3DVertexAttrib {
    RTG3DHandle buffer;
    ULONG location;
    ULONG offset;
    ULONG stride;
    ULONG components;
    ULONG type;
    ULONG divisor;
    ULONG normalized;
};

struct RTG3DUniform {
    LONG location;
    ULONG elements;
    ULONG byteCount;
    const void* values;
};

struct RTG3DTextureBinding {
    RTG3DHandle image;
    ULONG unit;
    ULONG minFilter;
    ULONG magFilter;
    ULONG wrapS;
    ULONG wrapT;
};

struct RTG3DStorageBinding {
    RTG3DHandle buffer;
    ULONG binding;
    ULONG offset;
    ULONG byteSize;
};

struct RTG3DBindings {
    ULONG size;
    ULONG attribCount;
    const struct RTG3DVertexAttrib* attribs;
    ULONG uniformCount;
    const struct RTG3DUniform* uniforms;
    ULONG textureCount;
    const struct RTG3DTextureBinding* textures;
    ULONG storageCount;
    const struct RTG3DStorageBinding* storage;
};

struct RTG3DDraw {
    const struct RTG3DTarget* target;
    RTG3DHandle program;
    const struct RTG3DBindings* bindings;
    const struct RTG3DRasterState* raster;
    ULONG primitive;
    ULONG first;
    ULONG count;
    RTG3DHandle indexBuffer;
    ULONG indexOffset;
    ULONG indexType;
    LONG baseVertex;
    ULONG instanceCount;
};

struct RTG3DClear {
    const struct RTG3DTarget* target;
    struct RTG3DRect rect;
    ULONG mask;
    float color[4];
    float depth;
    ULONG stencil;
    ULONG colorWriteMask;
    ULONG stencilWriteMask;
};

struct RTG3DDispatch {
    RTG3DHandle program;
    const struct RTG3DBindings* bindings;
    ULONG groups[3];
};

struct RTG3DCommand {
    ULONG size;
    ULONG kind;
    union {
        struct RTG3DDraw draw;
        struct RTG3DClear clear;
        struct RTG3DDispatch dispatch;
    } data;
};

struct RTG3DPresentInfo {
    ULONG size;
    RTG3DHandle source;
    struct BitMap* bitmap;
    struct RTG3DRect sourceRect;
    LONG destX;
    LONG destY;
    RTG3DFence after;
};

struct RTG3DOperations {
    ULONG size;
    ULONG abiVersion;
    LONG (*open)(APTR board, const struct RTG3DOpenInfo* info, APTR* context);
    VOID (*close)(APTR context);
    LONG (*getCaps)(APTR context, struct RTG3DCaps* caps);
    LONG (*createResource)(APTR context, const struct RTG3DResourceInfo* info, RTG3DHandle* resource);
    VOID (*destroyResource)(APTR context, RTG3DHandle resource);
    LONG (*upload)(APTR context, const struct RTG3DTransfer* transfer);
    LONG (*readback)(APTR context, const struct RTG3DTransfer* transfer);
    LONG (*createProgram)(APTR context, const struct RTG3DProgramInfo* info, RTG3DHandle* program);
    VOID (*destroyProgram)(APTR context, RTG3DHandle program);
    LONG (*reflect)(APTR context, RTG3DHandle program, ULONG interface, ULONG index,
        char* name, ULONG nameSize, struct RTG3DReflection* result);
    LONG (*submit)(APTR context, const struct RTG3DCommand* commands, ULONG count, RTG3DFence* fence);
    LONG (*poll)(APTR context, RTG3DFence fence);
    LONG (*wait)(APTR context, RTG3DFence fence);
    LONG (*present)(APTR context, const struct RTG3DPresentInfo* info, RTG3DFence* fence);
};

struct RTG3DProvider {
    ULONG size;
    ULONG abiVersion;
    CONST_STRPTR cardName;
    APTR boardMemoryBase;
    APTR board;
    const struct RTG3DOperations* operations;
    ULONG boardNumber;
};

struct RTG3DBinding {
    ULONG size;
    ULONG abiVersion;
    const struct RTG3DOperations* operations;
    APTR context;
    APTR lease;
};

#endif
