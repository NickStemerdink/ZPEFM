#include "renderer.hpp"
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <new>
#include "shader.inc"

namespace {
using Microsoft::WRL::ComPtr;

DXGI_FORMAT readable(DXGI_FORMAT format) {
    switch (format) {
        case DXGI_FORMAT_R32_TYPELESS: case DXGI_FORMAT_D32_FLOAT:
        case DXGI_FORMAT_R32_FLOAT: return DXGI_FORMAT_R32_FLOAT;
        case DXGI_FORMAT_R24G8_TYPELESS: case DXGI_FORMAT_D24_UNORM_S8_UINT:
        case DXGI_FORMAT_R24_UNORM_X8_TYPELESS: return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
        case DXGI_FORMAT_R32G8X24_TYPELESS: case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
        case DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS: return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
        case DXGI_FORMAT_R16_TYPELESS: case DXGI_FORMAT_D16_UNORM:
        case DXGI_FORMAT_R16_UNORM: return DXGI_FORMAT_R16_UNORM;
        case DXGI_FORMAT_R16_FLOAT: return format;
        default: return DXGI_FORMAT_UNKNOWN;
    }
}
DXGI_FORMAT writable(DXGI_FORMAT format) {
    switch (format) {
        case DXGI_FORMAT_R9G9B9E5_SHAREDEXP: return DXGI_FORMAT_R32_UINT;
        case DXGI_FORMAT_R16G16B16A16_TYPELESS: return DXGI_FORMAT_R16G16B16A16_FLOAT;
        case DXGI_FORMAT_R8G8B8A8_TYPELESS: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case DXGI_FORMAT_R11G11B10_FLOAT: case DXGI_FORMAT_R16G16B16A16_FLOAT:
        case DXGI_FORMAT_R32G32B32A32_FLOAT: case DXGI_FORMAT_R8G8B8A8_UNORM:
        case DXGI_FORMAT_R10G10B10A2_UNORM: return format;
        default: return DXGI_FORMAT_UNKNOWN;
    }
}

// Never rewrite a GPU-visible descriptor in a command list still in flight.
// The private test has one FSR context at a fixed resolution. Keep at most
// eight immutable pairs until the owner retires the context and its lists.
struct Pair {
    ComPtr<ID3D12Resource> depth,output,nearest;
    ComPtr<ID3D12DescriptorHeap> heap;
};
struct Pipeline {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> state;
    std::array<Pair,8> views{};
    bool attempted=false;
    bool packed=false;

