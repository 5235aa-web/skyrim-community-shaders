#pragma once

#include <atomic>
#include <d3d12.h>
#include <winrt/base.h>

// Disambiguate legacy v1 host struct from FidelityFX API v2.4's FfxFrameGenerationConfig.
#define FfxFrameGenerationConfig FfxHostFrameGenerationConfig
#include <FidelityFX/host/backends/dx11/ffx_dx11.h>
#include <FidelityFX/host/ffx_fsr3.h>
#include <FidelityFX/host/ffx_interface.h>
#undef FfxFrameGenerationConfig

#include <FidelityFX/api/include/dx12/ffx_api_dx12.hpp>

#include <FidelityFX/api/include/ffx_api.hpp>
#include <FidelityFX/api/include/ffx_api_loader.h>
#include <FidelityFX/framegeneration/include/dx12/ffx_api_framegeneration_dx12.hpp>
#include <FidelityFX/framegeneration/include/ffx_framegeneration.hpp>
#include <FidelityFX/upscalers/include/ffx_upscale.hpp>

#include "../../Buffer.h"
#include "../../State.h"
#include "Utils/Logging.h"

class WrappedResource;

/** @brief Manages AMD FidelityFX Super Resolution (FSR 4.x / 3.1) upscaling and frame generation. */
class FidelityFX
{
public:
	static constexpr const wchar_t* PluginDir = L"Data\\Shaders\\Upscaling\\FidelityFX";

	HMODULE module = nullptr;

	ffx::Context swapChainContext{};
	ffx::Context frameGenContext{};
	ffx::Context fsr4Context{};
	FfxFsr3Context fsrContext[2]{};

	bool featureFSR3FG = false;
	bool featureFSR4 = false;

	// Track if FidelityFX is currently being used for frame generation or DX12 FSR 4.x upscaling
	bool isFrameGenActive = false;
	bool isFSR4Active = false;

	std::vector<uint64_t> fsrVersionIds;
	std::vector<std::string> fsrVersionNames;
	std::string activeFsrVersionName;
	bool fsrVersionsQueried = false;

	// Track HDR state for frame generation callback (needs to be accessible from static callback)
	// Using atomic for thread safety since async workloads may read this from different threads
	static inline std::atomic<bool> isHDRActive = false;
	static inline std::atomic<float> hdrPeakNits = 1000.0f;
	static inline std::atomic<bool> needsReset = false;

	// Track previous HDR parameters to detect changes that require FG reset
	bool prevHDRActive = false;
	float prevPeakNits = 1000.0f;

	// Cached DLL version info for FidelityFX plugin directory
	static std::vector<std::pair<std::string, std::string>> dllVersions;

	/** @brief Loads the FidelityFX loader and frame generation DLLs from the plugin directory. */
	void LoadFFX();
	/** @brief Creates the FidelityFX frame generation context for the current swap chain. */
	void SetupFrameGeneration();
	/**
	 * @brief Presents the current frame, optionally performing FidelityFX frame generation.
	 * @param a_useFrameGeneration Whether to enable frame generation for this present call.
	 * @param a_isHDR Whether HDR output is active, affecting color space configuration.
	 */
	void Present(bool a_useFrameGeneration, bool a_isHDR = false);

	/** @brief Queries available FidelityFX Upscale provider versions (e.g., FSR 4.1.2, 3.1.6). */
	void QueryUpscaleVersions();

	/** @brief Returns whether DX12 ffx_api upscaling (FSR 4.x) should be used instead of DX11 FSR 3.1. */
	bool ShouldUseFSR4() const;

	/** @brief Returns the shared R32_FLOAT depth UAV for EncodeTexturesCS when FSR 4.x DX12 is active. */
	ID3D11UnorderedAccessView* GetFSR4DepthUAV() const;

	/** @brief Creates FSR upscaling resources (DX12 FSR 4.x or DX11 FSR 3.1 fallback). */
	void CreateFSRResources();

	/** @brief Destroys FSR upscaling resources and frees scratch/shared buffers. */
	void DestroyFSRResources();

	/**
	 * @brief Dispatches FSR upscaling for the current frame.
	 * @param a_upscalingTexture The input color texture to upscale.
	 * @param a_reactiveMask Reactive mask identifying areas needing temporal stability.
	 * @param a_transparencyCompositionMask Mask for transparency and composition handling.
	 * @param a_motionVectors Per-pixel motion vectors for temporal reprojection.
	 * @param a_sharpness RCAS sharpening strength applied after upscaling.
	 */
	void Upscale(ID3D11Resource* a_upscalingTexture, ID3D11Resource* a_reactiveMask, ID3D11Resource* a_transparencyCompositionMask, ID3D11Resource* a_motionVectors, float a_sharpness);

private:
	// FSR3 DX11 scratch buffer - needs to be freed in DestroyFSRResources
	void* fsrScratchBuffer = nullptr;

	// Shared DX11<->DX12 interop textures for DX12 FSR 4.x upscaling
	WrappedResource* fsrColorShared12 = nullptr;
	WrappedResource* fsrOutputShared12 = nullptr;
	WrappedResource* fsrDepthShared12 = nullptr;
	WrappedResource* fsrMotionVectorsShared12 = nullptr;
	WrappedResource* fsrReactiveShared12 = nullptr;
	WrappedResource* fsrTransparencyShared12 = nullptr;

	// Flag to prevent spamming the log with FSR dispatch failure messages
	Util::OnceFlag fsrDispatchCrashLogged;
};
