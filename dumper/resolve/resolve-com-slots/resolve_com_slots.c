#include "resolve/resolve-com-slots/resolve_com_slots.h"
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <stddef.h>

#define SLOT(ns, vtbl, m) add(ns, #m, offsetof(vtbl, m) / sizeof(void*))

void resolve_com_slots(void (*add)(const char* ns, const char* name, uint64_t value)) {
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateBuffer);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateTexture2D);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateShaderResourceView);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateRenderTargetView);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateVertexShader);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreatePixelShader);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateBlendState);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateDepthStencilState);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateRasterizerState);
    SLOT("D3D11Device", ID3D11DeviceVtbl, CreateSamplerState);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, PSSetShaderResources);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, PSSetShader);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, PSSetSamplers);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, VSSetShader);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, Draw);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, PSSetConstantBuffers);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, IASetInputLayout);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, GSSetShader);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, IASetPrimitiveTopology);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, OMSetRenderTargets);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, OMSetBlendState);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, OMSetDepthStencilState);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, RSSetState);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, RSSetViewports);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, UpdateSubresource);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, ClearRenderTargetView);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, PSGetShaderResources);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, PSGetShader);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, PSGetSamplers);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, VSGetShader);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, PSGetConstantBuffers);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, IAGetInputLayout);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, IAGetPrimitiveTopology);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, OMGetRenderTargets);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, OMGetBlendState);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, OMGetDepthStencilState);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, RSGetState);
    SLOT("D3D11Context", ID3D11DeviceContextVtbl, RSGetViewports);
    SLOT("DxgiSwapChain", IDXGISwapChainVtbl, Present);
    SLOT("DxgiSwapChain", IDXGISwapChainVtbl, GetBuffer);
}
