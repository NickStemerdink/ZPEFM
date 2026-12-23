#include "renderer.hpp"
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

namespace {
using Microsoft::WRL::ComPtr;
constexpr UINT width = 320, height = 180, pitch = width * 4, bytes = pitch * height;
enum Pass : UINT { Occluded, Forced, Diagonal, Crossing, Reversed, Fresh, Invalid, Pulse, FarPulse, Faded, PassCount };
static_assert(pitch % D3D12_TEXTURE_DATA_PITCH_ALIGNMENT == 0);
static_assert(bytes % D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT == 0);
#ifdef PACKED_TEST
constexpr auto colorFormat = DXGI_FORMAT_R9G9B9E5_SHAREDEXP;

// Each 9-bit mantissa has the same 5-bit biased exponent. The test
// clears to zero, so any nonzero triplet identifies a shader write.
std::vector<BYTE> decodeRGB9E5(const BYTE* src) {
    std::vector<BYTE> rgba(PassCount * bytes);
    for (UINT i = 0; i < rgba.size(); i += 4) {
        UINT word;
        std::memcpy(&word, src + i, sizeof(word));
        int exponent = static_cast<int>(word >> 27) - 15 - 9;
        for (UINT channel = 0; channel < 3; ++channel) {
            UINT mantissa = (word >> (9 * channel)) & 511u;
            float value = std::ldexp(static_cast<float>(mantissa), exponent);
            // The test inputs keep both the bands and the wave below unit intensity.
            if (value > 1.f) {
                std::fprintf(stderr, "Unexpected RGB9E5 intensity %g at byte %u\n", value, i);
                std::exit(1);
            }
            rgba[i + channel] = static_cast<BYTE>(value * 255.f + 0.5f);
        }
        rgba[i + 3] = (word & 0x07ffffffu) ? 255 : 0;
    }
    return rgba;
}
#else
constexpr auto colorFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
#endif
constexpr auto depthFormat = DXGI_FORMAT_R32_FLOAT;

void check(HRESULT result, const char* stage) {
    if (FAILED(result)) {
        std::fprintf(stderr, "%s failed (0x%08lx)\n", stage, static_cast<unsigned long>(result));
        std::exit(1);
    }
}
#define REQUIRE(call) check((call), #call)

bool blocked(UINT x, UINT y) {
    return x >= 120 && x < 200 && y >= 45 && y < 135;
}

ComPtr<ID3D12Resource> resource(ID3D12Device* device, D3D12_HEAP_TYPE type,
                               D3D12_RESOURCE_STATES state, DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN) {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = type;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    const bool buffer = format == DXGI_FORMAT_UNKNOWN;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = buffer ? D3D12_RESOURCE_DIMENSION_BUFFER : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    const UINT planes = type == D3D12_HEAP_TYPE_READBACK ? UINT(PassCount) : 2u;
    desc.Width = buffer ? planes * bytes : width;
    desc.Height = buffer ? 1 : height;
    desc.DepthOrArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = format;
    desc.Layout = buffer ? D3D12_TEXTURE_LAYOUT_ROW_MAJOR : D3D12_TEXTURE_LAYOUT_UNKNOWN;
    if (format == colorFormat) desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    ComPtr<ID3D12Resource> result;
#ifdef PACKED_TEST
    if (format == colorFormat) {
        ComPtr<ID3D12Device10> modern;
        REQUIRE(device->QueryInterface(IID_PPV_ARGS(&modern)));
        D3D12_RESOURCE_DESC1 castable{};
        castable.Dimension = desc.Dimension;
        castable.Width = desc.Width;
        castable.Height = desc.Height;
        castable.DepthOrArraySize = castable.MipLevels = castable.SampleDesc.Count = 1;
        castable.Format = format;
        castable.Flags = desc.Flags;
        DXGI_FORMAT formats[] = {DXGI_FORMAT_R32_UINT, format};
        REQUIRE(modern->CreateCommittedResource3(&heap, D3D12_HEAP_FLAG_NONE, &castable,
                D3D12_BARRIER_LAYOUT_COPY_DEST, nullptr, nullptr, 2, formats, IID_PPV_ARGS(&result)));
        return result;
    }
#endif
    REQUIRE(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, state, nullptr,
                                            IID_PPV_ARGS(&result)));
    return result;
}

D3D12_TEXTURE_COPY_LOCATION location(ID3D12Resource* resource, DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN,
                                     UINT offset = 0) {
    D3D12_TEXTURE_COPY_LOCATION loc{};
    loc.pResource = resource;
    if (format != DXGI_FORMAT_UNKNOWN) {
        loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        loc.PlacedFootprint = {offset, {format, width, height, 1, pitch}};
    } else {
        loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    }
    return loc;
}

void transition(ID3D12GraphicsCommandList* list, ID3D12Resource* texture,
                D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition = {texture, 0, before, after};
    list->ResourceBarrier(1, &barrier);
}

