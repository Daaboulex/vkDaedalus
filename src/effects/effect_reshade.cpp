#include "memory.hpp"
#include "effect_reshade.hpp"
#include "reshade_pass_utils.hpp"
#include "device_limits.hpp"
#include "reshade_texture_utils.hpp"

#include <cstring>
#include <climits>
#include <cstdlib>
#include <cassert>

#include <set>
#include <utility>
#include <variant>
#include <algorithm>
#include <filesystem>

#include "image_view.hpp"
#include "descriptor_set.hpp"
#include "buffer.hpp"
#include "renderpass.hpp"
#include "graphics_pipeline.hpp"
#include "framebuffer.hpp"
#include "shader.hpp"
#include "shader_sources.hpp"
#include "sampler.hpp"
#include "image.hpp"
#include "lut_cube.hpp"
#include "format.hpp"
#include "reshade_formats.hpp"
#include "chain_rows.hpp"
#include "config_serializer.hpp"
#include "shader_cache.hpp"
#include "settings_manager.hpp"

#include "util.hpp"

#include "stb_image.h"
#include "stb_image_dds.h"

namespace vkBasalt
{
    namespace
    {
        struct TextureShape
        {
            VkImageType     image;
            VkImageViewType view;
        };

        TextureShape textureShape(reshadefx::effect::texture_type type)
        {
            switch (type)
            {
                case reshadefx::effect::texture_type::texture_1d: return {VK_IMAGE_TYPE_1D, VK_IMAGE_VIEW_TYPE_1D};
                case reshadefx::effect::texture_type::texture_2d: return {VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D};
                case reshadefx::effect::texture_type::texture_3d: return {VK_IMAGE_TYPE_3D, VK_IMAGE_VIEW_TYPE_3D};
            }
            throw std::runtime_error("a texture type the layer does not know: " + std::to_string(static_cast<int>(type)));
        }

        void requireImage(LogicalDevice*     pLogicalDevice,
                          const std::string& effectName,
                          const std::string& texture,
                          VkFormat           format,
                          VkImageType        type,
                          VkExtent3D         extent,
                          uint32_t           levels,
                          VkImageUsageFlags  usage)
        {
            const VkImageCreateFlags flags = convertToUNORM(format) != convertToSRGB(format) ? VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT : 0;
            VkImageFormatProperties  properties{};
            const VkResult           result = pLogicalDevice->vki.GetPhysicalDeviceImageFormatProperties(
                pLogicalDevice->physicalDevice, format, type, VK_IMAGE_TILING_OPTIMAL, usage, flags, &properties);
            const std::string what = effectName + " is left out on this GPU: its texture " + texture + " (format " + std::to_string(format) + ", "
                                     + std::to_string(extent.width) + "x" + std::to_string(extent.height) + "x" + std::to_string(extent.depth)
                                     + ", " + std::to_string(levels) + " mip levels)";
            if (const std::string problem = imageLimitProblem(result, properties, extent, levels); !problem.empty())
                throw DeviceRefusal(what + problem);
        }
    }

    SharedReshadeTexturePool::SharedReshadeTexturePool(LogicalDevice* pLogicalDevice)
        : pLogicalDevice(pLogicalDevice)
    {
    }

    SharedReshadeTexturePool::~SharedReshadeTexturePool()
    {
        for (auto& [_, texture] : textures)
        {
            if (texture.image != VK_NULL_HANDLE)
                pLogicalDevice->vkd.DestroyImage(pLogicalDevice->device, texture.image, nullptr);
            if (texture.memory != VK_NULL_HANDLE)
                freeTrackedMemory(pLogicalDevice, texture.memory, nullptr);
        }
    }

    SharedReshadeTexture* SharedReshadeTexturePool::tryAcquire(const std::string& uniqueName,
                                                            VkExtent3D        extent,
                                                            VkImageType       type,
                                                            VkFormat          format,
                                                            VkImageUsageFlags usage,
                                                            uint32_t          mipLevels,
                                                            bool&             created)
    {
        created = false;

        const auto existing = textures.find(uniqueName);
        if (existing != textures.end())
        {
            SharedReshadeTexture& texture = existing->second;
            if (texture.format != format
                || texture.type != type
                || texture.extent.width != extent.width
                || texture.extent.height != extent.height
                || texture.extent.depth != extent.depth
                || texture.mipLevels != mipLevels)
            {
                throw std::runtime_error("incompatible shared effect texture declaration: " + uniqueName);
            }
            if ((usage & ~texture.usage) != 0)
            {
                Logger::warn("effect texture " + uniqueName
                             + " needs usage the shared image was not created with; using a private copy");
                return nullptr;
            }
            return &texture;
        }

        SharedReshadeTexture texture;
        std::vector<VkImage> images = createImages(
            pLogicalDevice, 1, extent, format, usage,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, texture.memory, mipLevels, type);
        texture.image = images[0];
        texture.format = format;
        texture.extent = extent;
        texture.type = type;
        texture.mipLevels = mipLevels;
        texture.usage = usage;

        created = true;
        Logger::debug("created shared effect texture " + uniqueName);
        return &textures.emplace(uniqueName, texture).first->second;
    }

