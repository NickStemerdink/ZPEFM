#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>

constexpr unsigned bandConstants=28;
// Inputs stay in NON_PIXEL_SHADER_RESOURCE and UNORDERED_ACCESS,
// respectively. The caller must rebind any subsequent compute state.
bool drawProbe(ID3D12GraphicsCommandList* list,ID3D12Resource* depth,
               ID3D12Resource* output,const float* constants);
// Camera-space pieces share the scene projection and output viewport.
// Flags at index 21 hide the A/B fitting (1/2), mark it gold (4/8),
// or brighten the selected cable (16). The dispatch fills 22 and 23.
// Indices 24 to 26 are world up in camera space. Index 27 is reserved.
bool drawBands(ID3D12GraphicsCommandList* list,ID3D12Resource* depth,
               ID3D12Resource* output,const float (*constants)[bandConstants],unsigned count);
void releaseProbe();
