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
#define RTG3D_CAP_DEPTH_BIAS (1UL << 2)
#define RTG3D_CAP_SHADER_VALIDATION (1UL << 3)
#define RTG3D_CAP_DRAWABLE_READBACK (1UL << 4)
#define RTG3D_CAP_IMAGE_TARGET (1UL << 5)
#define RTG3D_CAP_CUBE_MAP (1UL << 6)
#define RTG3D_CAP_S3TC (1UL << 7)

/* A one-level GL_DEPTH_COMPONENT16 (0x81a5) image can be sampled or
 * bound as the sole attachment via RTG3DTarget.depthStencil. Transfer
 * complete levels as native ULONGs with the depth in the low 16 bits. */
#define RTG3D_CAP_DEPTH16_IMAGE (1UL << 8)
#define RTG3D_CAP_DRAWABLE_MSAA4 (1UL << 9)

#define RTG3D_DEFAULT_DRAWABLE 0UL

#define RTG3D_BUFFER 1
#define RTG3D_IMAGE 2

/* RTG3D_CAP_S3TC permits sampled images with GL compressed formats
 * RGB DXT1, RGBA DXT1, DXT3 and DXT5 (0x83f0 through 0x83f3).
 * Transfer one complete level at a time. Width and height are in texels,
 * rowBytes is the stride between rows of 4x4 blocks. Include the last
 * block even for dimensions smaller than four. */

/* RTG3D_CAP_CUBE_MAP permits a sampled RGBA8 cube with six square faces,
 * and compressed faces when RTG3D_CAP_S3TC is also present.
 * Each face has the same mip chain. RTG3DTransfer.offset selects the face
 * in GL order (+X, -X, +Y, -Y, +Z, -Z). The level and rectangle are
 * relative to that face. Bind the entire resource to a samplerCube. */
#define RTG3D_CUBE_MAP 3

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
#define RTG3D_RASTER_DEPTH_BIAS (1UL << 6)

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

// Set open.size to the extended size. Only the default drawable is
// multisampled. Present and readback resolve it to ordinary pixels.
// Check RTG3D_CAP_DRAWABLE_MSAA4 after open, since older providers
// can accept the prefix without acting on the requested sample count.
struct RTG3DMultisampleOpenInfo {
    struct RTG3DOpenInfo open;
    ULONG samples; // 0 or 1 for single-sample, 4 for four samples per pixel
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

/* Depth textures return (D,D,D,1) by default. Request (D,0,0,1) for
 * red-channel sampling by passing the full size in image.size. */
struct RTG3DDepthImageInfo {
    struct RTG3DResourceInfo image;
    ULONG redOnly;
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

/* A null target selects the default drawable. RTG3D_CAP_IMAGE_TARGET permits
 * one color attachment consisting of a one-level RTG3D_IMAGE with GL_RGBA8
 * format. Pass its handle in colors[0], set colorCount to one and set
 * depthStencil to zero. Draws, clears, sampling, upload and synchronous
 * readback share the same image contents in submission order. RGBA8
 * transfers use a lower-left origin and bottom-up rows. A draw must not
 * sample its own attachment. Submitted work retains resources until it
 * retires, even when the caller destroys a handle. */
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

/* Optional tail for providers advertising RTG3D_CAP_DEPTH_BIAS. Set the depth
 * bias flag and use the full size in raster.size. Factor scales the depth
 * slope and units scale the depth buffer's minimum resolution. */
struct RTG3DDepthBiasRaster {
    struct RTG3DRasterState raster;
    float factor;
    float units;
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

/* Callers serialize operations on a binding, including close. A provider may
 * receive calls on different bindings concurrently and owns synchronization
 * for hardware and allocations shared by those bindings. */
struct RTG3DOperations {
    ULONG size;
    ULONG abiVersion;
    LONG (*open)(APTR board, const struct RTG3DOpenInfo* info, APTR* context);
    VOID (*close)(APTR context);
    LONG (*getCaps)(APTR context, struct RTG3DCaps* caps);
    LONG (*createResource)(APTR context, const struct RTG3DResourceInfo* info, RTG3DHandle* resource);
    VOID (*destroyResource)(APTR context, RTG3DHandle resource);
    LONG (*upload)(APTR context, const struct RTG3DTransfer* transfer);
    /* With RTG3D_CAP_DRAWABLE_READBACK, RTG3D_DEFAULT_DRAWABLE reads the
     * context's current color surface in order after submitted work.
     * Use zero offset and level, and a nonempty in-bounds rectangle with
     * its origin at the lower left. Rows run from bottom to top in RGBA8
     * byte order with opaque alpha for surfaces without an alpha channel.
     * rowBytes is the distance between row starts and byteCount includes
     * the last pixel. Completion is synchronous. Padding, destination
     * bytes on failure and the presented bitmap are left untouched. */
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

/* Providers advertising shader validation set base.size to the extended size.
 * Validation compiles one stage without linking a program. It returns RTG3D_OK
 * for a valid stage and RTG3D_INVALID if the compiler rejects it. A nonempty
 * diagnostic buffer receives a terminated string. Pass NULL with size zero to
 * discard diagnostics. */
struct RTG3DShaderOperations {
    struct RTG3DOperations base;
    LONG (*validateShader)(APTR context, const struct RTG3DShaderSource* source, ULONG glslVersion,
        char* log, ULONG logSize);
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