    ReshadeEffect::ReshadeEffect(LogicalDevice*       pLogicalDevice,
                                 VkFormat             format,
                                 VkExtent2D           imageExtent,
                                 VkColorSpaceKHR      colorSpace,
                                 std::vector<VkImage> inputImages,
                                 std::vector<VkImage> outputImages,
                                 EffectRegistry*      pEffectRegistry,
                                 std::shared_ptr<SharedReshadeTexturePool> texturePool,
                                 std::shared_ptr<InstanceUniformStorages>  uniformStorages,
                                 std::string          effectName,
                                 std::string          effectPath,
                                 std::vector<PreprocessorDefinition> customDefs)
        : ReshadeEffect(pLogicalDevice)
    {
        Logger::debug("in creating ReshadeEffect");

        this->imageExtent           = imageExtent;
        this->colorSpace            = colorSpace;
        this->inputImages           = inputImages;
        this->outputImages          = outputImages;
        this->pEffectRegistry       = pEffectRegistry;
        this->sharedTexturePool     = std::move(texturePool);
        this->uniformStorages       = std::move(uniformStorages);
        this->effectName            = effectName;
        this->effectPath            = effectPath;
        this->customPreprocessorDefs = customDefs;
        inputOutputFormatUNORM = convertToUNORM(format);
        inputOutputFormatSRGB  = convertToSRGB(format);

        inputImageViewsSRGB  = createImageViews(pLogicalDevice, inputOutputFormatSRGB, inputImages);
        inputImageViewsUNORM = createImageViews(pLogicalDevice, inputOutputFormatUNORM, inputImages);
        Logger::debug("created input ImageViews");
        outputImageViewsSRGB  = createImageViews(pLogicalDevice, inputOutputFormatSRGB, outputImages);
        outputImageViewsUNORM = createImageViews(pLogicalDevice, inputOutputFormatUNORM, outputImages);
        Logger::debug("created ImageViews");

        createReshadeModule();

        for (const auto& storage : module.storages)
        {
            if (storage.level != 0)
            {
                Logger::err(effectName + ": storage '" + storage.unique_name + "' binds mip level " + std::to_string(storage.level)
                            + ", which this build does not bind");
                throw std::runtime_error("unsupported storage mip level: " + effectName);
            }
            if (std::find(storageTextureNames.begin(), storageTextureNames.end(), storage.texture_name) == storageTextureNames.end())
            {
                storageTextureNames.push_back(storage.texture_name);
            }
        }

        if (!module.storages.empty() && !pLogicalDevice->supportsStorageImageWithoutFormat)
        {
            Logger::err(effectName + ": compute passes need shaderStorageImageReadWithoutFormat and"
                        " shaderStorageImageWriteWithoutFormat, which this device does not support");
            throw std::runtime_error("device lacks format-less storage image access: " + effectName);
        }

        const auto usedAsStorage = [this](const std::string& textureName) -> VkImageUsageFlags {
            return std::find(storageTextureNames.begin(), storageTextureNames.end(), textureName) != storageTextureNames.end()
                       ? VK_IMAGE_USAGE_STORAGE_BIT
                       : 0;
        };

        enumerateReshadeUniforms(module);

        uniforms = createReshadeUniforms(module, pEffectRegistry, effectName, settingsManager.getLiveReshadeUniforms(),
                                         this->uniformStorages->of(instanceOfRow(effectName)));

        bufferSize = module.total_uniform_size;
        if (bufferSize)
        {
            stagingBuffers.resize(inputImages.size(), VK_NULL_HANDLE);
            stagingBufferMemories.resize(inputImages.size(), VK_NULL_HANDLE);
            stagingBuffersMapped.resize(inputImages.size(), nullptr);
            for (size_t i = 0; i < inputImages.size(); i++)
            {
                createBuffer(pLogicalDevice,
                             bufferSize,
                             VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                             VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                             stagingBuffers[i],
                             stagingBufferMemories[i]);
                VkResult mapResult = pLogicalDevice->vkd.MapMemory(
                    pLogicalDevice->device, stagingBufferMemories[i], 0, bufferSize, 0, &stagingBuffersMapped[i]);
                if (mapResult != VK_SUCCESS)
                {
                    stagingBuffersMapped[i] = nullptr;
                    throw std::runtime_error("mapping the uniform buffer for image " + std::to_string(i)
                                             + " failed (" + std::to_string(mapResult) + "), so its uniforms could never be written");
                }
                std::memset(stagingBuffersMapped[i], 0, bufferSize);
            }
            Logger::debug("effect " + effectName + ": " + std::to_string(stagingBuffers.size()) + " uniform buffers of "
                          + std::to_string(bufferSize) + " bytes");
        }

        stencilFormat = getStencilFormat(pLogicalDevice);
        Logger::debug("Stencil Format: " + std::to_string(stencilFormat));
        textureMemory.push_back(VK_NULL_HANDLE);
        stencilImage = createImages(pLogicalDevice,
                                    1,
                                    {imageExtent.width, imageExtent.height, 1},
                                    stencilFormat,
                                    VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                    textureMemory.back())[0];

        stencilImageView = createImageViews(
            pLogicalDevice, stencilFormat, {stencilImage}, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)[0];

        std::vector<std::vector<VkImageView>> imageViewVector;
        std::unordered_map<std::string, VkImageViewType> textureViewTypes;

        ShaderManagerConfig cachedShaderMgrConfig = ConfigSerializer::loadShaderManagerConfig();

        for (size_t i = 0; i < module.textures.size(); i++)
        {
            uint32_t fullMipChain = 1;
            for (uint32_t side = std::max<uint32_t>({module.textures[i].width, module.textures[i].height, module.textures[i].depth}); side > 1; side /= 2)
                fullMipChain++;
            module.textures[i].levels = std::min<uint32_t>(module.textures[i].levels, fullMipChain);

            textureMipLevels[module.textures[i].unique_name] = module.textures[i].levels;
            textureExtents[module.textures[i].unique_name]   = {module.textures[i].width, module.textures[i].height, 1};
            if (module.textures[i].semantic == "COLOR" || module.textures[i].semantic == "DEPTH")
            {
                textureImageViewsUNORM[module.textures[i].unique_name] = inputImageViewsUNORM;
                renderImageViewsUNORM[module.textures[i].unique_name]  = inputImageViewsUNORM;

                textureImageViewsSRGB[module.textures[i].unique_name] = inputImageViewsSRGB;
                renderImageViewsSRGB[module.textures[i].unique_name]  = inputImageViewsSRGB;

                textureFormatsUNORM[module.textures[i].unique_name] = inputOutputFormatUNORM;
                textureFormatsSRGB[module.textures[i].unique_name]  = inputOutputFormatSRGB;
                continue;
            }
            VkExtent3D textureExtent = {module.textures[i].width, module.textures[i].height, module.textures[i].depth};
            const TextureShape    shape           = textureShape(module.textures[i].type);
            const VkImageViewType textureViewType = shape.view;
            textureViewTypes[module.textures[i].unique_name] = textureViewType;
            if (const auto source = std::find_if(
                    module.textures[i].annotations.begin(), module.textures[i].annotations.end(), [](const auto& a) { return a.name == "source"; });
                source == module.textures[i].annotations.end())
            {
                const VkFormat textureFormat = convertReshadeFormat(module.textures[i].format);
                const VkImageUsageFlags textureUsage =
                    VK_IMAGE_USAGE_SAMPLED_BIT | (shape.image == VK_IMAGE_TYPE_2D ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0)
                    | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT
                    | usedAsStorage(module.textures[i].unique_name);
                requireImage(pLogicalDevice, effectName, module.textures[i].name, textureFormat, shape.image, textureExtent,
                             module.textures[i].levels, textureUsage);
                const VkFilter mipFilter = filterFor(pLogicalDevice, textureFormat);
                if (module.textures[i].levels > 1)
                {
                    if (!blitsMipLevels(optimalTilingFeatures(pLogicalDevice, textureFormat)))
                        throw DeviceRefusal(effectName + " is left out on this GPU: its texture " + module.textures[i].name + " has "
                                            + std::to_string(module.textures[i].levels) + " mip levels, and this GPU cannot blit format "
                                            + std::to_string(textureFormat) + " to make them");
                    if (isIntegerFormat(textureFormat))
                        Logger::info("texture " + module.textures[i].name + " holds integers, so its mip levels are made from the nearest texel");
                    else if (mipFilter == VK_FILTER_NEAREST)
                    {
                        notices.push_back("texture " + module.textures[i].name + ": format " + std::to_string(textureFormat)
                                          + " cannot be filtered on this GPU, so its mip levels are made without filtering");
                        Logger::info(notices.back());
                    }
                }
                textureMipFilters[module.textures[i].unique_name] = mipFilter;
                std::vector<VkImage> images;
                bool initializeImages = true;

                SharedReshadeTexture* shared = nullptr;
                if (isGeneratedSharedReshadeTexture(module.textures[i]))
                {
                    bool created = false;
                    shared = sharedTexturePool->tryAcquire(
                        module.textures[i].unique_name, textureExtent, shape.image, textureFormat,
                        textureUsage, module.textures[i].levels, created);
                    if (shared != nullptr)
                    {
                        images = {shared->image};
                        initializeImages = created;
                        sharedTextureNames.insert(module.textures[i].unique_name);
                    }
                }
                if (shared == nullptr)
                {
                    textureMemory.push_back(VK_NULL_HANDLE);
                    images = createImages(pLogicalDevice,
                                          1,
                                          textureExtent,
                                          textureFormat,
                                          textureUsage,
                                          VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                          textureMemory.back(),
                                          module.textures[i].levels,
                                          shape.image);
                }

                textureImages[module.textures[i].unique_name] = images;
                textureImageViewsUNORM[module.textures[i].unique_name] =
                    std::vector<VkImageView>(inputImages.size(),
                                             createImageViews(pLogicalDevice,
                                                              convertToUNORM(convertReshadeFormat(module.textures[i].format)),
                                                              images,
                                                              textureViewType,
                                                              VK_IMAGE_ASPECT_COLOR_BIT,
                                                              module.textures[i].levels)[0]);
                textureImageViewsSRGB[module.textures[i].unique_name] =
                    std::vector<VkImageView>(inputImages.size(),
                                             createImageViews(pLogicalDevice,
                                                              convertToSRGB(convertReshadeFormat(module.textures[i].format)),
                                                              images,
                                                              textureViewType,
                                                              VK_IMAGE_ASPECT_COLOR_BIT,
                                                              module.textures[i].levels,
                                                              textureUsage & ~VK_IMAGE_USAGE_STORAGE_BIT)[0]);

                if (module.textures[i].levels > 1 && shape.image == VK_IMAGE_TYPE_2D)
                {

                    renderImageViewsUNORM[module.textures[i].unique_name] = std::vector<VkImageView>(
                        inputImages.size(),
                        createImageViews(pLogicalDevice, convertToUNORM(convertReshadeFormat(module.textures[i].format)), images)[0]);

                    renderImageViewsSRGB[module.textures[i].unique_name] = std::vector<VkImageView>(
                        inputImages.size(),
                        createImageViews(pLogicalDevice, convertToSRGB(convertReshadeFormat(module.textures[i].format)), images,
                                         VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_COLOR_BIT, 1, textureUsage & ~VK_IMAGE_USAGE_STORAGE_BIT)[0]);
                }
                else
                {
                    renderImageViewsUNORM[module.textures[i].unique_name] = textureImageViewsUNORM[module.textures[i].unique_name];
                    renderImageViewsSRGB[module.textures[i].unique_name]  = textureImageViewsSRGB[module.textures[i].unique_name];
                }

                textureFormatsUNORM[module.textures[i].unique_name] = convertToUNORM(convertReshadeFormat(module.textures[i].format));
                textureFormatsSRGB[module.textures[i].unique_name]  = convertToSRGB(convertReshadeFormat(module.textures[i].format));
                if (initializeImages)
                    clearAndReadyImages(pLogicalDevice, images, module.textures[i].levels);
                continue;
            }
            else
            {
                textureMemory.push_back(VK_NULL_HANDLE);
                const VkImageUsageFlags sourceUsage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT
                                                      | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | usedAsStorage(module.textures[i].unique_name);
                requireImage(pLogicalDevice, effectName, module.textures[i].name, convertReshadeFormat(module.textures[i].format),
                             shape.image, textureExtent, module.textures[i].levels, sourceUsage);
                std::vector<VkImage> images =
                    createImages(pLogicalDevice,
                                 1,
                                 textureExtent,
                                 convertReshadeFormat(module.textures[i].format),
                                 sourceUsage,
                                 VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                 textureMemory.back(),
                                 module.textures[i].levels,
                                 shape.image);

                textureImages[module.textures[i].unique_name] = images;

                clearAndReadyImages(pLogicalDevice, images, module.textures[i].levels);

                textureImageViewsUNORM[module.textures[i].unique_name] =
                    std::vector<VkImageView>(inputImages.size(),
                                             createImageViews(pLogicalDevice,
                                                              convertToUNORM(convertReshadeFormat(module.textures[i].format)),
                                                              images,
                                                              textureViewType,
                                                              VK_IMAGE_ASPECT_COLOR_BIT,
                                                              module.textures[i].levels)[0]);
                textureImageViewsSRGB[module.textures[i].unique_name] =
                    std::vector<VkImageView>(inputImages.size(),
                                             createImageViews(pLogicalDevice,
                                                              convertToSRGB(convertReshadeFormat(module.textures[i].format)),
                                                              images,
                                                              textureViewType,
                                                              VK_IMAGE_ASPECT_COLOR_BIT,
                                                              module.textures[i].levels,
                                                              sourceUsage & ~VK_IMAGE_USAGE_STORAGE_BIT)[0]);

                renderImageViewsUNORM[module.textures[i].unique_name] = textureImageViewsUNORM[module.textures[i].unique_name];
                renderImageViewsSRGB[module.textures[i].unique_name]  = textureImageViewsSRGB[module.textures[i].unique_name];

                textureFormatsUNORM[module.textures[i].unique_name] = convertToUNORM(convertReshadeFormat(module.textures[i].format));
                textureFormatsSRGB[module.textures[i].unique_name]  = convertToSRGB(convertReshadeFormat(module.textures[i].format));

                int      desiredChannels;
                uint32_t uploadChannels;
                switch (textureFormatsUNORM[module.textures[i].unique_name])
                {
                    case VK_FORMAT_R8_UNORM:
                        desiredChannels = STBI_grey;
                        uploadChannels  = 1;
                        break;
                    case VK_FORMAT_R8G8_UNORM:
                        desiredChannels = STBI_rgb_alpha;
                        uploadChannels  = 2;
                        break;
                    case VK_FORMAT_R8G8B8A8_UNORM:
                    case VK_FORMAT_R8G8B8A8_SRGB:
                        desiredChannels = STBI_rgb_alpha;
                        uploadChannels  = 4;
                        break;
                    default:
                        Logger::err("texture " + std::string(source->value.string_data) + " declares a format no image file can fill ("
                            + std::to_string(textureFormatsUNORM[module.textures[i].unique_name]) + "), so it stays black");
                        continue;
                }

                std::string textureName = source->value.string_data;
                std::string filePath;
                FILE* file = nullptr;

                for (const auto& texPath : cachedShaderMgrConfig.discoveredTexturePaths)
                {
                    filePath = texPath + "/" + textureName;
                    file = fopen(filePath.c_str(), "rb");
                    if (file != nullptr)
                        break;
                }

                if (file == nullptr)
                {
                    Logger::err("couldn't open texture: " + textureName + " (searched " +
                        std::to_string(cachedShaderMgrConfig.discoveredTexturePaths.size()) + " directories)");
                    continue;
                }

                if (isCubeLutPath(textureName))
                {
                    fclose(file);

                    uint32_t                   side = 0;
                    std::vector<unsigned char> cube;
                    try
                    {
                        LutCube lut(filePath);
                        side = lut.size;
                        cube = std::move(lut.colorCube);
                    }
                    catch (const std::runtime_error& e)
                    {
                        Logger::err("failed to parse cube LUT " + textureName + ": " + e.what());
                        continue;
                    }

                    if (side != textureExtent.width || side != textureExtent.height || side != textureExtent.depth)
                    {
                        Logger::err("cube LUT " + textureName + " is " + std::to_string(side) + " per side, but the shader declares "
                            + std::to_string(textureExtent.width) + "x" + std::to_string(textureExtent.height) + "x"
                            + std::to_string(textureExtent.depth));
                        continue;
                    }

                    if (textureFormatsUNORM[module.textures[i].unique_name] != VK_FORMAT_R8G8B8A8_UNORM)
                    {
                        Logger::err("cube LUT " + textureName + " needs an RGBA8 texture, but the shader declares another format");
                        continue;
                    }

                    uploadToImage(pLogicalDevice,
                                  images[0],
                                  textureExtent,
                                  static_cast<uint32_t>(cube.size()),
                                  cube.data(),
                                  module.textures[i].levels);
                    continue;
                }

                if (textureExtent.depth > 1)
                {
                    fclose(file);
                    Logger::err("texture " + textureName + ": only a .cube LUT fills a texture deeper than one layer, so "
                                + module.textures[i].name + " stays black");
                    continue;
                }

                int      width;
                int      height;
                int      channels;
                stbi_uc* pixels = stbi_dds_test_file(file) ? stbi_dds_load_from_file(file, &width, &height, &channels, desiredChannels)
                                                           : stbi_load_from_file(file, &width, &height, &channels, desiredChannels);
                fclose(file);

                if (pixels == nullptr)
                {
                    Logger::err("failed to decode texture: " + textureName + " from " + filePath);
                    continue;
                }

                std::vector<uint8_t> upload =
                    textureUploadPixels(std::span<const uint8_t>(pixels, static_cast<size_t>(width) * height * desiredChannels),
                                        static_cast<uint32_t>(width),
                                        static_cast<uint32_t>(height),
                                        static_cast<uint32_t>(desiredChannels),
                                        uploadChannels,
                                        textureExtent.width,
                                        textureExtent.height);
                stbi_image_free(pixels);

                if (upload.empty())
                {
                    Logger::err("could not fit texture " + textureName + " (" + std::to_string(width) + "x" + std::to_string(height)
                        + ") to its declared " + std::to_string(textureExtent.width) + "x" + std::to_string(textureExtent.height));
                    continue;
                }

                Logger::debug("texture " + textureName + ": " + std::to_string(width) + "x" + std::to_string(height) + " from " + filePath
                    + ", uploaded at " + std::to_string(textureExtent.width) + "x" + std::to_string(textureExtent.height) + " with "
                    + std::to_string(uploadChannels) + " channel(s)");

                uploadToImage(
                    pLogicalDevice, images[0], textureExtent, static_cast<uint32_t>(upload.size()), upload.data(), module.textures[i].levels);
            }
        }

        for (size_t i = 0; i < module.samplers.size(); i++)
        {
            reshadefx::effect::sampler info = module.samplers[i];

            const auto& sampledFormats = info.srgb ? textureFormatsSRGB : textureFormatsUNORM;
            const auto  sampledFormat  = sampledFormats.find(info.texture_name);
            VkSampler   sampler        = createReshadeSampler(
                pLogicalDevice, info, sampledFormat == sampledFormats.end() ? VK_FORMAT_UNDEFINED : sampledFormat->second, notices);

            samplers.push_back(sampler);

            imageViewVector.push_back(info.srgb ? textureImageViewsSRGB[info.texture_name] : textureImageViewsUNORM[info.texture_name]);
        }

        for (const auto& storage : module.storages)
        {
            const auto imagesIt = textureImages.find(storage.texture_name);
            const auto formatIt = textureFormatsUNORM.find(storage.texture_name);
            const auto viewIt   = textureViewTypes.find(storage.texture_name);
            if (imagesIt == textureImages.end() || imagesIt->second.empty() || formatIt == textureFormatsUNORM.end()
                || viewIt == textureViewTypes.end())
            {
                Logger::err(effectName + ": storage '" + storage.unique_name + "' binds texture '" + storage.texture_name
                            + "', which has no image backing it");
                throw std::runtime_error("storage bound to a texture with no image: " + effectName);
            }

            storageImageViewVector.push_back(
                std::vector<VkImageView>(inputImages.size(), createImageViews(pLogicalDevice, formatIt->second, imagesIt->second, viewIt->second)[0]));
        }

        imageSamplerDescriptorSetLayout = createImageSamplerDescriptorSetLayout(pLogicalDevice, module.samplers.size());
        uniformDescriptorSetLayout      = createUniformBufferDescriptorSetLayout(pLogicalDevice);
        storageImageDescriptorSetLayout = createStorageImageDescriptorSetLayout(pLogicalDevice, module.storages.size());
        pictureDescriptorSetLayout      = createImageSamplerDescriptorSetLayout(pLogicalDevice, 1);
        Logger::debug("created descriptorSetLayouts");

        backBufferWriteCount = static_cast<int>(countReshadeBackBufferWrites(module.techniques[techniqueIndex]));
        Logger::debug("output writes: " + std::to_string(backBufferWriteCount));

        VkDescriptorPoolSize imagePoolSize;
        imagePoolSize.type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        imagePoolSize.descriptorCount = inputImages.size() * (module.samplers.size() * 3 + backBufferWriteCount);

        VkDescriptorPoolSize bufferPoolSize;
        bufferPoolSize.type            = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        bufferPoolSize.descriptorCount = inputImages.size();

        std::vector<VkDescriptorPoolSize> poolSizes = {imagePoolSize, bufferPoolSize};

        if (!module.storages.empty())
        {
            VkDescriptorPoolSize storagePoolSize;
            storagePoolSize.type            = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            storagePoolSize.descriptorCount = inputImages.size() * module.storages.size();
            poolSizes.push_back(storagePoolSize);
        }

        descriptorPool = createDescriptorPool(pLogicalDevice, poolSizes);
        Logger::debug("created descriptorPool");

        if (!module.storages.empty())
        {
            storageDescriptorSets = allocateAndWriteStorageImageDescriptorSets(
                pLogicalDevice, descriptorPool, storageImageDescriptorSetLayout, storageImageViewVector);
        }

        pipelineLayout = createGraphicsPipelineLayout(
            pLogicalDevice,
            {uniformDescriptorSetLayout, imageSamplerDescriptorSetLayout, storageImageDescriptorSetLayout, pictureDescriptorSetLayout});

        Logger::debug("created Pipeline layout");

        if (bufferSize)
        {
            bufferDescriptorSets.reserve(stagingBuffers.size());
            for (VkBuffer buffer : stagingBuffers)
                bufferDescriptorSets.push_back(
                    writeBufferDescriptorSet(pLogicalDevice, descriptorPool, uniformDescriptorSetLayout, buffer));
        }

        inputDescriptorSets =
            allocateAndWriteImageSamplerDescriptorSets(pLogicalDevice, descriptorPool, imageSamplerDescriptorSetLayout, samplers, imageViewVector);

        if (backBufferWriteCount > 0)
        {
            pictureSampler = createSampler(pLogicalDevice);
            createShaderModule(pLogicalDevice, full_screen_triangle_vert, &pictureVertexModule);
            createShaderModule(pLogicalDevice, picture_frag, &pictureFragmentModule);
        }
        if (backBufferWriteCount > 1)
        {
            textureMemory.push_back(VK_NULL_HANDLE);
            backBufferImages = createImages(pLogicalDevice,
                                            inputImages.size(),
                                            {imageExtent.width, imageExtent.height, 1},
                                            format,
                                            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
                                            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                            textureMemory.back());

            backBufferImageViewsSRGB  = createImageViews(pLogicalDevice, inputOutputFormatSRGB, backBufferImages);
            backBufferImageViewsUNORM = createImageViews(pLogicalDevice, inputOutputFormatUNORM, backBufferImages);

            std::replace(imageViewVector.begin(), imageViewVector.end(), inputImageViewsSRGB, backBufferImageViewsSRGB);
            std::replace(imageViewVector.begin(), imageViewVector.end(), inputImageViewsUNORM, backBufferImageViewsUNORM);

            backBufferDescriptorSets = allocateAndWriteImageSamplerDescriptorSets(
                pLogicalDevice, descriptorPool, imageSamplerDescriptorSetLayout, samplers, imageViewVector);
        }
        if (backBufferWriteCount > 2)
        {
            std::replace(imageViewVector.begin(), imageViewVector.end(), backBufferImageViewsSRGB, outputImageViewsSRGB);
            std::replace(imageViewVector.begin(), imageViewVector.end(), backBufferImageViewsUNORM, outputImageViewsUNORM);
            outputDescriptorSets = allocateAndWriteImageSamplerDescriptorSets(
                pLogicalDevice, descriptorPool, imageSamplerDescriptorSetLayout, samplers, imageViewVector);
        }

        Logger::debug("after writing ImageSamplerDescriptorSets");

        bool firstTimeStencilAccess = true;

        std::vector<VkSpecializationMapEntry> specMapEntrys;
        std::vector<char>                     specData;

        std::string prevSpecName;
        int vectorComponentIndex = 0;

        for (uint32_t specId = 0, offset = 0; auto &opt : module.spec_constants)
        {
            if (!opt.name.empty())
            {
                if (opt.name == prevSpecName)
                {
                    vectorComponentIndex++;
                }
                else
                {
                    vectorComponentIndex = 0;
                    prevSpecName = opt.name;
                }

                EffectParam* param = pEffectRegistry->getParameter(effectName, opt.name);
                if (!param)
                {
                    specId++;
                    continue;
                }

                std::variant<int32_t, uint32_t, float> convertedValue;
                offset = static_cast<uint32_t>(specData.size());

                switch (opt.type.base)
                {
                    case reshadefx::type::t_bool:
                        if (auto* bp = dynamic_cast<BoolParam*>(param))
                        {
                            convertedValue = (int32_t)(bp->value ? 1 : 0);
                            specData.resize(offset + sizeof(VkBool32));
                            std::memcpy(specData.data() + offset, &convertedValue, sizeof(VkBool32));
                            specMapEntrys.push_back({specId, offset, sizeof(VkBool32)});
                        }
                        break;
                    case reshadefx::type::t_int:
                        if (auto* ivp = dynamic_cast<IntVecParam*>(param))
                        {
                            if (vectorComponentIndex < static_cast<int>(ivp->componentCount))
                            {
                                convertedValue = ivp->value[vectorComponentIndex];
                                specData.resize(offset + sizeof(int32_t));
                                std::memcpy(specData.data() + offset, &convertedValue, sizeof(int32_t));
                                specMapEntrys.push_back({specId, offset, sizeof(int32_t)});
                            }
                        }
                        else if (auto* ip = dynamic_cast<IntParam*>(param))
                        {
                            convertedValue = ip->value;
                            specData.resize(offset + sizeof(int32_t));
                            std::memcpy(specData.data() + offset, &convertedValue, sizeof(int32_t));
                            specMapEntrys.push_back({specId, offset, sizeof(int32_t)});
                        }
                        break;
                    case reshadefx::type::t_uint:
                        if (auto* uvp = dynamic_cast<UintVecParam*>(param))
                        {
                            if (vectorComponentIndex < static_cast<int>(uvp->componentCount))
                            {
                                convertedValue = uvp->value[vectorComponentIndex];
                                specData.resize(offset + sizeof(uint32_t));
                                std::memcpy(specData.data() + offset, &convertedValue, sizeof(uint32_t));
                                specMapEntrys.push_back({specId, offset, sizeof(uint32_t)});
                            }
                        }
                        else if (auto* up = dynamic_cast<UintParam*>(param))
                        {
                            convertedValue = up->value;
                            specData.resize(offset + sizeof(uint32_t));
                            std::memcpy(specData.data() + offset, &convertedValue, sizeof(uint32_t));
                            specMapEntrys.push_back({specId, offset, sizeof(uint32_t)});
                        }
                        else if (auto* ip = dynamic_cast<IntParam*>(param))
                        {
                            convertedValue = static_cast<uint32_t>(ip->value);
                            specData.resize(offset + sizeof(uint32_t));
                            std::memcpy(specData.data() + offset, &convertedValue, sizeof(uint32_t));
                            specMapEntrys.push_back({specId, offset, sizeof(uint32_t)});
                        }
                        break;
                    case reshadefx::type::t_float:
                        if (auto* fvp = dynamic_cast<FloatVecParam*>(param))
                        {
                            if (vectorComponentIndex < static_cast<int>(fvp->componentCount))
                            {
                                convertedValue = fvp->value[vectorComponentIndex];
                                specData.resize(offset + sizeof(float));
                                std::memcpy(specData.data() + offset, &convertedValue, sizeof(float));
                                specMapEntrys.push_back({specId, offset, sizeof(float)});
                            }
                        }
                        else if (auto* fp = dynamic_cast<FloatParam*>(param))
                        {
                            convertedValue = fp->value;
                            specData.resize(offset + sizeof(float));
                            std::memcpy(specData.data() + offset, &convertedValue, sizeof(float));
                            specMapEntrys.push_back({specId, offset, sizeof(float)});
                        }
                        break;
                    default:
                        break;
                }
            }
            specId++;
        }

        VkSpecializationInfo specializationInfo;
        if (specMapEntrys.size() > 0)
        {
            specializationInfo = {.mapEntryCount = static_cast<uint32_t>(specMapEntrys.size()),
                                  .pMapEntries   = specMapEntrys.data(),
                                  .dataSize      = specData.size(),
                                  .pData         = specData.data()};
        }

        const std::vector<VkImageView>* pictureViewsSRGB  = &inputImageViewsSRGB;
        const std::vector<VkImageView>* pictureViewsUNORM = &inputImageViewsUNORM;

        for (bool outputToBackBuffer = backBufferWriteCount % 2 == 0; auto& pass : module.techniques[techniqueIndex].passes)
        {
            PictureDraw& pictureDraw = pictureDraws.emplace_back();
            if (!pass.cs_entry_point.empty())
            {
                if (const std::string problem = dispatchLimitProblem(
                        pLogicalDevice->limits, {pass.viewport_width, pass.viewport_height, pass.viewport_dispatch_z});
                    !problem.empty())
                    throw DeviceRefusal(effectName + " is left out on this GPU: its compute pass " + pass.cs_entry_point + " " + problem);

                VkPipelineShaderStageCreateInfo shaderStageCreateInfoComp;
                shaderStageCreateInfoComp.sType               = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
                shaderStageCreateInfoComp.pNext               = nullptr;
                shaderStageCreateInfoComp.flags               = 0;
                shaderStageCreateInfoComp.stage               = VK_SHADER_STAGE_COMPUTE_BIT;
                shaderStageCreateInfoComp.module              = shaderModuleFor(pass.cs_entry_point);
                shaderStageCreateInfoComp.pName               = pass.cs_entry_point.c_str();
                shaderStageCreateInfoComp.pSpecializationInfo = (specMapEntrys.size() > 0) ? &specializationInfo : nullptr;

                VkComputePipelineCreateInfo computePipelineCreateInfo;
                computePipelineCreateInfo.sType              = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
                computePipelineCreateInfo.pNext              = nullptr;
                computePipelineCreateInfo.flags              = 0;
                computePipelineCreateInfo.stage              = shaderStageCreateInfoComp;
                computePipelineCreateInfo.layout             = pipelineLayout;
                computePipelineCreateInfo.basePipelineHandle = VK_NULL_HANDLE;
                computePipelineCreateInfo.basePipelineIndex  = -1;

                VkPipeline computePipeline;
                VkResult   computeResult = pLogicalDevice->vkd.CreateComputePipelines(
                    pLogicalDevice->device, VK_NULL_HANDLE, 1, &computePipelineCreateInfo, nullptr, &computePipeline);
                ASSERT_VULKAN(computeResult);

                graphicsPipelines.push_back(computePipeline);
                renderPasses.push_back(VK_NULL_HANDLE);
                renderPassBeginInfos.push_back({});
                framebuffers.push_back(std::vector<VkFramebuffer>(inputImages.size(), VK_NULL_HANDLE));
                renderTargets.push_back({});
                switchSamplers.push_back(false);

                Logger::debug("compute entry: " + pass.cs_entry_point);
                continue;
            }

            pictureDraw.when = pictureUnder(pass, pixelShadersMarkedByDepth.contains(pass.ps_entry_point));

            std::vector<VkAttachmentReference>               attachmentReferences;
            std::vector<VkAttachmentDescription>             attachmentDescriptions;
            std::vector<VkPipelineColorBlendAttachmentState> attachmentBlendStates;
            std::vector<std::vector<VkImageView>>            attachmentImageViews;
            std::vector<std::string>                         currentRenderTargets;

            for (int i = 0; i < 8; i++)
            {
                std::string target = pass.render_target_names[i];
                Logger::debug("render target:" + target);

                VkAttachmentDescription attachmentDescription;
                attachmentDescription.flags   = 0;
                attachmentDescription.format  = pass.srgb_write_enable ? textureFormatsSRGB[target] : textureFormatsUNORM[target];
                attachmentDescription.samples = VK_SAMPLE_COUNT_1_BIT;
                attachmentDescription.loadOp  = pass.clear_render_targets ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;

                attachmentDescription.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
                attachmentDescription.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                attachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                attachmentDescription.initialLayout  = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                attachmentDescription.finalLayout    = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

                if (target == "" && i == 0)
                {
                    attachmentDescription.format        = pass.srgb_write_enable ? inputOutputFormatSRGB : inputOutputFormatUNORM;
                    if (pictureDraw.when != PictureUnderPass::notNeeded)
                        attachmentDescription.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                }
                else if (target == "")
                {
                    break;
                }

                attachmentDescriptions.push_back(attachmentDescription);

                VkAttachmentReference attachmentReference;
                attachmentReference.attachment = i;
                attachmentReference.layout     = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

                attachmentReferences.push_back(attachmentReference);

                const int                           blended = pLogicalDevice->supportsIndependentBlend ? i : 0;
                VkPipelineColorBlendAttachmentState colorBlendAttachment;
                colorBlendAttachment.blendEnable         = pass.blend_enable[blended];
                colorBlendAttachment.srcColorBlendFactor = convertReshadeBlendFactor(pass.source_color_blend_factor[blended]);
                colorBlendAttachment.dstColorBlendFactor = convertReshadeBlendFactor(pass.dest_color_blend_factor[blended]);
                colorBlendAttachment.colorBlendOp        = convertReshadeBlendOp(pass.color_blend_op[blended]);
                colorBlendAttachment.srcAlphaBlendFactor = convertReshadeBlendFactor(pass.source_alpha_blend_factor[blended]);
                colorBlendAttachment.dstAlphaBlendFactor = convertReshadeBlendFactor(pass.dest_alpha_blend_factor[blended]);
                colorBlendAttachment.alphaBlendOp        = convertReshadeBlendOp(pass.alpha_blend_op[blended]);
                colorBlendAttachment.colorWriteMask      = pass.render_target_write_mask[blended] & 0xF;

                attachmentBlendStates.push_back(colorBlendAttachment);

                attachmentImageViews.push_back(pass.srgb_write_enable ? renderImageViewsSRGB[target] : renderImageViewsUNORM[target]);
                if (target == "")
                    break;
                currentRenderTargets.push_back(target);
            }

            renderTargets.push_back(currentRenderTargets);

            VkRect2D scissor;
            scissor.offset        = {0, 0};
            const bool backBufferPass = writesReshadeBackBuffer(pass);
            scissor.extent.width  = !backBufferPass && pass.viewport_width ? pass.viewport_width : imageExtent.width;
            scissor.extent.height = !backBufferPass && pass.viewport_height ? pass.viewport_height : imageExtent.height;

            Logger::debug(std::to_string(scissor.extent.width) + " x " + std::to_string(scissor.extent.height));

            VkViewport viewport;
            viewport.x        = 0.0f;
            viewport.y        = 0.0f;
            viewport.width    = static_cast<float>(scissor.extent.width);
            viewport.height   = static_cast<float>(scissor.extent.height);
            const bool marksWhatItDraws = pictureDraw.when == PictureUnderPass::drawnWhereThePassLeftIt;
            viewport.minDepth           = 0.0f;
            viewport.maxDepth           = marksWhatItDraws ? 0.0f : 1.0f;

            uint32_t depthAttachmentCount = 0;

            if (scissor.extent.width == imageExtent.width && scissor.extent.height == imageExtent.height)
            {
                depthAttachmentCount = 1;

                attachmentImageViews.push_back(std::vector<VkImageView>(inputImages.size(), stencilImageView));

                VkAttachmentReference attachmentReference;
                attachmentReference.attachment = attachmentReferences.size();
                attachmentReference.layout     = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

                attachmentReferences.push_back(attachmentReference);

                VkAttachmentDescription attachmentDescription;
                attachmentDescription.flags          = 0;
                attachmentDescription.format         = stencilFormat;
                attachmentDescription.samples        = VK_SAMPLE_COUNT_1_BIT;
                attachmentDescription.loadOp =
                    pictureDraw.when == PictureUnderPass::notNeeded ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_CLEAR;
                attachmentDescription.storeOp        = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                attachmentDescription.stencilLoadOp  = firstTimeStencilAccess ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
                attachmentDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
                attachmentDescription.initialLayout  = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                attachmentDescription.finalLayout    = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

                firstTimeStencilAccess = false;

                attachmentDescriptions.push_back(attachmentDescription);
            }


            VkSubpassDescription subpassDescription;
            subpassDescription.flags                   = 0;
            subpassDescription.pipelineBindPoint       = VK_PIPELINE_BIND_POINT_GRAPHICS;
            subpassDescription.inputAttachmentCount    = 0;
            subpassDescription.pInputAttachments       = nullptr;
            subpassDescription.colorAttachmentCount    = attachmentReferences.size() - depthAttachmentCount;
            subpassDescription.pColorAttachments       = attachmentReferences.data();
            subpassDescription.pResolveAttachments     = nullptr;
            subpassDescription.pDepthStencilAttachment = depthAttachmentCount ? &attachmentReferences.back() : nullptr;
            subpassDescription.preserveAttachmentCount = 0;
            subpassDescription.pPreserveAttachments    = nullptr;

            VkSubpassDependency subpassDependencies[2];
            subpassDependencies[0].srcSubpass      = VK_SUBPASS_EXTERNAL;
            subpassDependencies[0].dstSubpass      = 0;
            subpassDependencies[0].srcStageMask    = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            subpassDependencies[0].dstStageMask    = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT
                                                  | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            subpassDependencies[0].srcAccessMask   = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            subpassDependencies[0].dstAccessMask   = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
                                                   | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            subpassDependencies[0].dependencyFlags = 0;

            subpassDependencies[1].srcSubpass      = 0;
            subpassDependencies[1].dstSubpass      = VK_SUBPASS_EXTERNAL;
            subpassDependencies[1].srcStageMask    = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            subpassDependencies[1].dstStageMask =
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
            subpassDependencies[1].srcAccessMask   = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            subpassDependencies[1].dstAccessMask   = VK_ACCESS_SHADER_READ_BIT;
            subpassDependencies[1].dependencyFlags = 0;

            VkRenderPassCreateInfo renderPassCreateInfo;
            renderPassCreateInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            renderPassCreateInfo.pNext           = nullptr;
            renderPassCreateInfo.flags           = 0;
            renderPassCreateInfo.attachmentCount = attachmentDescriptions.size();
            renderPassCreateInfo.pAttachments    = attachmentDescriptions.data();
            renderPassCreateInfo.subpassCount    = 1;
            renderPassCreateInfo.pSubpasses      = &subpassDescription;
            renderPassCreateInfo.dependencyCount = 2;
            renderPassCreateInfo.pDependencies   = subpassDependencies;

            VkRenderPass renderPass;
            VkResult     result = pLogicalDevice->vkd.CreateRenderPass(pLogicalDevice->device, &renderPassCreateInfo, nullptr, &renderPass);
            ASSERT_VULKAN(result);
            renderPasses.push_back(renderPass);

            VkRenderPassBeginInfo renderPassBeginInfo;
            renderPassBeginInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            renderPassBeginInfo.pNext           = nullptr;
            renderPassBeginInfo.renderPass      = renderPass;
            renderPassBeginInfo.framebuffer     = VK_NULL_HANDLE;
            renderPassBeginInfo.renderArea      = scissor;
            renderPassBeginInfo.clearValueCount = attachmentDescriptions.size();
            renderPassClearValues.emplace_back(attachmentDescriptions.size());
            if (depthAttachmentCount)
                renderPassClearValues.back().back().depthStencil = {1.0f, 0};
            renderPassBeginInfo.pClearValues    = renderPassClearValues.back().data();

            renderPassBeginInfos.push_back(renderPassBeginInfo);


            if (writesReshadeBackBuffer(pass))
            {
                std::vector<VkImageView> backBufferImageViews = pass.srgb_write_enable ? backBufferImageViewsSRGB : backBufferImageViewsUNORM;
                std::vector<VkImageView> outputImageViews     = pass.srgb_write_enable ? outputImageViewsSRGB : outputImageViewsUNORM;
                framebuffers.push_back(createFramebuffers(
                    pLogicalDevice,
                    renderPass,
                    imageExtent,
                    {outputToBackBuffer ? backBufferImageViews : outputImageViews, std::vector<VkImageView>(inputImages.size(), stencilImageView)}));
                switchSamplers.push_back(true);

                if (pictureDraw.when != PictureUnderPass::notNeeded)
                {
                    VkPipeline& picturePipeline = pass.srgb_write_enable ? picturePipelineSRGB : picturePipelineUNORM;
                    if (picturePipeline == VK_NULL_HANDLE)
                        picturePipeline = createPicturePipeline(renderPass);
                    pictureDraw.pipeline = picturePipeline;
                    pictureDraw.picture  = allocateAndWriteImageSamplerDescriptorSets(pLogicalDevice, descriptorPool, pictureDescriptorSetLayout,
                        {pictureSampler}, {pass.srgb_write_enable ? *pictureViewsSRGB : *pictureViewsUNORM});
                }
                pictureViewsSRGB   = outputToBackBuffer ? &backBufferImageViewsSRGB : &outputImageViewsSRGB;
                pictureViewsUNORM  = outputToBackBuffer ? &backBufferImageViewsUNORM : &outputImageViewsUNORM;
                outputToBackBuffer = !outputToBackBuffer;
            }
            else
            {
                framebuffers.push_back(createFramebuffers(pLogicalDevice, renderPass, scissor.extent, attachmentImageViews));
                switchSamplers.push_back(false);
            }



            VkPipelineShaderStageCreateInfo shaderStageCreateInfoVert;
            shaderStageCreateInfoVert.sType               = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            shaderStageCreateInfoVert.pNext               = nullptr;
            shaderStageCreateInfoVert.flags               = 0;
            shaderStageCreateInfoVert.stage               = VK_SHADER_STAGE_VERTEX_BIT;
            shaderStageCreateInfoVert.module              = shaderModuleFor(pass.vs_entry_point);
            shaderStageCreateInfoVert.pName               = pass.vs_entry_point.c_str();
            shaderStageCreateInfoVert.pSpecializationInfo = (specMapEntrys.size() > 0) ? &specializationInfo : nullptr;

            VkPipelineShaderStageCreateInfo shaderStageCreateInfoFrag;
            shaderStageCreateInfoFrag.sType               = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            shaderStageCreateInfoFrag.pNext               = nullptr;
            shaderStageCreateInfoFrag.flags               = 0;
            shaderStageCreateInfoFrag.stage               = VK_SHADER_STAGE_FRAGMENT_BIT;
            shaderStageCreateInfoFrag.module              = shaderModuleFor(pass.ps_entry_point);
            shaderStageCreateInfoFrag.pName               = pass.ps_entry_point.c_str();
            shaderStageCreateInfoFrag.pSpecializationInfo = (specMapEntrys.size() > 0) ? &specializationInfo : nullptr;

            VkPipelineShaderStageCreateInfo shaderStages[] = {shaderStageCreateInfoVert, shaderStageCreateInfoFrag};

            VkPipelineVertexInputStateCreateInfo vertexInputCreateInfo;
            vertexInputCreateInfo.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            vertexInputCreateInfo.pNext                           = nullptr;
            vertexInputCreateInfo.flags                           = 0;
            vertexInputCreateInfo.vertexBindingDescriptionCount   = 0;
            vertexInputCreateInfo.pVertexBindingDescriptions      = nullptr;
            vertexInputCreateInfo.vertexAttributeDescriptionCount = 0;
            vertexInputCreateInfo.pVertexAttributeDescriptions    = nullptr;

            VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

            switch (pass.topology)
            {
                case reshadefx::effect::primitive_topology::point_list: topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST; break;
                case reshadefx::effect::primitive_topology::line_list: topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST; break;
                case reshadefx::effect::primitive_topology::line_strip: topology = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP; break;
                case reshadefx::effect::primitive_topology::triangle_list: topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; break;
                case reshadefx::effect::primitive_topology::triangle_strip: topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; break;
                default: Logger::err("unsupported primitiv type" + convertToString((uint8_t) pass.topology)); break;
            }

            VkPipelineInputAssemblyStateCreateInfo inputAssemblyCreateInfo;
            inputAssemblyCreateInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            inputAssemblyCreateInfo.pNext                  = nullptr;
            inputAssemblyCreateInfo.flags                  = 0;
            inputAssemblyCreateInfo.topology               = topology;
            inputAssemblyCreateInfo.primitiveRestartEnable = VK_FALSE;

            VkPipelineViewportStateCreateInfo viewportStateCreateInfo;
            viewportStateCreateInfo.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            viewportStateCreateInfo.pNext         = nullptr;
            viewportStateCreateInfo.flags         = 0;
            viewportStateCreateInfo.viewportCount = 1;
            viewportStateCreateInfo.pViewports    = &viewport;
            viewportStateCreateInfo.scissorCount  = 1;
            viewportStateCreateInfo.pScissors     = &scissor;

            VkPipelineRasterizationStateCreateInfo rasterizationCreateInfo;
            rasterizationCreateInfo.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterizationCreateInfo.pNext                   = nullptr;
            rasterizationCreateInfo.flags                   = 0;
            rasterizationCreateInfo.depthClampEnable        = VK_FALSE;
            rasterizationCreateInfo.rasterizerDiscardEnable = VK_FALSE;
            rasterizationCreateInfo.polygonMode             = VK_POLYGON_MODE_FILL;
            rasterizationCreateInfo.cullMode                = VK_CULL_MODE_NONE;
            rasterizationCreateInfo.frontFace               = VK_FRONT_FACE_COUNTER_CLOCKWISE;
            rasterizationCreateInfo.depthBiasEnable         = VK_FALSE;
            rasterizationCreateInfo.depthBiasConstantFactor = 0.0f;
            rasterizationCreateInfo.depthBiasClamp          = 0.0f;
            rasterizationCreateInfo.depthBiasSlopeFactor    = 0.0f;
            rasterizationCreateInfo.lineWidth               = 1.0f;

            VkPipelineMultisampleStateCreateInfo multisampleCreateInfo;
            multisampleCreateInfo.sType                 = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            multisampleCreateInfo.pNext                 = nullptr;
            multisampleCreateInfo.flags                 = 0;
            multisampleCreateInfo.rasterizationSamples  = VK_SAMPLE_COUNT_1_BIT;
            multisampleCreateInfo.sampleShadingEnable   = VK_FALSE;
            multisampleCreateInfo.minSampleShading      = 1.0f;
            multisampleCreateInfo.pSampleMask           = nullptr;
            multisampleCreateInfo.alphaToCoverageEnable = VK_FALSE;
            multisampleCreateInfo.alphaToOneEnable      = VK_FALSE;

            VkPipelineColorBlendStateCreateInfo colorBlendCreateInfo;
            colorBlendCreateInfo.sType             = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            colorBlendCreateInfo.pNext             = nullptr;
            colorBlendCreateInfo.flags             = 0;
            colorBlendCreateInfo.logicOpEnable     = VK_FALSE;
            colorBlendCreateInfo.logicOp           = VK_LOGIC_OP_NO_OP;
            colorBlendCreateInfo.attachmentCount   = attachmentBlendStates.size();
            colorBlendCreateInfo.pAttachments      = attachmentBlendStates.data();
            colorBlendCreateInfo.blendConstants[0] = 0.0f;
            colorBlendCreateInfo.blendConstants[1] = 0.0f;
            colorBlendCreateInfo.blendConstants[2] = 0.0f;
            colorBlendCreateInfo.blendConstants[3] = 0.0f;

            VkPipelineDynamicStateCreateInfo dynamicStateCreateInfo;
            dynamicStateCreateInfo.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
            dynamicStateCreateInfo.pNext             = nullptr;
            dynamicStateCreateInfo.flags             = 0;
            dynamicStateCreateInfo.dynamicStateCount = 0;
            dynamicStateCreateInfo.pDynamicStates    = nullptr;

            VkPipelineDepthStencilStateCreateInfo depthStencilStateCreateInfo = {};

            depthStencilStateCreateInfo.sType                 = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencilStateCreateInfo.pNext                 = nullptr;
            depthStencilStateCreateInfo.depthTestEnable       = marksWhatItDraws;
            depthStencilStateCreateInfo.depthWriteEnable      = marksWhatItDraws;
            depthStencilStateCreateInfo.depthCompareOp        = VK_COMPARE_OP_ALWAYS;
            depthStencilStateCreateInfo.depthBoundsTestEnable = VK_FALSE;
            depthStencilStateCreateInfo.stencilTestEnable     = pass.stencil_enable;
            depthStencilStateCreateInfo.front.failOp          = convertReshadeStencilOp(pass.stencil_fail_op);
            depthStencilStateCreateInfo.front.passOp          = convertReshadeStencilOp(pass.stencil_pass_op);
            depthStencilStateCreateInfo.front.depthFailOp     = convertReshadeStencilOp(pass.stencil_depth_fail_op);
            depthStencilStateCreateInfo.front.compareOp       = convertReshadeCompareOp(pass.stencil_comparison_func);
            depthStencilStateCreateInfo.front.compareMask     = pass.stencil_read_mask;
            depthStencilStateCreateInfo.front.writeMask       = pass.stencil_write_mask;
            depthStencilStateCreateInfo.front.reference       = pass.stencil_reference_value;
            depthStencilStateCreateInfo.back                  = depthStencilStateCreateInfo.front;
            depthStencilStateCreateInfo.minDepthBounds        = 0.0f;
            depthStencilStateCreateInfo.maxDepthBounds        = 1.0f;

            VkGraphicsPipelineCreateInfo pipelineCreateInfo;
            pipelineCreateInfo.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            pipelineCreateInfo.pNext               = nullptr;
            pipelineCreateInfo.flags               = 0;
            pipelineCreateInfo.stageCount          = 2;
            pipelineCreateInfo.pStages             = shaderStages;
            pipelineCreateInfo.pVertexInputState   = &vertexInputCreateInfo;
            pipelineCreateInfo.pInputAssemblyState = &inputAssemblyCreateInfo;
            pipelineCreateInfo.pTessellationState  = nullptr;
            pipelineCreateInfo.pViewportState      = &viewportStateCreateInfo;
            pipelineCreateInfo.pRasterizationState = &rasterizationCreateInfo;
            pipelineCreateInfo.pMultisampleState   = &multisampleCreateInfo;
            pipelineCreateInfo.pDepthStencilState  = &depthStencilStateCreateInfo;
            pipelineCreateInfo.pColorBlendState    = &colorBlendCreateInfo;
            pipelineCreateInfo.pDynamicState       = &dynamicStateCreateInfo;
            pipelineCreateInfo.layout              = pipelineLayout;
            pipelineCreateInfo.renderPass          = renderPass;
            pipelineCreateInfo.subpass             = 0;
            pipelineCreateInfo.basePipelineHandle  = VK_NULL_HANDLE;
            pipelineCreateInfo.basePipelineIndex   = -1;

            VkPipeline pipeline;
            result = pLogicalDevice->vkd.CreateGraphicsPipelines(pLogicalDevice->device, VK_NULL_HANDLE, 1, &pipelineCreateInfo, nullptr, &pipeline);
            ASSERT_VULKAN(result);

            graphicsPipelines.push_back(pipeline);

            Logger::debug("vertex   entry: " + pass.vs_entry_point);
            Logger::debug("fragment entry: " + pass.ps_entry_point);
        }
        Logger::debug("finished creating Reshade effect");
    }