    bool create(ID3D12GraphicsCommandList* list,bool packedOutput) {
        if (attempted) return state.Get()!=nullptr && packed==packedOutput;
        attempted=true;
        packed=packedOutput;
        if (FAILED(list->GetDevice(IID_PPV_ARGS(&device)))) return false;
        D3D12_DESCRIPTOR_RANGE ranges[]={
            {D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,0,0,0},
            {D3D12_DESCRIPTOR_RANGE_TYPE_UAV,2,0,0,1}};
        D3D12_ROOT_PARAMETER parameters[2]{};
        parameters[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[0].DescriptorTable={2,ranges};
        parameters[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[1].Constants={0,0,bandConstants};
        D3D12_ROOT_SIGNATURE_DESC desc{2,parameters,0,nullptr,D3D12_ROOT_SIGNATURE_FLAG_NONE};
        ComPtr<ID3DBlob> sig,errors,code;
        HRESULT hr=D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&sig,&errors);
        if (SUCCEEDED(hr))
            hr=device->CreateRootSignature(0,sig->GetBufferPointer(),sig->GetBufferSize(),IID_PPV_ARGS(&root));
        const D3D_SHADER_MACRO macros[]={{"PACKED_RGB9E5","1"},{"MAD_DEPTH","1"},{nullptr,nullptr}};
        if (SUCCEEDED(hr))
            hr=D3DCompile(shaderSource,sizeof(shaderSource)-1,"tube.hlsl",macros+(packed ? 0 : 1),nullptr,"CS","cs_5_0",
                          D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
        if (SUCCEEDED(hr)) {
            D3D12_COMPUTE_PIPELINE_STATE_DESC pso{};
            pso.pRootSignature=root.Get();
            pso.CS={code->GetBufferPointer(),code->GetBufferSize()};
            hr=device->CreateComputePipelineState(&pso,IID_PPV_ARGS(&state));
        }
        if (FAILED(hr)) {
            std::fprintf(stderr,"DepthProbe: pipeline %08lx %s\n",(unsigned long)hr,
                errors ? static_cast<const char*>(errors->GetBufferPointer()) : "");
            return false;
        }
        return true;
    }

    Pair* get(ID3D12Resource* depth,ID3D12Resource* output) {
        for (auto& pair : views) {
            if (pair.depth.Get()==depth && pair.output.Get()==output) return &pair;
            if (pair.heap) continue;
            const auto d=depth->GetDesc(),o=output->GetDesc();
            D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
            srv.Format=readable(d.Format);
            srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
            srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srv.Texture2D.MipLevels=1;
            D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
            uav.Format=writable(o.Format);
            uav.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;
            if (!srv.Format || !uav.Format || d.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D ||
                o.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D || d.DepthOrArraySize!=1 || o.DepthOrArraySize!=1 ||
                d.SampleDesc.Count!=1 || o.SampleDesc.Count!=1 || (d.Flags&D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE) ||
                !(o.Flags&D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)) return nullptr;
            D3D12_FEATURE_DATA_FORMAT_SUPPORT support{};
            support.Format=uav.Format;
            if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT,&support,sizeof(support))) ||
                !(support.Support2&D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE)) return nullptr;
            // Scratch depth has exactly the same queue lifetime as this
            // output, even if the upscaler rotates the scene depth texture.
            ComPtr<ID3D12Resource> nearest;
            for (const auto& other : views)
                if (other.output.Get()==output) nearest=other.nearest;
            if (!nearest) {
                D3D12_HEAP_PROPERTIES memory{};
                memory.Type=D3D12_HEAP_TYPE_DEFAULT;
                memory.CreationNodeMask=memory.VisibleNodeMask=1;
                D3D12_RESOURCE_DESC scratch{};
                scratch.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
                scratch.Width=o.Width;
                scratch.Height=o.Height;
                scratch.DepthOrArraySize=scratch.MipLevels=scratch.SampleDesc.Count=1;
                scratch.Format=DXGI_FORMAT_R32_FLOAT;
                scratch.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
                if (FAILED(device->CreateCommittedResource(&memory,D3D12_HEAP_FLAG_NONE,&scratch,
                        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&nearest)))) return nullptr;
            }
            D3D12_DESCRIPTOR_HEAP_DESC desc{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,3,
                                           D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,0};
            if (FAILED(device->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&pair.heap)))) return nullptr;
            pair.depth=depth;
            pair.output=output;
            pair.nearest=nearest;
            auto cpu=pair.heap->GetCPUDescriptorHandleForHeapStart();
            device->CreateShaderResourceView(depth,&srv,cpu);
            cpu.ptr+=device->GetDescriptorHandleIncrementSize(desc.Type);
            device->CreateUnorderedAccessView(output,nullptr,&uav,cpu);
            cpu.ptr+=device->GetDescriptorHandleIncrementSize(desc.Type);
            uav.Format=DXGI_FORMAT_R32_FLOAT;
            device->CreateUnorderedAccessView(nearest.Get(),nullptr,&uav,cpu);
            return &pair;
        }
        return nullptr;
    }
};
Pipeline* current=nullptr;

// Coordinates in 8x8 groups. Round outwards so truncated dispatches never
// lose a cap or race with a neighboring dispatch in a partial group.
struct Tiles {
    UINT x0=1024,y0=1024,x1=0,y1=0;
    bool empty() const { return x0>=x1 || y0>=y1; }
    void include(const Tiles& b) {
        x0=std::min(x0,b.x0); y0=std::min(y0,b.y0);
        x1=std::max(x1,b.x1); y1=std::max(y1,b.y1);
    }
    bool overlaps(const Tiles& b) const {
        return x0<b.x1 && x1>b.x0 && y0<b.y1 && y1>b.y0;
    }
};

