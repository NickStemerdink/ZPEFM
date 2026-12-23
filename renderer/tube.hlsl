// MAD depth probe. Camera coordinates are metres, +X right, +Y up, +Z forward.
// Neither path uses a vertex buffer or sampler.
cbuffer TubeFrame : register(b0)
{
    float4 startRadius; // First end in camera space, radius.
    float4 endMode;     // Second end, mode (0 normal, 1 distance, 2 ignore depth, 3 raw, 4 pressure wave).
    float4 projection;  // Tangents of half FOV (x, y), near, far (<= 0 for infinity).
    float4 viewport;    // Output width and height, reversed Z, tolerance in metres.
    float4 depthRect;   // Output UV to source depth UV, scale.xy and offset.zw.
    float4 lighting;    // Linear HDR brightness, style flags, dispatch origin.xy.
    float4 worldUp;     // World vertical in camera space. Zero for the round diagnostic.
};
Texture2D<float> sceneDepth : register(t0);

float4 VS(uint id : SV_VertexID) : SV_Position
{
    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? -3.0 : 1.0, 0.0, 1.0);
}

// A perspective depth sample encodes axial distance, not ray distance.
// Work directly with reversed Z to preserve precision far from the camera.
float viewZ(float sampleZ)
{
    float weight = viewport.z > 0.5 ? sampleZ : (1.0 - sampleZ);
    float ratio = projection.w > projection.z ? projection.z / projection.w : 0.0;
    return projection.z / max(1e-10, lerp(ratio, 1.0, weight));
}

static const float MISS = 1e15;

float sphereEntry(float3 ray, float3 center, float radius)
{
    float along = dot(center, ray);
    float3 delta = center - along * ray;
    float chordSq = radius * radius - dot(delta, delta);
    return chordSq >= 0.0 ? along - sqrt(max(chordSq, 0.0)) : MISS;
}

// Intersect the actual curved surface. Using the centre line for depth
// would cut the tube in half anywhere it touches a car or wall.
float capsuleEntry(float3 ray, float3 a, float3 b, float3 axis, float span, float radius)
{
    float entry = min(sphereEntry(ray, a, radius), sphereEntry(ray, b, radius));
    float3 side = cross(axis, ray);
    float denom = dot(side, side);
    if (denom > 1e-9)
    {
        float nearest = dot(cross(axis, a), side) / denom;
        float offset = dot(a, side);
        float disc = radius * radius * denom - offset * offset;
        float t = nearest - sqrt(max(0.0, disc)) / denom;
        float u = dot(ray * t - a, axis);
        if (disc >= 0.0 && u >= 0.0 && u <= span)
            entry = min(entry, t);
    }
    return entry;
}

float3 shade(float3 normal, float3 ray, float axial, float span)
{
    // A charcoal elastomer with diffuse skylight and soft grazing edges.
    // The short moulded collars only occur at true attachment points.
    uint style = uint(lighting.y);
    bool atStart = axial < span * 0.5;
    bool fitting = (style & (atStart ? 1u : 2u)) == 0;
    bool gold = (style & (atStart ? 4u : 8u)) != 0;
    float edge = fitting ? min(axial, span - axial) : 1.0;
    float collar = 1.0 - smoothstep(0.136, 0.15, edge);
    float marker = gold ? 1.0 - smoothstep(0.014, 0.022, abs(edge - 0.072)) : 0.0;
    float3 rubber = (style & 16u) != 0 ? float3(0.57, 0.60, 0.63) : float3(0.22, 0.235, 0.25);
    float3 base = lerp(rubber, float3(0.145, 0.16, 0.175), collar);
    base = lerp(base, float3(0.76, 0.59, 0.32), marker);
    float top = dot(normal, worldUp.xyz);
    float facing = saturate(dot(-ray, normal));
    float diffuse = 0.94 + 0.34 * top + 0.09 * facing;
    float rim = (1.0 - facing) * (1.0 - facing);
    return saturate(base * diffuse + float3(0.040, 0.046, 0.052) * rim);
}

// Stretch the ray into circular cross-section space. A horizontal band
// has a 2:1 oval profile. The squeeze eases continuously
// on steep spans, avoiding an unstable orientation near vertical.
float3 stretch(float3 v, float3 thin)
{
    return v + thin * dot(v, thin);
}

