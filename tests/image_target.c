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

enum { WIDTH = 16, HEIGHT = 12 };

static LONG readPixels(const struct RTG3DBinding* binding, RTG3DHandle resource,
    ULONG x, ULONG y, UBYTE color[4])
{
    const struct RTG3DTransfer transfer = {.size = sizeof(transfer), .resource = resource,
        .x = x, .y = y, .width = 1, .height = 1, .rowBytes = 4, .byteCount = 4, .data = color};
    return binding->operations->readback(binding->context, &transfer);
}

static BOOL matches(const struct RTG3DBinding* binding, RTG3DHandle resource,
    ULONG x, ULONG y, const UBYTE expected[4])
{
    UBYTE pixel[4] = {0, 0, 0, 0};
    LONG status = readPixels(binding, resource, x, y, pixel);
    printf("Image %lu pixel %lu,%lu status %ld RGBA %u,%u,%u,%u\n",
        resource, x, y, status, pixel[0], pixel[1], pixel[2], pixel[3]);
    return status == RTG3D_OK && !memcmp(pixel, expected, 4);
}

static LONG findSampler(const struct RTG3DBinding* binding, RTG3DHandle program)
{
    struct RTG3DReflection result = {.size = sizeof(result)};
    char name[16];
    LONG status = binding->operations->reflect(binding->context, program, RTG3D_UNIFORM, 0,
        name, sizeof(name), &result);
    return status == RTG3D_OK && !strcmp(name, "tex") ? result.location : -1;
}

