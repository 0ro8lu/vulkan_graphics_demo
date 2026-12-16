#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <vulkan/vulkan.h>

// Both handles are newly created. The caller owns them and must destroy the
// pipeline and layout after GPU use finishes; this struct does not destroy
// them.
struct PipelineResult
{
  VkPipeline pipeline = VK_NULL_HANDLE;
  VkPipelineLayout layout = VK_NULL_HANDLE;
};

class PipelineBuilder
{
public:
  PipelineBuilder();

  // Shader Stages
  PipelineBuilder& setVertexShader(
    std::string_view shaderName,
    const VkSpecializationInfo* specialization = nullptr);

  PipelineBuilder& setFragmentShader(
    std::string_view shaderName,
    const VkSpecializationInfo* specialization = nullptr);

  // Vertex Input
  PipelineBuilder& withDefaultMeshVertexInput();
  PipelineBuilder& setDefaultVertexInput()
  {
    return withDefaultMeshVertexInput();
  }
  PipelineBuilder& disableVertexInput();
  PipelineBuilder& setVertexInput(
    std::span<const VkVertexInputBindingDescription> bindings,
    std::span<const VkVertexInputAttributeDescription> attributes);

  // Input Assembly
  PipelineBuilder& setInputAssembly(
    VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    VkBool32 primitiveRestart = VK_FALSE);

  // Rasterizer
  PipelineBuilder& setPolygonMode(VkPolygonMode mode);
  PipelineBuilder& setCullMode(
    VkCullModeFlags cullMode,
    VkFrontFace frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE);
  PipelineBuilder& setDepthBias(VkBool32 enable,
                                float constantFactor = 0.0f,
                                float clamp = 0.0f,
                                float slopeFactor = 0.0f);

  // Multisampling
  PipelineBuilder& setMultisampling(
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT);

  // Depth / Stencil
  PipelineBuilder& setDepthTest(
    VkBool32 depthTestEnable = VK_TRUE,
    VkBool32 depthWriteEnable = VK_TRUE,
    VkCompareOp depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL);

  // Blending
  PipelineBuilder& addColorBlendAttachment(
    VkBool32 blendEnable = VK_FALSE,
    VkBlendFactor srcColor = VK_BLEND_FACTOR_ZERO,
    VkBlendFactor dstColor = VK_BLEND_FACTOR_ZERO,
    VkBlendOp colorOp = VK_BLEND_OP_ADD,
    VkBlendFactor srcAlpha = VK_BLEND_FACTOR_ZERO,
    VkBlendFactor dstAlpha = VK_BLEND_FACTOR_ZERO,
    VkBlendOp alphaOp = VK_BLEND_OP_ADD,
    VkColorComponentFlags writeMask = VK_COLOR_COMPONENT_R_BIT |
                                      VK_COLOR_COMPONENT_G_BIT |
                                      VK_COLOR_COMPONENT_B_BIT |
                                      VK_COLOR_COMPONENT_A_BIT);

  PipelineBuilder& addAdditiveBlendAttachment();
  PipelineBuilder& addAlphaBlendAttachment();
  PipelineBuilder& clearColorBlendAttachments();

  // Dynamic States
  PipelineBuilder& setDynamicStates(std::span<const VkDynamicState> states);

  // Layout & Pass
  PipelineBuilder& setDescriptorSetLayouts(
    std::span<const VkDescriptorSetLayout> layouts);
  PipelineBuilder& setPushConstantRanges(
    std::span<const VkPushConstantRange> ranges);
  PipelineBuilder& setRenderPass(VkRenderPass renderPass, uint32_t subpass = 0);

  // Build
  [[nodiscard]] PipelineResult build(VkDevice device);

private:
  struct ShaderStage
  {
    std::string name;
    VkShaderStageFlagBits stage;
    const VkSpecializationInfo* specialization = nullptr;
  };

  std::vector<ShaderStage> m_shaderStages;

  bool m_useVertexInput = false;
  std::vector<VkVertexInputBindingDescription> m_vertexBindings;
  std::vector<VkVertexInputAttributeDescription> m_vertexAttributes;

  VkPipelineInputAssemblyStateCreateInfo m_inputAssembly{};
  VkPipelineRasterizationStateCreateInfo m_rasterizer{};
  VkPipelineMultisampleStateCreateInfo m_multisampling{};
  VkPipelineDepthStencilStateCreateInfo m_depthStencil{};

  std::vector<VkPipelineColorBlendAttachmentState> m_colorBlendAttachments;
  std::vector<VkDynamicState> m_dynamicStates;

  std::vector<VkDescriptorSetLayout> m_descriptorSetLayouts;
  std::vector<VkPushConstantRange> m_pushConstantRanges;

  VkRenderPass m_renderPass = VK_NULL_HANDLE;
  uint32_t m_subpass = 0;
};
