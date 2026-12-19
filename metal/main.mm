#define NS_PRIVATE_IMPLEMENTATION
#define CA_PRIVATE_IMPLEMENTATION
#define MTL_PRIVATE_IMPLEMENTATION

#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>
#include <QuartzCore/QuartzCore.hpp>

#include <iostream>
#include <vector>

// Embedded Metal Shading Language (MSL) kernel for convenience.
// In larger projects, this is usually placed in a separate .metal file.
const char* shaderSrc = R"(
    #include <metal_stdlib>
    using namespace metal;

    kernel void add_arrays(device const float* inA [[buffer(0)]],
                           device const float* inB [[buffer(1)]],
                           device float* result [[buffer(2)]],
                           uint index [[thread_position_in_grid]]) {
        result[index] = inA[index] + inB[index];
    }
)";

int main() {
    // 1. Create an AutoreleasePool to manage Objective-C object lifecycles
    NS::AutoreleasePool* pPool = NS::AutoreleasePool::alloc()->init();

    // 2. Get a reference to the default GPU
    MTL::Device* pDevice = MTL::CreateSystemDefaultDevice();
    if (!pDevice) {
        std::cerr << "Metal is not supported on this device." << std::endl;
        return -1;
    }
    std::cout << "Running on GPU: " << pDevice->name()->utf8String() << std::endl;

    // 3. Compile the shader source at runtime into a Metal Library
    NS::Error* pError = nullptr;
    MTL::Library* pLibrary = pDevice->newLibrary(
        NS::String::string(shaderSrc, NS::UTF8StringEncoding), nullptr, &pError);
    if (!pLibrary) {
        std::cerr << "Failed to compile shader: " << pError->localizedDescription()->utf8String() << std::endl;
        return -1;
    }

    // 4. Extract the kernel function and create a Compute Pipeline State
    MTL::Function* pAddFunction = pLibrary->newFunction(NS::String::string("add_arrays", NS::UTF8StringEncoding));
    MTL::ComputePipelineState* pComputePipelineState = pDevice->newComputePipelineState(pAddFunction, &pError);

    // 5. Create a Command Queue to send work to the GPU
    MTL::CommandQueue* pCommandQueue = pDevice->newCommandQueue();

    // 6. Allocate Shared Memory Buffers (accessible by both CPU and Apple Silicon GPU)
    const size_t arrayLength = 1024;
    const size_t bufferSize = arrayLength * sizeof(float);

    MTL::Buffer* pBufferA = pDevice->newBuffer(bufferSize, MTL::ResourceStorageModeShared);
    MTL::Buffer* pBufferB = pDevice->newBuffer(bufferSize, MTL::ResourceStorageModeShared);
    MTL::Buffer* pBufferResult = pDevice->newBuffer(bufferSize, MTL::ResourceStorageModeShared);

    // Populate input buffers from the CPU
    float* dataA = static_cast<float*>(pBufferA->contents());
    float* dataB = static_cast<float*>(pBufferB->contents());
    for (size_t i = 0; i < arrayLength; ++i) {
        dataA[i] = static_cast<float>(i);
        dataB[i] = static_cast<float>(i * 2);
    }

    // 7. Encode the GPU commands
    MTL::CommandBuffer* pCommandBuffer = pCommandQueue->commandBuffer();
    MTL::ComputeCommandEncoder* pComputeEncoder = pCommandBuffer->computeCommandEncoder();

    pComputeEncoder->setComputePipelineState(pComputePipelineState);
    pComputeEncoder->setBuffer(pBufferA, 0, 0);
    pComputeEncoder->setBuffer(pBufferB, 0, 1);
    pComputeEncoder->setBuffer(pBufferResult, 0, 2);

    // Configure thread dispatch grid
    MTL::Size gridSize = MTL::Size::Make(arrayLength, 1, 1);
    NS::UInteger threadGroupSize = pComputePipelineState->maxTotalThreadsPerThreadgroup();
    if (threadGroupSize > arrayLength) {
        threadGroupSize = arrayLength;
    }
    MTL::Size threadgroupSize = MTL::Size::Make(threadGroupSize, 1, 1);

    pComputeEncoder->dispatchThreads(gridSize, threadgroupSize);
    pComputeEncoder->endEncoding();

    // 8. Execute commands and wait for the GPU to finish
    pCommandBuffer->commit();
    pCommandBuffer->waitUntilCompleted();

    // 9. Verify the results
    float* resultData = static_cast<float*>(pBufferResult->contents());
    std::cout << "Result[0]: " << resultData[0] << " (Expected: 0)" << std::endl;
    std::cout << "Result[10]: " << resultData[10] << " (Expected: 30)" << std::endl;
    std::cout << "Result[1023]: " << resultData[1023] << " (Expected: 3069)" << std::endl;

    // 10. Clean up manually retained Metal objects
    pBufferA->release();
    pBufferB->release();
    pBufferResult->release();
    pCommandQueue->release();
    pComputePipelineState->release();
    pAddFunction->release();
    pLibrary->release();
    pDevice->release();
    pPool->release();

    return 0;
}