Tiles projectBounds(const float* c) {
    // Diagnostic modes display the full depth image.
    if (c[7]==1.f || c[7]==3.f || c[7]==4.f)
        return {0,0,(UINT(c[12])+7)/8,(UINT(c[13])+7)/8};
    const double r=c[3],z0=c[10];
    if (std::max(c[2],c[6])+r<z0) return {};
    Tiles bounds;
    // A capsule lies in the convex hull of its endpoint boxes. Projection
    // preserves that bound in front of the near plane. If a box crosses
    // the plane, project the clipped world-axis bounds of the whole piece.
    const bool crosses=std::min(c[2],c[6])-r<z0;
    for (unsigned i=0;i<2;++i) {
        const auto* a=c+4*i;
        const auto* b=crosses ? c+4 : a;
        const double nearZ=std::max(z0,std::min(a[2],b[2])-r);
        const double farZ=std::max(a[2],b[2])+r;
        const auto extent=[&](unsigned axis,UINT& from,UINT& to) {
            const double size=c[12+axis], tanHalf=c[8+axis];
            const double first=axis ? -a[axis] : a[axis];
            const double last=axis ? -b[axis] : b[axis];
            const double lo=std::min(first,last)-r, hi=std::max(first,last)+r;
            const double low=.5*size*(1.+lo/((lo<0 ? nearZ : farZ)*tanHalf));
            const double high=.5*size*(1.+hi/((hi>0 ? nearZ : farZ)*tanHalf));
            from=UINT(std::clamp(low-1.,0.,size))/8;
            to=(UINT(std::ceil(std::clamp(high+1.,0.,size)))+7)/8;
        };
        Tiles box;
        extent(0,box.x0,box.x1);
        extent(1,box.y0,box.y1);
        bounds.include(box);
        if (crosses) break;
    }
    return bounds;
}
}
void releaseProbe() { delete current; current=nullptr; }

bool drawBands(ID3D12GraphicsCommandList* list,ID3D12Resource* depth,ID3D12Resource* output,
               const float (*constants)[bandConstants],unsigned count) {
    if (!list || !depth || !output || !constants || depth==output || !count || count>256) return false;
    const auto o=output->GetDesc();
    const float w=constants[0][12],h=constants[0][13];
    if (!(w>=1 && h>=1 && w<=o.Width && h<=o.Height && w<=8192 && h<=8192 &&
          w==std::floor(w) && h==std::floor(h))) return false;
    // Validate the entire packet before touching the host command list.
    Tiles boxes[256],region;
    unsigned visible=0;
    for (unsigned i=0;i<count;++i) {
        const auto& c=constants[i];
        for (auto v : c) if (!std::isfinite(v)) return false;
        if (c[12]!=w || c[13]!=h || c[3]<=0 || c[8]<=0 || c[9]<=0 || c[10]<=0 ||
            c[21]<0 || c[21]>31 || c[21]!=std::floor(c[21]) ||
            c[24]*c[24]+c[25]*c[25]+c[26]*c[26]>1.001f) return false;
        boxes[i]=projectBounds(c);
        if (boxes[i].empty()) continue;
        region.include(boxes[i]);
        ++visible;
    }
    if (!visible) return true;
    if (!current) current=new(std::nothrow) Pipeline{};
    if (!current || !current->create(list,o.Format==DXGI_FORMAT_R9G9B9E5_SHAREDEXP)) return false;
    auto* pair=current->get(depth,output);
    if (!pair) return false;
    auto* heap=pair->heap.Get();
    D3D12_RESOURCE_BARRIER order[2]{};
    order[0].Type=order[1].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
    order[0].UAV.pResource=output;
    order[1].UAV.pResource=pair->nearest.Get();
    list->ResourceBarrier(1,order);
    list->SetPipelineState(current->state.Get());
    list->SetComputeRootSignature(current->root.Get());
    list->SetDescriptorHeaps(1,&heap);
    list->SetComputeRootDescriptorTable(0,heap->GetGPUDescriptorHandleForHeapStart());
    const auto dispatch=[&](const float* c,Tiles box,float style) {
        float data[bandConstants];
        std::copy_n(c,bandConstants,data);
        data[21]=style;
        data[22]=float(8*box.x0);
        data[23]=float(8*box.y0);
        list->SetComputeRoot32BitConstants(1,bandConstants,data,0);
        list->Dispatch(box.x1-box.x0,box.y1-box.y0,1);
    };
    if (visible>1) {
        dispatch(constants[0],region,-1.f);
        list->ResourceBarrier(1,order+1);
    }
    Tiles pending;
    for (unsigned i=0;i<count;++i) {
        if (boxes[i].empty()) continue;
        // Disjoint writes can run concurrently. At a join or crossing,
        // order both the test and the corresponding color write.
        if (pending.overlaps(boxes[i])) {
            list->ResourceBarrier(2,order);
            pending={};
        }
        dispatch(constants[i],boxes[i],constants[i][21]+(visible>1 ? 32.f : 0.f));
        pending.include(boxes[i]);
    }
    list->ResourceBarrier(visible>1 ? 2 : 1,order);
    return true;
}

bool drawProbe(ID3D12GraphicsCommandList* list,ID3D12Resource* depth,ID3D12Resource* output,const float* c) {
    if (!c) return false;
    float packet[1][bandConstants];
    std::copy_n(c,bandConstants,packet[0]);
    return drawBands(list,depth,output,packet,1);
}
