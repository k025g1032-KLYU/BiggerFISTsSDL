Texture2D<float4> imageTexture : register(t0, space2);
SamplerState imageSampler : register(s0, space2);
cbuffer UiFragmentUniforms : register(b0, space3) {
    float4 tint;
    float4 glyphBounds;
    float4 parameters;
};
struct VertexOutput {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

float GlyphCoverage(float2 uv) {
    const float halfTexel = 0.5 / 128.0;
    if (any(uv < glyphBounds.xy - halfTexel) ||
        any(uv >= glyphBounds.zw + halfTexel)) return 0.0;
    return imageTexture.SampleLevel(imageSampler,
        clamp(uv, glyphBounds.xy, glyphBounds.zw), 0.0).a;
}

float ExpandedCoverage(float2 uv, float2 radius, float center) {
    static const float2 directions[8] = {
        float2(1.0, 0.0), float2(-1.0, 0.0),
        float2(0.0, 1.0), float2(0.0, -1.0),
        float2(0.7071, 0.7071), float2(-0.7071, 0.7071),
        float2(0.7071, -0.7071), float2(-0.7071, -0.7071)
    };
    float coverage = center;
    [unroll] for (int index = 0; index < 8; ++index) {
        coverage = max(coverage, GlyphCoverage(uv + radius * directions[index]));
    }
    return coverage;
}

float4 main(VertexOutput input) : SV_Target0 {
    float2 uv = input.uv;
    if (parameters.x > 0.5) {
        if (parameters.y > 0.0) {
            // The expanded quad preserves one UV step per output pixel.
            float2 pixel = abs(float2(ddx(uv.x), ddy(uv.y)));
            float fill = GlyphCoverage(uv);
            if (parameters.z > 0.0)
                fill = ExpandedCoverage(uv, pixel * parameters.z, fill);
            float outer = ExpandedCoverage(uv,
                pixel * (parameters.y + parameters.z), fill);
            float outline = (outer - fill) * 0.92;
            float coverage = fill + outline;
            float3 color = (tint.rgb * fill +
                float3(0.02, 0.03, 0.04) * outline) / max(coverage, 0.001);
            return float4(color, coverage * tint.a);
        }
        uv = clamp(uv, glyphBounds.xy, glyphBounds.zw);
        // The atlas has transparent black pixels; use alpha as coverage only.
        float coverage = imageTexture.Sample(imageSampler, uv).a;
        return float4(tint.rgb, coverage * tint.a);
    }
    return imageTexture.Sample(imageSampler, uv) * tint;
}