void save(const char* name, const BYTE* image) {
    FILE* file = std::fopen(name, "wb");
    if (!file) check(E_FAIL, name);
    std::fprintf(file, "P6\n%u %u\n255\n", width, height);
    for (UINT i = 0; i < bytes; i += 4)
        for (UINT channel = 0; channel < 3; ++channel)
            std::fputc(int(255 * std::pow(image[i + channel] / 255.0, 1 / 2.2) + 0.5), file);
    if (std::ferror(file) || std::fclose(file)) check(E_FAIL, name);
}

bool inspect(const BYTE* normal, const BYTE* forced) {
    save("occluded.ppm", normal);
    save("forced.ppm", forced);
    const BYTE black[4]{};
    UINT errors = 0, left = 0, hidden = 0, right = 0;
    for (UINT y = 0; y < height; ++y) {
        for (UINT x = 0; x < width; ++x) {
            auto i = y * pitch + x * 4;
            if (std::memcmp(normal + i, blocked(x, y) ? black : forced + i, 4)) ++errors;
            // Linear-light charcoal. All three channels stay visible, cool
            // and close together through the broad face of the band.
            if (y == height / 2 && x >= 80 && x <= 240 &&
                (forced[i + 3] != 255 || forced[i] < 5 || forced[i + 2] > 28 ||
                 forced[i] > forced[i + 1] || forced[i + 1] > forced[i + 2] ||
                 forced[i + 2]-forced[i] > 7)) ++errors;
            if (forced[i + 3]) {
                if (y < 80 || y > 99 || x < 25 || x > 294) ++errors;
                if (blocked(x, y)) ++hidden;
                else if (x < 120) ++left;
                else ++right;
            }
        }
    }
    std::printf("Depth test: left=%u hidden=%u right=%u errors=%u\n", left, hidden, right, errors);
    return !errors && left > 800 && hidden > 800 && right > 800;
}

bool inspectPulse(const BYTE* pixels, Pass pass) {
    // Both shots must light up the distant wall on either side of the
    // blocker. No light may remain past the end of the fade.
    const auto lit=pixels+pass*bytes;
    const auto faded=pixels+Faded*bytes;
    UINT left=0, right=0, errors=0, quantized=0;
    for (UINT y=0;y<height;++y) for (UINT x=0;x<width;++x) {
        const auto i=y*pitch+x*4;
        if (faded[i+3]) ++errors;
        if (!lit[i+3]) continue;
        if (blocked(x,y)) ++errors;
        // A cyan pixel with blue below 1.5 / 255 may round to black or
        // (1,1,1). Its unrounded coverage still counts for occlusion.
        if (lit[i+2]<=1 && lit[i]<=lit[i+2] && lit[i+1]<=1) { ++quantized; continue; }
        if (lit[i]>=lit[i+2] || lit[i+1]<lit[i]) ++errors;
        if (x<120) ++left;
        if (x>=200) ++right;
    }
    // With the camera 6 m behind the shot, these two points on a 90 m
    // backdrop are 90 m from the source. Check the front, not just haze.
    if (pass==FarPulse) for (UINT x : {102u,217u})
        if (lit[(height/2)*pitch+x*4+2]<100) ++errors;
    std::printf("Pulse test (%s): left=%u right=%u quantized=%u errors=%u\n",
                pass==Pulse ? "near" : "far",left,right,quantized,errors);
    return !errors && left>10 && right>10;
}

bool inspectBands(const BYTE* pixels) {
    save("crossing.ppm", pixels + Crossing * bytes);
    UINT overlap = 0, foreground = 0, errors = 0;
    for (UINT i = 0; i < bytes; i += 4) {
        const auto pixel = [&](Pass pass) { return pixels + pass * bytes + i; };
        const auto back = pixel(Occluded), front = pixel(Diagonal);
        const auto expected = front[3] ? front : back;
        if (front[3] && back[3] && std::memcmp(front, back, 4)) ++overlap;
        if (front[3] && blocked((i % pitch) / 4, i / pitch)) ++foreground;
        if (std::memcmp(pixel(Crossing), expected, 4) || std::memcmp(pixel(Reversed), expected, 4) ||
            std::memcmp(pixel(Fresh), back, 4) || pixel(Invalid)[3]) ++errors;
    }
    std::printf("Band test: overlap=%u foreground=%u errors=%u\n", overlap, foreground, errors);
    return !errors && overlap > 100 && foreground > 100;
}
}