float4 renderTube(float2 position, out float tubeZ)
{
    tubeZ = MISS;
    float2 uv = position / viewport.xy;
    float3 ray = normalize(float3((uv * float2(2.0, -2.0) + float2(-1.0, 1.0)) * projection.xy, 1.0));
    int mode = (int)endMode.w;
    float raw = 0.0;
    float2 depthUV = uv * depthRect.xy + depthRect.zw;
    uint w, h;
    sceneDepth.GetDimensions(w, h);
    bool validDepth = w > 0 && h > 0 && all(depthUV >= 0.0) && all(depthUV < 1.0);
    if (mode != 2 && !validDepth) return 0.0;
    if (mode != 2)
    {
        int2 texel = int2(depthUV * float2(w, h));
        raw = sceneDepth.Load(int3(texel, 0));
    }
    float sceneZ = mode == 2 ? MISS : viewZ(raw);
    if (mode == 3) return float4(raw.xxx, 1.0);
    if (mode == 1)
    {
        float gray = 1.0 / (1.0 + sceneZ / 20.0);
        return float4(gray.xxx, 1.0);
    }

    float3 a = startRadius.xyz, b = endMode.xyz;
    float radius = startRadius.w;
    float span = length(b - a);
    if (span < 0.001 || radius <= 0.0) return 0.0;
    float3 axis = (b - a) / span;
    float3 thin = cross(axis, worldUp.xyz);
    float3 scaledRay = stretch(ray, thin);
    float invLength = rsqrt(dot(scaledRay, scaledRay));
    float scaledT = capsuleEntry(scaledRay * invLength, stretch(a, thin), stretch(b, thin),
                                 axis, span, radius);
    if (scaledT >= MISS) return 0.0;
    float t = scaledT * invLength;
    float3 p = ray * t;
    if (p.z < projection.z || p.z > sceneZ + viewport.w ||
        (projection.w > projection.z && p.z > projection.w))
        return 0.0;
    float u = clamp(dot(p - a, axis), 0.0, span);
    // The gradient of the elliptical surface is M-transpose times M.
    float3 delta = stretch(p - (a + axis * u), thin);
    float3 normal = normalize(stretch(delta, thin));
    tubeZ = p.z;
    return float4(shade(normal, ray, u, span), 1.0);
}

float4 PS(float4 position : SV_Position) : SV_Target0
{
    float tubeZ;
    return renderTube(position.xy, tubeZ);
}

#ifdef PACKED_RGB9E5
// The host upscaler stores a shared-exponent RGB triplet via a uint UAV.
// Check the largest mantissa for a carry into the next exponent.
uint packRGB9E5(float3 rgb)
{
    rgb = clamp(rgb, 0.0, 65408.0);
    float peak = max(max(rgb.r, rgb.g), max(rgb.b, exp2(-16.0)));
    float exponent = max(0.0, floor(log2(peak)) + 16.0);
    float scale = exp2(24.0 - exponent);
    if (peak * scale >= 511.5)
    {
        scale *= 0.5;
        exponent += 1.0;
    }
    uint3 mantissa = uint3(floor(rgb * scale + 0.5));
    return mantissa.r | (mantissa.g << 9) | (mantissa.b << 18) | (uint(exponent) << 27);
}
RWTexture2D<uint> outputImage : register(u0);
#else
RWTexture2D<float4> outputImage : register(u0);
#endif
#ifdef MAD_DEPTH
// Separate from the game's read-only scene depth. Only pixels that pass
// both depth tests can replace a previously drawn piece at a crossing.
RWTexture2D<float> bandDepth : register(u1);
#endif

// The wave lives in metres. Convert each sampled depth back to camera space
// before shading the intersection with asphalt, facades and moving surfaces.
float pressureCone(float3 delta, float distanceToSource)
{
    float cosine = dot(delta, endMode.xyz) / max(distanceToSource, 0.001);
    return smoothstep(0.707107, 0.79, cosine);
}