    VkPipeline ReshadeEffect::createPicturePipeline(VkRenderPass renderPass)
    {
        VkPipelineDepthStencilStateCreateInfo whereNothingWasDrawn = {};
        whereNothingWasDrawn.sType                                 = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        whereNothingWasDrawn.depthTestEnable                       = VK_TRUE;
        whereNothingWasDrawn.depthWriteEnable                      = VK_FALSE;
        whereNothingWasDrawn.depthCompareOp                        = VK_COMPARE_OP_LESS;
        whereNothingWasDrawn.maxDepthBounds                        = 1.0f;
        return createGraphicsPipeline(pLogicalDevice, pictureVertexModule, nullptr, "main", pictureFragmentModule, nullptr, "main", imageExtent,
                                      renderPass, pipelineLayout, false, &whereNothingWasDrawn);
    }

    void ReshadeEffect::updateEffect(uint32_t imageIndex, const ReshadeFrame& frame)
    {
        if (imageIndex >= stagingBuffersMapped.size())
            return;

        for (auto& uniform : uniforms)
            uniform->update(stagingBuffersMapped[imageIndex], bufferSize, frame);
    }

    void ReshadeEffect::useDepthImage(VkImageView depthImageView)
    {
        bool hasDepth = (depthImageView != VK_NULL_HANDLE);
        for (auto& uniform : uniforms)
        {
            auto* depthUniform = dynamic_cast<DepthUniform*>(uniform.get());
            if (depthUniform)
                depthUniform->setDepthAvailable(hasDepth);
        }

        std::vector<std::string> depthTextureNames;

        for (auto& texture : module.textures)
        {
            if (texture.semantic == "DEPTH")
            {
                depthTextureNames.push_back(texture.unique_name);
            }
        }

        for (size_t i = 0; i < module.samplers.size(); i++)
        {
            reshadefx::effect::sampler info = module.samplers[i];
            for (auto& name : depthTextureNames)
            {
                if (info.texture_name == name)
                {
                    for (uint32_t j = 0; j < inputImages.size(); j++)
                    {
                        VkDescriptorImageInfo imageInfo;
                        imageInfo.sampler = samplers[i];
                        imageInfo.imageView   = depthImageView ? depthImageView : inputImageViewsUNORM[j];
                        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

                        VkWriteDescriptorSet writeDescriptorSet = {};

                        writeDescriptorSet.sType            = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                        writeDescriptorSet.pNext            = nullptr;
                        writeDescriptorSet.dstSet           = inputDescriptorSets[j];
                        writeDescriptorSet.dstBinding       = i;
                        writeDescriptorSet.dstArrayElement  = 0;
                        writeDescriptorSet.descriptorCount  = 1;
                        writeDescriptorSet.descriptorType   = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                        writeDescriptorSet.pImageInfo       = &imageInfo;
                        writeDescriptorSet.pBufferInfo      = nullptr;
                        writeDescriptorSet.pTexelBufferView = nullptr;

                        pLogicalDevice->vkd.UpdateDescriptorSets(pLogicalDevice->device, 1, &writeDescriptorSet, 0, nullptr);
                        if (backBufferWriteCount > 1)
                        {
                            writeDescriptorSet.dstSet = backBufferDescriptorSets[j];
                            pLogicalDevice->vkd.UpdateDescriptorSets(pLogicalDevice->device, 1, &writeDescriptorSet, 0, nullptr);
                        }
                        if (backBufferWriteCount > 2)
                        {
                            writeDescriptorSet.dstSet = outputDescriptorSets[j];
                            pLogicalDevice->vkd.UpdateDescriptorSets(pLogicalDevice->device, 1, &writeDescriptorSet, 0, nullptr);
                        }
                    }
                    break;
                }
            }
        }
    }
    void ReshadeEffect::applyEffect(uint32_t imageIndex, VkCommandBuffer commandBuffer)
    {
        VkImageMemoryBarrier memoryBarrier;
        memoryBarrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        memoryBarrier.pNext               = nullptr;
        memoryBarrier.srcAccessMask       = VK_ACCESS_MEMORY_WRITE_BIT;
        memoryBarrier.dstAccessMask       = VK_ACCESS_SHADER_READ_BIT;
        memoryBarrier.oldLayout           = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        memoryBarrier.newLayout           = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        memoryBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        memoryBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        memoryBarrier.image               = inputImages[imageIndex];

        memoryBarrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        memoryBarrier.subresourceRange.baseMipLevel   = 0;
        memoryBarrier.subresourceRange.levelCount     = 1;
        memoryBarrier.subresourceRange.baseArrayLayer = 0;
        memoryBarrier.subresourceRange.layerCount     = 1;

        VkImageMemoryBarrier secondBarrier;
        secondBarrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        secondBarrier.pNext               = nullptr;
        secondBarrier.srcAccessMask       = VK_ACCESS_SHADER_READ_BIT;
        secondBarrier.dstAccessMask       = 0;
        secondBarrier.oldLayout           = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        secondBarrier.newLayout           = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        secondBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        secondBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        secondBarrier.image               = inputImages[imageIndex];

        secondBarrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        secondBarrier.subresourceRange.baseMipLevel   = 0;
        secondBarrier.subresourceRange.levelCount     = 1;
        secondBarrier.subresourceRange.baseArrayLayer = 0;
        secondBarrier.subresourceRange.layerCount     = 1;

        pLogicalDevice->vkd.CmdPipelineBarrier(
            commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &memoryBarrier);
        memoryBarrier.image     = outputImages[imageIndex];
        memoryBarrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        memoryBarrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        pLogicalDevice->vkd.CmdPipelineBarrier(
            commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &memoryBarrier);
        if (backBufferWriteCount > 1)
        {
            memoryBarrier.image = backBufferImages[imageIndex];
            pLogicalDevice->vkd.CmdPipelineBarrier(commandBuffer,
                                                   VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                                                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                                   0,
                                                   0,
                                                   nullptr,
                                                   0,
                                                   nullptr,
                                                   1,
                                                   &memoryBarrier);
        }

        memoryBarrier.image                       = stencilImage;
        memoryBarrier.srcAccessMask               = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        memoryBarrier.dstAccessMask               = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        memoryBarrier.oldLayout                   = VK_IMAGE_LAYOUT_UNDEFINED;
        memoryBarrier.newLayout                   = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        memoryBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_STENCIL_BIT | VK_IMAGE_ASPECT_DEPTH_BIT;

        pLogicalDevice->vkd.CmdPipelineBarrier(commandBuffer,
                                               VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                                               VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
                                               0,
                                               0,
                                               nullptr,
                                               0,
                                               nullptr,
                                               1,
                                               &memoryBarrier);


        const auto bindSetIfAllocated = [&](VkPipelineBindPoint bindPoint, uint32_t firstSet, const std::vector<VkDescriptorSet>& sets) {
            if (imageIndex < sets.size())
                pLogicalDevice->vkd.CmdBindDescriptorSets(
                    commandBuffer, bindPoint, pipelineLayout, firstSet, 1, &sets[imageIndex], 0, nullptr);
        };

        bindSetIfAllocated(VK_PIPELINE_BIND_POINT_GRAPHICS, 1, inputDescriptorSets);

        if (bufferSize)
        {
            bindSetIfAllocated(VK_PIPELINE_BIND_POINT_GRAPHICS, 0, bufferDescriptorSets);
        }

        bool backBufferNext = backBufferWriteCount % 2 == 0;
        const std::vector<VkDescriptorSet>* currentColorSets = &inputDescriptorSets;
        for (size_t i = 0; i < graphicsPipelines.size(); i++)
        {
            const auto& passInfo = module.techniques[techniqueIndex].passes[i];

            if (!passInfo.cs_entry_point.empty())
            {
                std::vector<VkImageMemoryBarrier> storageBarriers;
                for (const auto& storageTextureName : storageTextureNames)
                {
                    VkImageMemoryBarrier storageBarrier   = {};
                    storageBarrier.sType                  = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                    storageBarrier.pNext                  = nullptr;
                    storageBarrier.srcAccessMask          = VK_ACCESS_SHADER_READ_BIT;
                    storageBarrier.dstAccessMask          = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
                    storageBarrier.oldLayout              = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                    storageBarrier.newLayout              = VK_IMAGE_LAYOUT_GENERAL;
                    storageBarrier.srcQueueFamilyIndex    = VK_QUEUE_FAMILY_IGNORED;
                    storageBarrier.dstQueueFamilyIndex    = VK_QUEUE_FAMILY_IGNORED;
                    storageBarrier.image                  = textureImages[storageTextureName][0];
                    storageBarrier.subresourceRange       = {VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1};
                    storageBarriers.push_back(storageBarrier);
                }

                pLogicalDevice->vkd.CmdPipelineBarrier(commandBuffer,
                                                       VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                                       0,
                                                       0,
                                                       nullptr,
                                                       0,
                                                       nullptr,
                                                       storageBarriers.size(),
                                                       storageBarriers.data());

                pLogicalDevice->vkd.CmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, graphicsPipelines[i]);

                bindSetIfAllocated(VK_PIPELINE_BIND_POINT_COMPUTE, 1, *currentColorSets);

                if (bufferSize)
                {
                    bindSetIfAllocated(VK_PIPELINE_BIND_POINT_COMPUTE, 0, bufferDescriptorSets);
                }

                bindSetIfAllocated(VK_PIPELINE_BIND_POINT_COMPUTE, 2, storageDescriptorSets);

                pLogicalDevice->vkd.CmdDispatch(commandBuffer, passInfo.viewport_width, passInfo.viewport_height, passInfo.viewport_dispatch_z);

                for (auto& storageBarrier : storageBarriers)
                {
                    storageBarrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
                    storageBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
                    storageBarrier.oldLayout     = VK_IMAGE_LAYOUT_GENERAL;
                    storageBarrier.newLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                }

                pLogicalDevice->vkd.CmdPipelineBarrier(commandBuffer,
                                                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                                       VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                                       0,
                                                       0,
                                                       nullptr,
                                                       0,
                                                       nullptr,
                                                       storageBarriers.size(),
                                                       storageBarriers.data());
                continue;
            }

            renderPassBeginInfos[i].framebuffer = framebuffers[i][imageIndex];

            pLogicalDevice->vkd.CmdBeginRenderPass(commandBuffer, &renderPassBeginInfos[i], VK_SUBPASS_CONTENTS_INLINE);

            const PictureDraw& pictureDraw = pictureDraws[i];
            const auto         drawPicture = [&] {
                pLogicalDevice->vkd.CmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pictureDraw.pipeline);
                bindSetIfAllocated(VK_PIPELINE_BIND_POINT_GRAPHICS, 3, pictureDraw.picture);
                pLogicalDevice->vkd.CmdDraw(commandBuffer, 3, 1, 0, 0);
            };

