#include "Rendering/MeshRenderer.h"

#include "Platform/WindowSettings.h"
#include "Rendering/DepthBuffer.h"
#include "Rendering/TextureLoader.h"
#include "Rendering/UiRenderer.h"
#include "World/ModelScene.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string>
#include <type_traits>

namespace {
static_assert(std::is_standard_layout_v<MeshVertex>);
static_assert(sizeof(MeshVertex) == sizeof(float) * 8);

SDL_GPUBuffer* CreateUploadedBuffer(
    SDL_GPUDevice* device,
    const void* data,
    Uint32 dataSize,
    SDL_GPUBufferUsageFlags usage
) {
    SDL_GPUBufferCreateInfo bufferInfo{};
    bufferInfo.usage = usage;
    bufferInfo.size = dataSize;

    SDL_GPUBuffer* buffer = SDL_CreateGPUBuffer(device, &bufferInfo);
    if (buffer == nullptr) {
        SDL_Log("SDL_CreateGPUBuffer failed: %s", SDL_GetError());
        return nullptr;
    }

    SDL_GPUTransferBufferCreateInfo transferInfo{};
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transferInfo.size = dataSize;

    SDL_GPUTransferBuffer* transferBuffer = SDL_CreateGPUTransferBuffer(device, &transferInfo);
    if (transferBuffer == nullptr) {
        SDL_Log("SDL_CreateGPUTransferBuffer failed: %s", SDL_GetError());
        SDL_ReleaseGPUBuffer(device, buffer);
        return nullptr;
    }

    void* mappedData = SDL_MapGPUTransferBuffer(device, transferBuffer, false);
    if (mappedData == nullptr) {
        SDL_Log("SDL_MapGPUTransferBuffer failed: %s", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUBuffer(device, buffer);
        return nullptr;
    }

    std::memcpy(mappedData, data, dataSize);
    SDL_UnmapGPUTransferBuffer(device, transferBuffer);

    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device);
    if (commands == nullptr) {
        SDL_Log("Could not acquire buffer upload commands: %s", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUBuffer(device, buffer);
        return nullptr;
    }

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(commands);
    if (copyPass == nullptr) {
        SDL_Log("SDL_BeginGPUCopyPass failed: %s", SDL_GetError());
        SDL_CancelGPUCommandBuffer(commands);
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        SDL_ReleaseGPUBuffer(device, buffer);
        return nullptr;
    }

    SDL_GPUTransferBufferLocation source{};
    source.transfer_buffer = transferBuffer;
    source.offset = 0;

    SDL_GPUBufferRegion destination{};
    destination.buffer = buffer;
    destination.offset = 0;
    destination.size = dataSize;

    SDL_UploadToGPUBuffer(copyPass, &source, &destination, false);
    SDL_EndGPUCopyPass(copyPass);

    const bool submitted = SDL_SubmitGPUCommandBuffer(commands);
    if (!submitted) {
        SDL_Log("Could not submit buffer upload commands: %s", SDL_GetError());
    }

    // SDL defers destruction until submitted GPU work no longer uses this buffer.
    SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
    if (!submitted) {
        SDL_ReleaseGPUBuffer(device, buffer);
        return nullptr;
    }

    return buffer;
}

SDL_GPUBuffer* CreateVertexBuffer(SDL_GPUDevice* device, const MeshData& mesh) {
    const Uint32 dataSize = static_cast<Uint32>(mesh.vertices.size() * sizeof(MeshVertex));
    SDL_GPUBuffer* vertexBuffer = CreateUploadedBuffer(
        device,
        mesh.vertices.data(),
        dataSize,
        SDL_GPU_BUFFERUSAGE_VERTEX
    );
    if (vertexBuffer != nullptr) {
        SDL_Log("Vertex upload submitted: %u vertices, %u bytes",
            static_cast<Uint32>(mesh.vertices.size()), dataSize);
    }
    return vertexBuffer;
}

SDL_GPUBuffer* CreateIndexBuffer(SDL_GPUDevice* device, const MeshData& mesh) {
    const Uint32 dataSize = static_cast<Uint32>(mesh.indices.size() * sizeof(Uint32));
    SDL_GPUBuffer* indexBuffer = CreateUploadedBuffer(
        device,
        mesh.indices.data(),
        dataSize,
        SDL_GPU_BUFFERUSAGE_INDEX
    );
    if (indexBuffer != nullptr) {
        SDL_Log("Index upload submitted: %u indices, %u bytes (32-bit)",
            static_cast<Uint32>(mesh.indices.size()), dataSize);
    }
    return indexBuffer;
}

SDL_GPUShader* LoadShader(
    SDL_GPUDevice* device,
    const char* filename,
    SDL_GPUShaderStage stage,
    Uint32 uniformBufferCount,
    Uint32 samplerCount
) {
    const char* basePath = SDL_GetBasePath();
    if (basePath == nullptr) {
        SDL_Log("SDL_GetBasePath failed: %s", SDL_GetError());
        return nullptr;
    }

    const std::string path =
        std::string(basePath) + "shaders/" + filename;

    size_t codeSize = 0;
    void* code = SDL_LoadFile(path.c_str(), &codeSize);
    if (code == nullptr) {
        SDL_Log("Could not load %s: %s", path.c_str(), SDL_GetError());
        return nullptr;
    }

    SDL_GPUShaderCreateInfo info{};
    info.code = static_cast<const Uint8*>(code);
    info.code_size = codeSize;
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.stage = stage;
    info.num_uniform_buffers = uniformBufferCount;
    info.num_samplers = samplerCount;

    SDL_GPUShader* shader = SDL_CreateGPUShader(device, &info);
    SDL_free(code);

    if (shader == nullptr) {
        SDL_Log(
            "SDL_CreateGPUShader failed for %s: %s",
            filename,
            SDL_GetError()
        );
    }

    return shader;
}

SDL_GPUGraphicsPipeline* CreatePipeline(
    SDL_GPUDevice* device,
    SDL_Window* window,
    SDL_GPUTextureFormat depthFormat,
    bool depthWrite, bool depthTest = true, bool additive = false,
    SDL_GPUCullMode cullMode = SDL_GPU_CULLMODE_BACK
) {
    SDL_GPUShader* vertexShader = LoadShader(
        device,
        "triangle.vert.dxil",
        SDL_GPU_SHADERSTAGE_VERTEX,
        1,
        0
    );

    if (vertexShader == nullptr) {
        return nullptr;
    }

    SDL_GPUShader* fragmentShader = LoadShader(
        device,
        "triangle.frag.dxil",
        SDL_GPU_SHADERSTAGE_FRAGMENT,
        1,
        1
    );

    if (fragmentShader == nullptr) {
        SDL_ReleaseGPUShader(device, vertexShader);
        return nullptr;
    }

    SDL_GPUColorTargetDescription colorTarget{};
    colorTarget.format =
        SDL_GetGPUSwapchainTextureFormat(device, window);
    colorTarget.blend_state.enable_blend = true;
    colorTarget.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    colorTarget.blend_state.dst_color_blendfactor = additive
        ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    colorTarget.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    colorTarget.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorTarget.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    colorTarget.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    colorTarget.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R |
        SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;

    SDL_GPUVertexBufferDescription vertexDescription{};
    vertexDescription.slot = 0;
    vertexDescription.pitch = static_cast<Uint32>(sizeof(MeshVertex));
    vertexDescription.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    SDL_GPUVertexAttribute attributes[3]{};
    attributes[0].location = 0;
    attributes[0].buffer_slot = 0;
    attributes[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attributes[0].offset = static_cast<Uint32>(offsetof(MeshVertex, position));
    attributes[1].location = 1;
    attributes[1].buffer_slot = 0;
    attributes[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attributes[1].offset = static_cast<Uint32>(offsetof(MeshVertex, uv));
    attributes[2].location = 2;
    attributes[2].buffer_slot = 0;
    attributes[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attributes[2].offset = static_cast<Uint32>(offsetof(MeshVertex, normal));

    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader;
    info.fragment_shader = fragmentShader;
    info.vertex_input_state.vertex_buffer_descriptions = &vertexDescription;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = attributes;
    info.vertex_input_state.num_vertex_attributes = 3;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = cullMode;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
    info.rasterizer_state.enable_depth_clip = true;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.depth_stencil_state.enable_depth_test = depthTest;
    info.depth_stencil_state.enable_depth_write = depthWrite;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
    info.target_info.color_target_descriptions = &colorTarget;
    info.target_info.num_color_targets = 1;
    info.target_info.has_depth_stencil_target = true;
    info.target_info.depth_stencil_format = depthFormat;

    SDL_GPUGraphicsPipeline* pipeline =
        SDL_CreateGPUGraphicsPipeline(device, &info);

    SDL_ReleaseGPUShader(device, fragmentShader);
    SDL_ReleaseGPUShader(device, vertexShader);

    if (pipeline == nullptr) {
        SDL_Log(
            "SDL_CreateGPUGraphicsPipeline failed: %s",
            SDL_GetError()
        );
    }

    return pipeline;
}

}

MeshRenderer::~MeshRenderer() {
    Shutdown();
}

bool MeshRenderer::Initialize(SDL_Window* window, const MeshData& mesh) {
    return Initialize(window, std::span<const MeshData>(&mesh, 1));
}

bool MeshRenderer::Initialize(SDL_Window* window, std::span<const MeshData> meshes) {
    if (device_ != nullptr || window == nullptr || meshes.empty()) {
        return false;
    }
    for (const MeshData& mesh : meshes) {
        if (mesh.vertices.empty() || mesh.indices.empty() ||
            mesh.vertices.size() > std::numeric_limits<Uint32>::max() / sizeof(MeshVertex) ||
            mesh.indices.size() > std::numeric_limits<Uint32>::max() / sizeof(Uint32)) {
            SDL_Log("Mesh has no vertices or indices, or is too large for GPU buffers");
            return false;
        }
        if (mesh.submeshes.empty()) {
            if (mesh.texturePath.empty() || mesh.indices.size() % 3 != 0) {
                SDL_Log("Mesh needs a texture and complete triangles");
                return false;
            }
        } else {
            std::size_t nextIndex = 0;
            for (const MeshSubmesh& group : mesh.submeshes) {
                if (group.firstIndex != nextIndex || group.indexCount == 0 ||
                    group.indexCount % 3 != 0 || group.texturePath.empty() ||
                    group.indexCount > mesh.indices.size() - nextIndex) {
                    SDL_Log("Mesh has an invalid material index range");
                    return false;
                }
                nextIndex += group.indexCount;
            }
            if (nextIndex != mesh.indices.size()) {
                SDL_Log("Mesh material ranges do not cover every index");
                return false;
            }
        }
        for (const Uint32 index : mesh.indices) {
            if (index >= mesh.vertices.size()) {
                SDL_Log("Mesh index %u is outside the vertex buffer", index);
                return false;
            }
        }
    }

#ifndef NDEBUG
    constexpr bool kEnableGpuDebug = true;
#else
    constexpr bool kEnableGpuDebug = false;
#endif
    device_ = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL,
        kEnableGpuDebug, "direct3d12");
    if (device_ == nullptr) {
        SDL_Log("SDL_CreateGPUDevice failed: %s", SDL_GetError());
        return false;
    }
    if (!SDL_ClaimWindowForGPUDevice(device_, window)) {
        SDL_Log("SDL_ClaimWindowForGPUDevice failed: %s", SDL_GetError());
        Shutdown();
        return false;
    }
    window_ = window;
    if (SDL_WindowSupportsGPUPresentMode(device_, window_,
            SDL_GPU_PRESENTMODE_MAILBOX)) {
        if (!SDL_SetGPUSwapchainParameters(device_, window_,
                SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                SDL_GPU_PRESENTMODE_MAILBOX)) {
            SDL_Log("Mailbox presentation unavailable: %s", SDL_GetError());
        } else {
            SDL_Log("GPU present mode: mailbox");
        }
    }

    const SDL_GPUTextureFormat depthFormat = SelectDepthFormat(device_);
    if (depthFormat == SDL_GPU_TEXTUREFORMAT_INVALID) {
        Shutdown();
        return false;
    }
    pipeline_ = CreatePipeline(device_, window_, depthFormat, true);
    transparentPipeline_ = CreatePipeline(device_, window_, depthFormat, false);
    additivePipeline_ = CreatePipeline(device_, window_, depthFormat,
        false, true, true, SDL_GPU_CULLMODE_NONE);
    firstPersonPipeline_ = CreatePipeline(device_, window_, depthFormat,
        true, true, false, SDL_GPU_CULLMODE_NONE);
    if (pipeline_ == nullptr || transparentPipeline_ == nullptr ||
        additivePipeline_ == nullptr || firstPersonPipeline_ == nullptr) {
        Shutdown();
        return false;
    }
    const SDL_GPUTextureFormat swapchainFormat =
        SDL_GetGPUSwapchainTextureFormat(device_, window_);
    encodeSrgbOutput_ = swapchainFormat != SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB &&
        swapchainFormat != SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
    SDL_GPUSamplerCreateInfo samplerInfo{};
    samplerInfo.min_filter = SDL_GPU_FILTER_LINEAR;
    samplerInfo.mag_filter = SDL_GPU_FILTER_LINEAR;
    samplerInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    samplerInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    samplerInfo.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    samplerInfo.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler_ = SDL_CreateGPUSampler(device_, &samplerInfo);
    if (sampler_ == nullptr) {
        SDL_Log("SDL_CreateGPUSampler failed: %s", SDL_GetError());
        Shutdown();
        return false;
    }

    for (const MeshData& mesh : meshes) {
        meshes_.emplace_back();
        GpuMesh& gpuMesh = meshes_.back();
        gpuMesh.vertexBuffer = CreateVertexBuffer(device_, mesh);
        if (gpuMesh.vertexBuffer == nullptr) {
            Shutdown();
            return false;
        }
        gpuMesh.indexBuffer = CreateIndexBuffer(device_, mesh);
        if (gpuMesh.indexBuffer == nullptr) {
            Shutdown();
            return false;
        }
        std::vector<MeshSubmesh> drawGroups = mesh.submeshes;
        if (drawGroups.empty()) {
            drawGroups.push_back({0, static_cast<Uint32>(mesh.indices.size()), mesh.texturePath});
        }
        std::vector<std::filesystem::path> loadedPaths;
        for (const MeshSubmesh& group : drawGroups) {
            const auto found = std::find(loadedPaths.begin(), loadedPaths.end(), group.texturePath);
            std::size_t textureIndex = static_cast<std::size_t>(found - loadedPaths.begin());
            if (found == loadedPaths.end()) {
                const auto utf8Path = group.texturePath.u8string();
                const std::string texturePath(reinterpret_cast<const char*>(utf8Path.data()), utf8Path.size());
                SDL_GPUTexture* texture = LoadPngTexture(device_, texturePath.c_str(),
                    SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB);
                if (texture == nullptr) {
                    Shutdown();
                    return false;
                }
                loadedPaths.push_back(group.texturePath);
                gpuMesh.textures.push_back(texture);
            }
            gpuMesh.drawRanges.push_back({group.firstIndex, group.indexCount,
                textureIndex, group.material});
        }
    }
    depthBuffer_ = std::make_unique<DepthBuffer>(device_, depthFormat);
    SDL_Log("MeshRenderer initialized with %u mesh resources", static_cast<Uint32>(meshes_.size()));
    return true;
}

bool MeshRenderer::Render(const ModelScene& scene, WindowSettings& windowSettings,
    bool* frameRendered, UiRenderer* uiRenderer, const UiDrawList* uiDrawList,
    const char* capturePath) {
    if (frameRendered != nullptr) {
        *frameRendered = false;
    }
    if (device_ == nullptr || window_ == nullptr || depthBuffer_ == nullptr) {
        SDL_Log("MeshRenderer is not initialized");
        return false;
    }
    if (scene.models.empty()) {
        SDL_Log("Scene has no models to draw");
        return false;
    }
    for (const ModelInstance& model : scene.models) {
        if (model.meshIndex >= meshes_.size()) {
            SDL_Log("Scene model index %u has no GPU mesh", static_cast<Uint32>(model.meshIndex));
            return false;
        }
    }

    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device_);
    if (commands == nullptr) {
        SDL_Log("SDL_AcquireGPUCommandBuffer failed: %s", SDL_GetError());
        return false;
    }

    SDL_GPUTexture* backbuffer = nullptr;
    Uint32 outputWidth = 0;
    Uint32 outputHeight = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(
            commands, window_, &backbuffer, &outputWidth, &outputHeight)) {
        SDL_Log("SDL_WaitAndAcquireGPUSwapchainTexture failed: %s", SDL_GetError());
        SDL_CancelGPUCommandBuffer(commands);
        return false;
    }
    if (backbuffer == nullptr) {
        if (!SDL_CancelGPUCommandBuffer(commands)) {
            SDL_Log("SDL_CancelGPUCommandBuffer failed: %s", SDL_GetError());
            return false;
        }
        SDL_Delay(10);
        return true;
    }

    windowSettings.UpdateOutputSize(outputWidth, outputHeight);
    if (!depthBuffer_->Resize(outputWidth, outputHeight)) {
        SDL_Log("Could not prepare the mesh depth buffer");
        // Acquired swapchain textures must be submitted, even on this error path.
        SDL_SubmitGPUCommandBuffer(commands);
        return false;
    }
    transformScratch_.resize(scene.models.size());
    for (std::size_t i = 0; i < scene.models.size(); ++i) {
        ModelVertexUniforms& uniforms = transformScratch_[i];
        if (!TryBuildModelTransform(scene, scene.models[i], outputWidth, outputHeight,
                uniforms.transform) ||
            !TryBuildModelWorldTransform(scene, scene.models[i], uniforms.world)) {
            SDL_Log("Could not build transform for scene model %u", static_cast<Uint32>(i));
            SDL_SubmitGPUCommandBuffer(commands);
            return false;
        }
        if (!TryMakeNormalMatrix(uniforms.world, uniforms.normalTransform)) {
            uniforms.normalTransform = MakeIdentityMatrix();
        }
    }

    SDL_GPUColorTargetInfo colorTarget{};
    colorTarget.texture = backbuffer;
    colorTarget.clear_color = scene.warmBackground
        ? SDL_FColor{ 180.0f / 255.0f, 80.0f / 255.0f, 40.0f / 255.0f, 1.0f }
        : SDL_FColor{ 0.05f, 0.08f, 0.12f, 1.0f };
    colorTarget.load_op = SDL_GPU_LOADOP_CLEAR;
    colorTarget.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo depthTarget{};
    depthTarget.texture = depthBuffer_->GetTexture();
    depthTarget.clear_depth = 1.0f;
    depthTarget.load_op = SDL_GPU_LOADOP_CLEAR;
    depthTarget.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    depthTarget.cycle = true;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(commands, &colorTarget, 1, &depthTarget);
    if (pass == nullptr) {
        SDL_Log("SDL_BeginGPURenderPass failed: %s", SDL_GetError());
        SDL_SubmitGPUCommandBuffer(commands);
        return false;
    }

    const auto drawModel = [&](std::size_t i) {
        const GpuMesh& mesh = meshes_[scene.models[i].meshIndex];
        const Vector3& tint = scene.models[i].colorTint;
        SDL_PushGPUVertexUniformData(commands, 0, &transformScratch_[i],
            static_cast<Uint32>(sizeof(ModelVertexUniforms)));
        SDL_GPUBufferBinding vertexBinding{};
        vertexBinding.buffer = mesh.vertexBuffer;
        SDL_BindGPUVertexBuffers(pass, 0, &vertexBinding, 1);

        SDL_GPUBufferBinding indexBinding{};
        indexBinding.buffer = mesh.indexBuffer;
        SDL_BindGPUIndexBuffer(pass, &indexBinding, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        for (const GpuDrawRange& draw : mesh.drawRanges) {
            const ModelLightingMode lightingMode = scene.models[i].lightingMode;
            const bool unlit = lightingMode == ModelLightingMode::Unlit;
            const float colorUniform[24]{tint.x, tint.y, tint.z,
                scene.models[i].opacity,
                unlit ? 1.0f : draw.material.ambient[0],
                unlit ? 1.0f : draw.material.ambient[1],
                unlit ? 1.0f : draw.material.ambient[2],
                draw.material.opacity,
                unlit ? 0.0f : draw.material.diffuse[0],
                unlit ? 0.0f : draw.material.diffuse[1],
                unlit ? 0.0f : draw.material.diffuse[2], 0.5f,
                unlit ? 0.0f : draw.material.specular[0],
                unlit ? 0.0f : draw.material.specular[1],
                unlit ? 0.0f : draw.material.specular[2],
                unlit ? 0.0f : scene.models[i].specularLift,
                scene.cameraPosition.x, scene.cameraPosition.y,
                scene.cameraPosition.z, encodeSrgbOutput_ ? 1.0f : 0.0f,
                lightingMode == ModelLightingMode::CockpitInterior ? 1.0f : 0.0f,
                0.0f, 0.0f, 0.0f};
            SDL_PushGPUFragmentUniformData(commands, 0, colorUniform,
                static_cast<Uint32>(sizeof(colorUniform)));
            SDL_GPUTextureSamplerBinding textureBinding{};
            textureBinding.texture = mesh.textures[draw.textureIndex];
            textureBinding.sampler = sampler_;
            SDL_BindGPUFragmentSamplers(pass, 0, &textureBinding, 1);
            SDL_DrawGPUIndexedPrimitives(pass, draw.indexCount, 1, draw.firstIndex, 0, 0);
        }
    };
    std::vector<std::size_t> transparentIndices;
    std::vector<std::size_t> effectIndices;
    std::vector<std::size_t> backgroundIndices;
    std::vector<std::size_t> firstPersonIndices;
    SDL_BindGPUGraphicsPipeline(pass, pipeline_);
    for (std::size_t i = 0; i < scene.models.size(); ++i) {
        if (scene.models[i].renderLayer == ModelRenderLayer::FirstPerson)
            firstPersonIndices.push_back(i);
        else if (scene.models[i].renderLayer == ModelRenderLayer::TransparentBackground)
            backgroundIndices.push_back(i);
        else if (scene.models[i].renderLayer == ModelRenderLayer::AdditiveEffect)
            effectIndices.push_back(i);
        else if (scene.models[i].transparent || scene.models[i].opacity < 0.999f)
            transparentIndices.push_back(i);
        else
            drawModel(i);
    }
    const auto sortFarToNear = [&](std::vector<std::size_t>& indices) {
        std::stable_sort(indices.begin(), indices.end(),
            [&](std::size_t first, std::size_t second) {
            const auto distanceSquared = [&](std::size_t index) {
                const Vector3& position = scene.models[index].position;
                const float x = position.x - scene.cameraPosition.x;
                const float y = position.y - scene.cameraPosition.y;
                const float z = position.z - scene.cameraPosition.z;
                return x * x + y * y + z * z;
            };
            return distanceSquared(first) > distanceSquared(second);
        });
    };
    sortFarToNear(transparentIndices);
    sortFarToNear(backgroundIndices);
    SDL_BindGPUGraphicsPipeline(pass, transparentPipeline_);
    for (std::size_t index : transparentIndices) drawModel(index);
    SDL_BindGPUGraphicsPipeline(pass, additivePipeline_);
    for (std::size_t index : effectIndices) drawModel(index);
    SDL_BindGPUGraphicsPipeline(pass, transparentPipeline_);
    for (std::size_t index : backgroundIndices) drawModel(index);
    SDL_EndGPURenderPass(pass);

    if (!firstPersonIndices.empty()) {
        // Clear world depth so cockpit surfaces occlude each other without world occlusion.
        colorTarget.load_op = SDL_GPU_LOADOP_LOAD;
        depthTarget.load_op = SDL_GPU_LOADOP_CLEAR;
        pass = SDL_BeginGPURenderPass(commands, &colorTarget, 1, &depthTarget);
        if (pass == nullptr) {
            SDL_Log("Could not begin first-person render pass: %s", SDL_GetError());
            SDL_SubmitGPUCommandBuffer(commands);
            return false;
        }
        SDL_BindGPUGraphicsPipeline(pass, firstPersonPipeline_);
        for (std::size_t index : firstPersonIndices) drawModel(index);
        SDL_EndGPURenderPass(pass);
    }

    if (uiRenderer && uiDrawList &&
        !uiRenderer->Draw(commands, backbuffer, outputWidth, outputHeight, *uiDrawList)) {
        SDL_Log("UI rendering failed: %s", SDL_GetError());
        SDL_SubmitGPUCommandBuffer(commands);
        return false;
    }

    SDL_GPUTransferBuffer* captureBuffer = nullptr;
    if (capturePath != nullptr) {
        const Uint64 byteCount = static_cast<Uint64>(outputWidth) *
            outputHeight * 4;
        const SDL_PixelFormat pixelFormat =
            SDL_GetPixelFormatFromGPUTextureFormat(
                SDL_GetGPUSwapchainTextureFormat(device_, window_));
        if (byteCount > std::numeric_limits<Uint32>::max() ||
            outputWidth > static_cast<Uint32>(std::numeric_limits<int>::max() / 4) ||
            outputHeight > static_cast<Uint32>(std::numeric_limits<int>::max()) ||
            pixelFormat == SDL_PIXELFORMAT_UNKNOWN) {
            SDL_Log("Unsupported presentation capture format or size");
            SDL_SubmitGPUCommandBuffer(commands);
            return false;
        }
        SDL_GPUTransferBufferCreateInfo transferInfo{};
        transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        transferInfo.size = static_cast<Uint32>(byteCount);
        captureBuffer = SDL_CreateGPUTransferBuffer(device_, &transferInfo);
        if (captureBuffer == nullptr) {
            SDL_Log("Could not allocate presentation capture: %s", SDL_GetError());
            SDL_SubmitGPUCommandBuffer(commands);
            return false;
        }
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
        if (copy == nullptr) {
            SDL_Log("Could not begin presentation capture: %s", SDL_GetError());
            SDL_ReleaseGPUTransferBuffer(device_, captureBuffer);
            SDL_SubmitGPUCommandBuffer(commands);
            return false;
        }
        SDL_GPUTextureRegion source{};
        source.texture = backbuffer;
        source.w = outputWidth;
        source.h = outputHeight;
        source.d = 1;
        SDL_GPUTextureTransferInfo destination{};
        destination.transfer_buffer = captureBuffer;
        SDL_DownloadFromGPUTexture(copy, &source, &destination);
        SDL_EndGPUCopyPass(copy);
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
        if (fence == nullptr || !SDL_WaitForGPUFences(device_, true, &fence, 1)) {
            SDL_Log("Presentation capture GPU wait failed: %s", SDL_GetError());
            if (fence != nullptr) SDL_ReleaseGPUFence(device_, fence);
            SDL_ReleaseGPUTransferBuffer(device_, captureBuffer);
            return false;
        }
        void* pixels = SDL_MapGPUTransferBuffer(device_, captureBuffer, false);
        SDL_Surface* surface = pixels == nullptr ? nullptr :
            SDL_CreateSurfaceFrom(static_cast<int>(outputWidth),
                static_cast<int>(outputHeight), pixelFormat, pixels,
                static_cast<int>(outputWidth * 4));
        const bool saved = surface != nullptr &&
            SDL_SaveBMP(surface, capturePath);
        if (surface != nullptr) SDL_DestroySurface(surface);
        if (pixels != nullptr) SDL_UnmapGPUTransferBuffer(device_, captureBuffer);
        SDL_ReleaseGPUFence(device_, fence);
        SDL_ReleaseGPUTransferBuffer(device_, captureBuffer);
        if (!saved) {
            SDL_Log("Could not save presentation capture '%s': %s",
                capturePath, SDL_GetError());
            return false;
        }
        SDL_Log("Saved presentation capture: %s", capturePath);
    } else if (!SDL_SubmitGPUCommandBuffer(commands)) {
        SDL_Log("SDL_SubmitGPUCommandBuffer failed: %s", SDL_GetError());
        return false;
    }
    if (frameRendered != nullptr) {
        *frameRendered = true;
    }
    return true;
}

void MeshRenderer::Shutdown() {
    if (device_ == nullptr) {
        return;
    }
    if (!SDL_WaitForGPUIdle(device_)) {
        SDL_Log("SDL_WaitForGPUIdle failed: %s", SDL_GetError());
    }
    depthBuffer_.reset();
    if (sampler_ != nullptr) {
        SDL_ReleaseGPUSampler(device_, sampler_);
        sampler_ = nullptr;
    }
    for (GpuMesh& mesh : meshes_) {
        for (SDL_GPUTexture* texture : mesh.textures) {
            SDL_ReleaseGPUTexture(device_, texture);
        }
        if (mesh.indexBuffer != nullptr) {
            SDL_ReleaseGPUBuffer(device_, mesh.indexBuffer);
        }
        if (mesh.vertexBuffer != nullptr) {
            SDL_ReleaseGPUBuffer(device_, mesh.vertexBuffer);
        }
    }
    meshes_.clear();
    transformScratch_.clear();
    if (pipeline_ != nullptr) {
        SDL_ReleaseGPUGraphicsPipeline(device_, pipeline_);
        pipeline_ = nullptr;
    }
    if (additivePipeline_ != nullptr) {
        SDL_ReleaseGPUGraphicsPipeline(device_, additivePipeline_);
        additivePipeline_ = nullptr;
    }
    if (firstPersonPipeline_ != nullptr) {
        SDL_ReleaseGPUGraphicsPipeline(device_, firstPersonPipeline_);
        firstPersonPipeline_ = nullptr;
    }
    if (transparentPipeline_ != nullptr) {
        SDL_ReleaseGPUGraphicsPipeline(device_, transparentPipeline_);
        transparentPipeline_ = nullptr;
    }
    if (window_ != nullptr) {
        SDL_ReleaseWindowFromGPUDevice(device_, window_);
        window_ = nullptr;
    }
    SDL_DestroyGPUDevice(device_);
    device_ = nullptr;
}