void renderPulse(uint2 pixel)
{
    float2 uv = (float2(pixel) + 0.5) / viewport.xy;
    float2 coord = uv * depthRect.xy + depthRect.zw;
    if (any(coord < 0.0) || any(coord >= 1.0)) return;
    uint w, h;
    sceneDepth.GetDimensions(w, h);
    float z = viewZ(sceneDepth.Load(int3(int2(coord * float2(w, h)), 0)));
    float3 ray = normalize(float3((uv * float2(2.0, -2.0) + float2(-1.0, 1.0)) * projection.xy, 1.0));
    float3 origin = startRadius.xyz;
    float r = startRadius.w;
    // Measure against the real surface. A camera-relative distance cap
    // would turn the sky into a wall as the wave reaches that distance.
    float sceneDistance = z / ray.z;
    float3 surface = ray * sceneDistance - origin;
    float d = length(surface);
    float lag = r - d;
    float width = 0.125 + 0.017 * r;
    float echoLag = 0.45 + r * 0.055;
    // Inside the sphere the far face is behind the sampled surface.
    // Skip the rest of the pass once both the tail and echo have passed.
    if (lag > max(5.0, echoLag + width * 0.62)) return;
    float gate = pressureCone(surface, d);
    float edge = 1.0 - smoothstep(0.0, width, abs(lag));
    float tail = smoothstep(-0.15, 0.15, lag) * exp2(-max(lag, 0.0) * 2.8);
    float echo = 1.0 - smoothstep(0.0, width * 0.62, abs(lag - echoLag));
    float3 light = gate * (float3(0.53, 0.98, 1.0) * edge +
                          float3(0.12, 0.53, 0.84) * tail +
                          float3(0.09, 0.27, 0.39) * echo);

    // Soften the upper edge against tall buildings without cutting off a raised shot.
    float height = abs(dot(surface - endMode.xyz * dot(surface, endMode.xyz), worldUp.xyz));
    light *= 1.0 - 0.9 * smoothstep(2.2, 6.0, height);

    // Airborne wisps ride the far face of the spherical cap. Stop at
    // foreground depth. Sparse ripples leave the middle of the sight clear.
    float along = dot(origin, ray);
    float chordSq = r*r - dot(origin,origin) + along*along;
    float t = along + sqrt(max(0.0, chordSq));
    if (chordSq > 0.0 && t > projection.z && t < sceneDistance)
    {
        float3 delta = ray * t - origin;
        float3 side = cross(worldUp.xyz, endMode.xyz);
        float lateral = dot(delta, side);
        float elevation = dot(delta, worldUp.xyz);
        float phase = sin(lateral * 1.85 + r * 1.35) + 0.38 * sin(lateral * 5.2 - r * 2.5);
        float lift = -0.78 + 0.11 * phase + 0.04 * r;
        float haze = exp2(-abs(elevation - lift) * 3.2);
        float curl = exp2(-abs(elevation - lift - 0.37 - 0.16 * phase) * 13.0);
        float glints = saturate(phase * 0.7 + 0.26);
        float scattering = 0.23 * haze + 0.28 * curl * glints;
        light += float3(0.18, 0.73, 1.0) * (pressureCone(delta, r) * scattering);
    }
    float fade = smoothstep(0.15, 1.25, r) * (1.0 - smoothstep(90.0, 96.0, r));
    light *= fade * (0.32 + 0.68 * worldUp.w) * 0.68;
    if (max(light.r, max(light.g,light.b)) < 0.001) return;
    // Exactly one invocation owns each pixel. RGB9E5 can be loaded via
    // R32_UINT on shader model 5, so the existing street stays visible.
#ifdef PACKED_RGB9E5
    uint word = outputImage[pixel];
    uint3 mantissas = uint3(word,word >> 9,word >> 18) & 511u;
    float3 base = float3(mantissas) * exp2(float(word >> 27) - 24.0);
    outputImage[pixel] = packRGB9E5(base + light * lighting.x);
#else
    // The test path uses an RGBA output. Avoid unsupported typed UAV loads.
    if (light.b > 0.026) outputImage[pixel] = float4(light * lighting.x, 1.0);
#endif
}
[numthreads(8, 8, 1)]
void CS(uint3 id : SV_DispatchThreadID)
{
    uint2 pixel = id.xy + uint2(lighting.zw);
    if (any(pixel >= uint2(viewport.xy))) return;
#ifdef MAD_DEPTH
    if (lighting.y < 0.0)
    {
        bandDepth[pixel] = MISS;
        return;
    }
#endif
    float tubeZ;
    if (endMode.w == 4.0)
    {
        renderPulse(pixel);
        return;
    }
    float4 color = renderTube(float2(pixel) + 0.5, tubeZ);
    if (color.a > 0.0)
    {
#ifdef MAD_DEPTH
        if ((uint(lighting.y) & 32u) != 0 && tubeZ < MISS)
        {
            if (tubeZ >= bandDepth[pixel]) return;
            bandDepth[pixel] = tubeZ;
        }
#endif
        // Preserve the exact diagnostic values, including raw hardware Z.
        if (endMode.w == 0.0 || endMode.w == 2.0)
            color.rgb = pow(abs(color.rgb), 2.2) * lighting.x;
#ifdef PACKED_RGB9E5
        outputImage[pixel] = packRGB9E5(color.rgb);
#else
        outputImage[pixel] = color;
#endif
    }
}