            if (pictureDraw.when == PictureUnderPass::drawnFirst)
                drawPicture();

            pLogicalDevice->vkd.CmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipelines[i]);

            pLogicalDevice->vkd.CmdDraw(commandBuffer, module.techniques[techniqueIndex].passes[i].num_vertices, 1, 0, 0);

            if (pictureDraw.when == PictureUnderPass::drawnWhereThePassLeftIt)
                drawPicture();

            pLogicalDevice->vkd.CmdEndRenderPass(commandBuffer);

            if (switchSamplers[i] && backBufferWriteCount > 1)
            {
                if (backBufferNext)
                    currentColorSets = &backBufferDescriptorSets;
                else if (backBufferWriteCount > 2)
                    currentColorSets = &outputDescriptorSets;
                bindSetIfAllocated(VK_PIPELINE_BIND_POINT_GRAPHICS, 1, *currentColorSets);
                backBufferNext = !backBufferNext;
            }

            for (auto& renderTarget : renderTargets[i])
            {
                if (module.techniques[techniqueIndex].passes[i].generate_mipmaps)
                    generateMipMaps(
                        pLogicalDevice, commandBuffer, textureImages[renderTarget][0], textureExtents[renderTarget], textureMipLevels[renderTarget],
                        textureMipFilters[renderTarget]);
            }
        }
        if (backBufferWriteCount == 0)
        {
            VkImageMemoryBarrier toTransfer[2] = {secondBarrier, secondBarrier};
            toTransfer[0].image         = inputImages[imageIndex];
            toTransfer[0].newLayout     = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            toTransfer[0].srcAccessMask = 0;
            toTransfer[0].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
            toTransfer[1].image         = outputImages[imageIndex];
            toTransfer[1].newLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            toTransfer[1].srcAccessMask = 0;
            toTransfer[1].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            pLogicalDevice->vkd.CmdPipelineBarrier(commandBuffer,
                                                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                                                   0,
                                                   0,
                                                   nullptr,
                                                   0,
                                                   nullptr,
                                                   2,
                                                   toTransfer);

            VkImageCopy wholeFrame                   = {};
            wholeFrame.srcSubresource.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
            wholeFrame.srcSubresource.layerCount     = 1;
            wholeFrame.dstSubresource.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
            wholeFrame.dstSubresource.layerCount     = 1;
            wholeFrame.extent                        = {imageExtent.width, imageExtent.height, 1};
            pLogicalDevice->vkd.CmdCopyImage(commandBuffer,
                                             inputImages[imageIndex],
                                             VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                             outputImages[imageIndex],
                                             VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                             1,
                                             &wholeFrame);

            VkImageMemoryBarrier toShader[2] = {toTransfer[0], toTransfer[1]};
            toShader[0].oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            toShader[0].newLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            toShader[0].srcAccessMask = 0;
            toShader[0].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            toShader[1].oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            toShader[1].newLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            toShader[1].srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            toShader[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            pLogicalDevice->vkd.CmdPipelineBarrier(commandBuffer,
                                                   VK_PIPELINE_STAGE_TRANSFER_BIT,
                                                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                                   0,
                                                   0,
                                                   nullptr,
                                                   0,
                                                   nullptr,
                                                   2,
                                                   toShader);
        }
        pLogicalDevice->vkd.CmdPipelineBarrier(commandBuffer,
                                               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                               0,
                                               0,
                                               nullptr,
                                               0,
                                               nullptr,
                                               1,
                                               &secondBarrier);
        secondBarrier.image = outputImages[imageIndex];
        pLogicalDevice->vkd.CmdPipelineBarrier(commandBuffer,
                                               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                               0,
                                               0,
                                               nullptr,
                                               0,
                                               nullptr,
                                               1,
                                               &secondBarrier);
    }

    ReshadeEffect::~ReshadeEffect()
    {
        destroyResources();
    }

    void ReshadeEffect::destroyResources() noexcept
    {
        if (resourcesDestroyed || pLogicalDevice == nullptr)
            return;
        resourcesDestroyed = true;
        Logger::debug("destroying ReshadeEffect" + convertToString(this));
        for (auto& pipeline : graphicsPipelines)
        {
            pLogicalDevice->vkd.DestroyPipeline(pLogicalDevice->device, pipeline, nullptr);
        }
        for (VkPipeline pipeline : {picturePipelineSRGB, picturePipelineUNORM})
        {
            if (pipeline != VK_NULL_HANDLE)
                pLogicalDevice->vkd.DestroyPipeline(pLogicalDevice->device, pipeline, nullptr);
        }

        for (size_t i = 0; i < stagingBuffers.size(); i++)
        {
            if (stagingBuffers[i] == VK_NULL_HANDLE)
                continue;
            if (i < stagingBuffersMapped.size() && stagingBuffersMapped[i] != nullptr)
                pLogicalDevice->vkd.UnmapMemory(pLogicalDevice->device, stagingBufferMemories[i]);
            if (stagingBufferMemories[i] != VK_NULL_HANDLE)
                freeTrackedMemory(pLogicalDevice, stagingBufferMemories[i], nullptr);
            pLogicalDevice->vkd.DestroyBuffer(pLogicalDevice->device, stagingBuffers[i], nullptr);
        }

        if (pipelineLayout != VK_NULL_HANDLE)
            pLogicalDevice->vkd.DestroyPipelineLayout(pLogicalDevice->device, pipelineLayout, nullptr);
        for (auto& renderPass : renderPasses)
        {
            pLogicalDevice->vkd.DestroyRenderPass(pLogicalDevice->device, renderPass, nullptr);
        }

        for (auto& storageViews : storageImageViewVector)
        {
            if (!storageViews.empty())
            {
                pLogicalDevice->vkd.DestroyImageView(pLogicalDevice->device, storageViews[0], nullptr);
            }
        }
        if (storageImageDescriptorSetLayout != VK_NULL_HANDLE)
        {
            pLogicalDevice->vkd.DestroyDescriptorSetLayout(pLogicalDevice->device, storageImageDescriptorSetLayout, nullptr);
        }
        if (imageSamplerDescriptorSetLayout != VK_NULL_HANDLE)
            pLogicalDevice->vkd.DestroyDescriptorSetLayout(pLogicalDevice->device, imageSamplerDescriptorSetLayout, nullptr);
        if (uniformDescriptorSetLayout != VK_NULL_HANDLE)
            pLogicalDevice->vkd.DestroyDescriptorSetLayout(pLogicalDevice->device, uniformDescriptorSetLayout, nullptr);

        if (pictureDescriptorSetLayout != VK_NULL_HANDLE)
            pLogicalDevice->vkd.DestroyDescriptorSetLayout(pLogicalDevice->device, pictureDescriptorSetLayout, nullptr);

        for (const auto& [entryPointName, created] : shaderModules)
            pLogicalDevice->vkd.DestroyShaderModule(pLogicalDevice->device, created, nullptr);
        for (VkShaderModule created : {pictureVertexModule, pictureFragmentModule})
        {
            if (created != VK_NULL_HANDLE)
                pLogicalDevice->vkd.DestroyShaderModule(pLogicalDevice->device, created, nullptr);
        }

        if (descriptorPool != VK_NULL_HANDLE)
            pLogicalDevice->vkd.DestroyDescriptorPool(pLogicalDevice->device, descriptorPool, nullptr);

        for (auto& fbs : framebuffers)
        {
            for (auto& fb : fbs)
            {
                pLogicalDevice->vkd.DestroyFramebuffer(pLogicalDevice->device, fb, nullptr);
            }
        }

        std::set<VkImageView> imageViewSet;

        imageViewSet.insert(inputImageViewsSRGB.begin(), inputImageViewsSRGB.end());
        imageViewSet.insert(inputImageViewsUNORM.begin(), inputImageViewsUNORM.end());
        imageViewSet.insert(outputImageViewsSRGB.begin(), outputImageViewsSRGB.end());
        imageViewSet.insert(outputImageViewsUNORM.begin(), outputImageViewsUNORM.end());
        imageViewSet.insert(backBufferImageViewsSRGB.begin(), backBufferImageViewsSRGB.end());
        imageViewSet.insert(backBufferImageViewsUNORM.begin(), backBufferImageViewsUNORM.end());

        for (const auto* views : {&textureImageViewsSRGB, &textureImageViewsUNORM, &renderImageViewsSRGB, &renderImageViewsUNORM})
            for (const auto& [name, imageViews] : *views)
                imageViewSet.insert(imageViews.begin(), imageViews.end());

        for (auto imageView : imageViewSet)
        {
            if (imageView != VK_NULL_HANDLE)
                pLogicalDevice->vkd.DestroyImageView(pLogicalDevice->device, imageView, nullptr);
        }
        if (stencilImageView != VK_NULL_HANDLE)
            pLogicalDevice->vkd.DestroyImageView(pLogicalDevice->device, stencilImageView, nullptr);

        for (auto& it : textureImages)
        {
            if (sharedTextureNames.find(it.first) != sharedTextureNames.end())
                continue;
            for (auto image : it.second)
            {
                if (image != VK_NULL_HANDLE)
                    pLogicalDevice->vkd.DestroyImage(pLogicalDevice->device, image, nullptr);
            }
        }

        for (auto& image : backBufferImages)
        {
            if (image != VK_NULL_HANDLE)
                pLogicalDevice->vkd.DestroyImage(pLogicalDevice->device, image, nullptr);
        }

        if (stencilImage != VK_NULL_HANDLE)
            pLogicalDevice->vkd.DestroyImage(pLogicalDevice->device, stencilImage, nullptr);

        for (auto& sampler : samplers)
        {
            if (sampler != VK_NULL_HANDLE)
                pLogicalDevice->vkd.DestroySampler(pLogicalDevice->device, sampler, nullptr);
        }
        if (pictureSampler != VK_NULL_HANDLE)
            pLogicalDevice->vkd.DestroySampler(pLogicalDevice->device, pictureSampler, nullptr);

        for (auto& memory : textureMemory)
        {
            if (memory != VK_NULL_HANDLE)
                freeTrackedMemory(pLogicalDevice, memory, nullptr);
        }
        pLogicalDevice = nullptr;
    }

    void ReshadeEffect::createReshadeModule()
    {
        std::vector<std::pair<std::string, std::string>> defines =
            reshadeCompileDefines(imageExtent, inputOutputFormatUNORM, colorSpace, pLogicalDevice->reshadeIdentity, customPreprocessorDefs);
        for (const auto& def : customPreprocessorDefs)
            Logger::debug("  custom macro: " + def.name + " = " + def.value);

        ShaderManagerConfig shaderMgrConfig = ConfigSerializer::loadShaderManagerConfig();

        std::string shaderPath = this->effectPath;
        if (shaderPath.empty())
        {
            shaderPath = pEffectRegistry->getEffectFilePath(effectName);
            if (shaderPath.empty())
            {
                for (const auto& searchPath : shaderMgrConfig.discoveredShaderPaths)
                {
                    std::string candidate = searchPath + "/" + effectName + ".fx";
                    if (std::filesystem::exists(candidate))
                    {
                        shaderPath = candidate;
                        break;
                    }
                    candidate = searchPath + "/" + effectName;
                    if (std::filesystem::exists(candidate))
                    {
                        shaderPath = candidate;
                        break;
                    }
                }
            }
        }

        if (shaderPath.empty())
        {
            Logger::err("no shader file found for: " + effectName);
            throw std::runtime_error("failed to load shader: " + effectName);
        }

        auto compiled = getOrCompileReshadeEffect(shaderPath, defines, shaderMgrConfig.discoveredShaderPaths,
                                                  pEffectRegistry && pEffectRegistry->getAllowHalfPrecision(effectName),
                                                  settingsManager.getLiveReshadeUniforms());
        if (!compiled->ok())
        {
            Logger::err(shaderPath + ": " + compiled->error);
            throw std::runtime_error("failed to compile shader: " + effectName);
        }
        if (!compiled->warnings.empty())
            Logger::warn(shaderPath + ": " + compiled->warnings);
        if (const std::string technique = techniqueOfRow(effectName); !technique.empty())
        {
            const auto& techniques = compiled->module.techniques;
            const auto  named = std::find_if(techniques.begin(), techniques.end(), [&](const reshadefx::effect::technique& t) { return t.name == technique; });
            if (named == techniques.end())
                throw std::runtime_error(shaderPath + " has no technique " + technique);
            techniqueIndex = static_cast<size_t>(named - techniques.begin());
        }
        if (compiled->techniqueReadsDepth(techniqueIndex) && settingsManager.getSafeAntiCheat())
            throw SafeAntiCheatRefusal("Safe Anti-Cheat keeps " + effectName + " out of the chain, because it reads the depth buffer");
        if (compiled->techniqueReadsDepth(techniqueIndex) && pLogicalDevice->isHelper && settingsManager.getDepthCapture())
            throw DepthOnOtherGpuRefusal(effectName + " reads the game's depth buffer, which stays on the game's GPU");

        module = compiled->module;


        for (const auto& [entryPointName, words] : compiled->entryPointSpirv)
        {
            if (depthMarksWhatItDraws(words))
                pixelShadersMarkedByDepth.insert(entryPointName);
            if (const auto localSize = spirvLocalSize(words))
            {
                if (const std::string problem = threadGroupLimitProblem(pLogicalDevice->limits, *localSize); !problem.empty())
                    throw DeviceRefusal(effectName + " is left out on this GPU: its compute shader " + entryPointName + " " + problem);
            }

            VkShaderModuleCreateInfo shaderCreateInfo;
            shaderCreateInfo.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            shaderCreateInfo.pNext    = nullptr;
            shaderCreateInfo.flags    = 0;
            shaderCreateInfo.codeSize = words.size() * sizeof(uint32_t);
            shaderCreateInfo.pCode    = words.data();

            VkShaderModule created = VK_NULL_HANDLE;
            VkResult result = pLogicalDevice->vkd.CreateShaderModule(pLogicalDevice->device, &shaderCreateInfo, nullptr, &created);
            if (result != VK_SUCCESS)
            {
                Logger::err("failed to create shader module for: " + effectName + " entry point " + entryPointName);
                throw std::runtime_error("VkCreateShaderModule failed for: " + effectName);
            }

            shaderModules[entryPointName] = created;
        }

        Logger::debug("created reshade shaderModule");
    }

    VkFormat ReshadeEffect::convertReshadeFormat(reshadefx::effect::texture_format texFormat)
    {
        const VkFormat format = vulkanFormatOf(static_cast<reshade::api::format>(texFormat));
        if (format == VK_FORMAT_UNDEFINED)
            throw std::runtime_error("texture format " + std::to_string(static_cast<int>(texFormat)) + " has no Vulkan equivalent here");
        return format;
    }

    VkCompareOp ReshadeEffect::convertReshadeCompareOp(reshadefx::effect::stencil_func compareOp)
    {
        switch (compareOp)
        {
            case reshadefx::effect::stencil_func::never: return VK_COMPARE_OP_NEVER;
            case reshadefx::effect::stencil_func::less: return VK_COMPARE_OP_LESS;
            case reshadefx::effect::stencil_func::equal: return VK_COMPARE_OP_EQUAL;
            case reshadefx::effect::stencil_func::less_equal: return VK_COMPARE_OP_LESS_OR_EQUAL;
            case reshadefx::effect::stencil_func::greater: return VK_COMPARE_OP_GREATER;
            case reshadefx::effect::stencil_func::not_equal: return VK_COMPARE_OP_NOT_EQUAL;
            case reshadefx::effect::stencil_func::greater_equal: return VK_COMPARE_OP_GREATER_OR_EQUAL;
            case reshadefx::effect::stencil_func::always: return VK_COMPARE_OP_ALWAYS;
            default: return VK_COMPARE_OP_ALWAYS;
        }
    }

    VkStencilOp ReshadeEffect::convertReshadeStencilOp(reshadefx::effect::stencil_op stencilOp)
    {
        switch (stencilOp)
        {
            case reshadefx::effect::stencil_op::zero: return VK_STENCIL_OP_ZERO;
            case reshadefx::effect::stencil_op::keep: return VK_STENCIL_OP_KEEP;
            case reshadefx::effect::stencil_op::replace: return VK_STENCIL_OP_REPLACE;
            case reshadefx::effect::stencil_op::increment_saturate: return VK_STENCIL_OP_INCREMENT_AND_CLAMP;
            case reshadefx::effect::stencil_op::decrement_saturate: return VK_STENCIL_OP_DECREMENT_AND_CLAMP;
            case reshadefx::effect::stencil_op::invert: return VK_STENCIL_OP_INVERT;
            case reshadefx::effect::stencil_op::increment: return VK_STENCIL_OP_INCREMENT_AND_WRAP;
            case reshadefx::effect::stencil_op::decrement: return VK_STENCIL_OP_DECREMENT_AND_WRAP;
            default: return VK_STENCIL_OP_KEEP;
        }
    }

    VkBlendOp ReshadeEffect::convertReshadeBlendOp(reshadefx::effect::blend_op blendOp)
    {
        switch (blendOp)
        {
            case reshadefx::effect::blend_op::add: return VK_BLEND_OP_ADD;
            case reshadefx::effect::blend_op::subtract: return VK_BLEND_OP_SUBTRACT;
            case reshadefx::effect::blend_op::reverse_subtract: return VK_BLEND_OP_REVERSE_SUBTRACT;
            case reshadefx::effect::blend_op::min: return VK_BLEND_OP_MIN;
            case reshadefx::effect::blend_op::max: return VK_BLEND_OP_MAX;
            default: return VK_BLEND_OP_ADD;
        }
    }

    VkBlendFactor ReshadeEffect::convertReshadeBlendFactor(reshadefx::effect::blend_factor blendFactor)
    {
        switch (blendFactor)
        {
            case reshadefx::effect::blend_factor::zero: return VK_BLEND_FACTOR_ZERO;
            case reshadefx::effect::blend_factor::one: return VK_BLEND_FACTOR_ONE;
            case reshadefx::effect::blend_factor::source_color: return VK_BLEND_FACTOR_SRC_COLOR;
            case reshadefx::effect::blend_factor::source_alpha: return VK_BLEND_FACTOR_SRC_ALPHA;
            case reshadefx::effect::blend_factor::one_minus_source_color: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
            case reshadefx::effect::blend_factor::one_minus_source_alpha: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            case reshadefx::effect::blend_factor::dest_alpha: return VK_BLEND_FACTOR_DST_ALPHA;
            case reshadefx::effect::blend_factor::one_minus_dest_alpha: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
            case reshadefx::effect::blend_factor::dest_color: return VK_BLEND_FACTOR_DST_COLOR;
            case reshadefx::effect::blend_factor::one_minus_dest_color: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
            default: return VK_BLEND_FACTOR_ZERO;
        }
    }
}