static int checkTarget(const struct RTG3DBinding* binding)
{
    const struct RTG3DOperations* ops = binding->operations;
    APTR context = binding->context;
    struct RTG3DCaps caps = {.size = sizeof(caps)};
    const ULONG required = RTG3D_CAP_IMAGE_TARGET | RTG3D_CAP_DRAWABLE_READBACK;
    LONG status = ops->getCaps(context, &caps);

    if (status != RTG3D_OK || (caps.features & required) != required ||
        caps.maxImageWidth < WIDTH || caps.maxImageHeight < HEIGHT || !caps.maxColorAttachments) {
        puts("The provider does not advertise image targets and drawable readback.");
        return 20;
    }

    const struct RTG3DResourceInfo imageInfo = {.size = sizeof(imageInfo), .kind = RTG3D_IMAGE,
        .width = WIDTH, .height = HEIGHT, .levels = 1, .format = 0x8058}; // GL_RGBA8
    RTG3DHandle image = 0;
    status = ops->createResource(context, &imageInfo, &image);
    if (status != RTG3D_OK) {
        printf("RGBA8 image creation failed (%ld).\n", status);
        return 20;
    }

    UBYTE rgba[WIDTH * HEIGHT * 4];
    const UBYTE bottom[] = {0, 0, 255, 255};
    const UBYTE top[] = {255, 255, 0, 255};
    for (unsigned y = 0; y < HEIGHT; ++y) {
        for (unsigned x = 0; x < WIDTH; ++x) {
            memcpy(rgba + (y * WIDTH + x) * 4, y < HEIGHT / 2 ? bottom : top, 4);
        }
    }

    const struct RTG3DTransfer upload = {.size = sizeof(upload), .resource = image,
        .width = WIDTH, .height = HEIGHT, .rowBytes = WIDTH * 4, .byteCount = sizeof(rgba), .data = rgba};
    status = ops->upload(context, &upload);
    if (status != RTG3D_OK) {
        printf("RGBA8 upload failed (%ld).\n", status);
        return 20;
    }

    static const char vertex[] =
        "#version 300 es\nlayout(location=0) in vec2 pos;\nout vec2 uv;\n"
        "void main() { gl_Position = vec4(pos, 0.0, 1.0); uv = pos * 0.5 + 0.5; }\n";
    static const char fragment[] =
        "#version 300 es\nprecision mediump float;\nuniform sampler2D tex;\nin vec2 uv;\nout vec4 color;\n"
        "void main() { vec4 value = texture(tex, uv); color = vec4(value.rgb, value.a); }\n";
    const struct RTG3DShaderSource sources[] = {
        {RTG3D_VERTEX_SHADER, sizeof(vertex) - 1, vertex},
        {RTG3D_FRAGMENT_SHADER, sizeof(fragment) - 1, fragment},
    };
    const struct RTG3DAttribBinding attributes = {"pos", 0};
    const struct RTG3DProgramInfo programInfo = {.size = sizeof(programInfo), .sourceCount = 2,
        .sources = sources, .glslVersion = 300, .attribBindingCount = 1, .attribBindings = &attributes};
    RTG3DHandle program;
    status = ops->createProgram(context, &programInfo, &program);
    if (status != RTG3D_OK) {
        printf("Texture shader link failed (%ld).\n", status);
        return 20;
    }

    LONG samplerLocation = findSampler(binding, program);
    if (samplerLocation < 0) {
        puts("Missing linked sampler.");
        return 20;
    }

    static const FLOAT vertices[][2] = {{-1, -1}, {3, -1}, {-1, 3}};
    const struct RTG3DResourceInfo vertexInfo = {.size = sizeof(vertexInfo), .kind = RTG3D_BUFFER,
        .byteSize = sizeof(vertices)};
    RTG3DHandle buffer;
    status = ops->createResource(context, &vertexInfo, &buffer);
    if (status != RTG3D_OK) {
        printf("Vertex buffer allocation failed (%ld).\n", status);
        return 20;
    }

    const struct RTG3DTransfer vertexUpload = {.size = sizeof(vertexUpload), .resource = buffer,
        .byteCount = sizeof(vertices), .data = (APTR)vertices};
    status = ops->upload(context, &vertexUpload);
    if (status != RTG3D_OK) {
        printf("Vertex buffer upload failed (%ld).\n", status);
        return 20;
    }

    const struct RTG3DTarget target = {.colors = &image, .colorCount = 1};
    const struct RTG3DVertexAttrib attribute = {.buffer = buffer, .location = 0,
        .stride = sizeof(vertices[0]), .components = 2, .type = 0x1406}; // GL_FLOAT
    const ULONG unit = 0;
    const struct RTG3DUniform uniform = {.location = samplerLocation, .elements = 1,
        .byteCount = sizeof(unit), .values = &unit};
    struct RTG3DTextureBinding texture = {.image = image, .unit = unit,
        .minFilter = 0x2600, .magFilter = 0x2600, .wrapS = 0x812f, .wrapT = 0x812f};
    const struct RTG3DBindings inputs = {.size = sizeof(inputs), .attribCount = 1, .attribs = &attribute,
        .uniformCount = 1, .uniforms = &uniform, .textureCount = 1, .textures = &texture};
    const struct RTG3DRasterState raster = {.size = sizeof(raster), .viewport = {0, 0, WIDTH, HEIGHT},
        .depthFar = 1, .frontFace = 0x0901, .colorWriteMask = 15};
    struct RTG3DCommand draw = {.size = sizeof(draw), .kind = RTG3D_DRAW,
        .data.draw = {.target = &target, .program = program, .bindings = &inputs, .raster = &raster,
            .primitive = 4, .count = 3, .instanceCount = 1}}; // GL_TRIANGLES
    RTG3DFence fence = 0;
    status = ops->submit(context, &draw, 1, &fence);
    if ((status != RTG3D_INVALID && status != RTG3D_UNSUPPORTED) || fence) {
        printf("Active image feedback submitted (%ld, fence %lu).\n", status, fence);
        return 20;
    }

    const struct RTG3DCommand clear = {.size = sizeof(clear), .kind = RTG3D_CLEAR,
        .data.clear = {.target = &target, .rect = {4, 6, 8, 3}, .mask = 0x4000,
            .color = {1, 0, 1, 1}, .colorWriteMask = 15}};
    status = ops->submit(context, &clear, 1, &fence);
    if (status != RTG3D_OK || !fence) {
        printf("Named image clear failed (%ld).\n", status);
        return 20;
    }

    RTG3DHandle sampledImage = 0;
    status = ops->createResource(context, &imageInfo, &sampledImage);
    if (status != RTG3D_OK) {
        printf("Second RGBA8 image creation failed (%ld).\n", status);
        return 20;
    }

    const struct RTG3DTarget sampledTarget = {.colors = &sampledImage, .colorCount = 1};
    draw.data.draw.target = &sampledTarget;
    fence = 0;
    status = ops->submit(context, &draw, 1, &fence);
    if (status != RTG3D_OK || !fence) {
        printf("Drawing into a second image failed (%ld).\n", status);
        return 20;
    }

    static const UBYTE cleared[] = {255, 0, 255, 255};
    BOOL offscreenMatches = matches(binding, image, 8, 7, cleared);
    offscreenMatches &= matches(binding, image, 8, 3, bottom);
    offscreenMatches &= matches(binding, image, 8, 10, top);
    offscreenMatches &= matches(binding, sampledImage, 8, 7, cleared);
    offscreenMatches &= matches(binding, sampledImage, 8, 3, bottom);
    offscreenMatches &= matches(binding, sampledImage, 8, 10, top);
    if (!offscreenMatches) {
        puts("Named attachment readback or sampling mismatch.");
        return 20;
    }

    draw.data.draw.target = NULL;
    texture.image = sampledImage;
    fence = 0;
    status = ops->submit(context, &draw, 1, &fence);
    if (status != RTG3D_OK || !fence) {
        printf("Deferred-lifetime draw failed (%ld).\n", status);
        return 20;
    }

    ops->destroyResource(context, image);
    ops->destroyResource(context, sampledImage);
    ops->destroyResource(context, buffer);
    ops->destroyProgram(context, program);
    BOOL drawableMatches = matches(binding, RTG3D_DEFAULT_DRAWABLE, 8, 7, cleared);
    drawableMatches &= matches(binding, RTG3D_DEFAULT_DRAWABLE, 8, 3, bottom);
    drawableMatches &= matches(binding, RTG3D_DEFAULT_DRAWABLE, 8, 10, top);
    if (!drawableMatches) {
        puts("Render-to-texture sampling or retirement mismatch.");
        return 20;
    }

    puts("PASS RGBA8 named clear, texture sampling, readback and queued resource retirement.");
    return 0;
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        puts("Usage: RTG3DImageTargetTest <Picasso96 mode ID in hexadecimal>");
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
                result = checkTarget(&binding);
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