int main() {
    ComPtr<ID3D12Device> device;
    REQUIRE(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)));
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    D3D12_COMMAND_QUEUE_DESC desc{};
    desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    REQUIRE(device->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue)));
    REQUIRE(device->CreateCommandAllocator(desc.Type, IID_PPV_ARGS(&allocator)));
    REQUIRE(device->CreateCommandList(0, desc.Type, allocator.Get(), nullptr, IID_PPV_ARGS(&list)));

    auto upload = resource(device.Get(), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    auto readback = resource(device.Get(), D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST);
    auto depth = resource(device.Get(), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COPY_DEST, depthFormat);
    auto output = resource(device.Get(), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COPY_DEST, colorFormat);

    void* data = nullptr;
    D3D12_RANGE empty{};
    REQUIRE(upload->Map(0, &empty, &data));
    // Reversed infinite Z, with a 3 m obstacle in front of the 8 m tube and 30 m background.
    for (UINT y = 0; y < height; ++y)
        for (UINT x = 0; x < width; ++x)
            static_cast<float*>(data)[y * width + x] = 0.1f / (blocked(x, y) ? 3.f : 30.f);
    std::memset(static_cast<BYTE*>(data) + bytes, 0, bytes);
    upload->Unmap(0, nullptr);

    auto depthSrc = location(upload.Get(), depthFormat);
    auto clear = location(upload.Get(), colorFormat, bytes);
    auto scene = location(depth.Get()), color = location(output.Get());
    list->CopyTextureRegion(&scene, 0, 0, 0, &depthSrc, nullptr);
    transition(list.Get(), depth.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

    // At 2 m the selected diagonal crosses the 8 m band at x=100 and
    // continues in front of the 3 m obstacle. Each single draw is a reference.
    float pieces[][bandConstants] = {
        {-6, 0, 8, .4f, 6, 0, 8, 0, 1, .5625f, .1f, 0, width, height, 1, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0},
        {-1.7f, -.85f, 2, .1f, .2f, .85f, 2, 0, 1, .5625f, .1f, 0, width, height, 1, 0,
         1, 1, 0, 0, 1, 16, 0, 0, 0, 1, 0, 0}
    };
    for (UINT pass = 0; pass < PassCount; ++pass) {
        if (pass) transition(list.Get(), output.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyTextureRegion(&color, 0, 0, 0, &clear, nullptr);
        transition(list.Get(), output.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        pieces[0][7] = pass == Forced ? 2.f : 0.f;
        auto batch = [&](unsigned count) {
            return drawBands(list.Get(), depth.Get(), output.Get(), pieces, count);
        };
        if (pass>=Pulse) {
            // Tripling the near plane puts the same reversed-Z samples
            // at 9 and 90 m for the two long-distance passes.
            const float radius=pass==Pulse ? 25.3f : pass==FarPulse ? 90.f : 96.1f;
            float packet[bandConstants]={0,0,6,radius, 0,0,1,4,
                1,.5625f,pass==Pulse ? .1f : .3f,0,width,height,1,0,1,1,0,0,.75f,0,0,0,0,1,0,1};
            if (!drawProbe(list.Get(),depth.Get(),output.Get(),packet)) check(E_FAIL,"draw pulse");
        } else if (pass <= Diagonal) {
            if (!drawProbe(list.Get(), depth.Get(), output.Get(), pieces[pass == Diagonal]))
                check(E_FAIL, "drawProbe");
        } else if (pass == Invalid) {
            // A malformed second piece must not leave the first one on screen.
            if (batch(0) || batch(257)) check(E_FAIL, "invalid count accepted");
            pieces[1][0] = std::numeric_limits<float>::quiet_NaN();
            if (batch(2)) check(E_FAIL, "invalid coordinate accepted");
        } else {
            if (pass == Reversed || pass == Fresh) std::swap(pieces[0], pieces[1]);
            if (pass == Fresh) {
                // Move the nearer piece offscreen. Its previous depth must not persist.
                pieces[1][0] += 10;
                pieces[1][4] += 10;
            }
            if (!batch(2)) check(E_FAIL, "drawBands");
        }
        transition(list.Get(), output.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
        auto dst = location(readback.Get(), colorFormat, pass * bytes);
        list->CopyTextureRegion(&dst, 0, 0, 0, &color, nullptr);
    }

    ComPtr<ID3D12Fence> fence;
    REQUIRE(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
    HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!done) check(E_FAIL, "CreateEvent");
    REQUIRE(list->Close());
    ID3D12CommandList* lists[]{list.Get()};
    queue->ExecuteCommandLists(1, lists);
    REQUIRE(queue->Signal(fence.Get(), 1));
    REQUIRE(fence->SetEventOnCompletion(1, done));
    if (WaitForSingleObject(done, 30000) != WAIT_OBJECT_0) check(E_FAIL, "Fence wait");
    CloseHandle(done);
    REQUIRE(device->GetDeviceRemovedReason());
    releaseProbe();
    REQUIRE(readback->Map(0, nullptr, &data));
    auto pixels = static_cast<const BYTE*>(data);
#ifdef PACKED_TEST
    const auto decoded = decodeRGB9E5(pixels);
    pixels = decoded.data();
    std::puts("Decoded RGB9E5 output");
#endif
    bool ok = inspect(pixels, pixels + bytes) && inspectBands(pixels) &&
              inspectPulse(pixels,Pulse) && inspectPulse(pixels,FarPulse);
    readback->Unmap(0, &empty);
    return ok ? 0 : 1;
}
