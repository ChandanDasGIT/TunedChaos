#version 440

// A glass bar or header inside its rounded shape: what lies behind it, blurred
// and a little more colourful, frosted (hazy and grainy), under the bar's colour. Near the edges it is
// bent, like the rim of a lens; a thin bright line runs along the edge.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 itemSize;      // the bar, in its own units
    float pxPerUnit;    // device pixels per item unit
    float texPerUnit;   // pixels of `source` per item unit
    float radius;       // top corners' radius, item units
    float bottomRadius; // bottom corners' radius
    float refraction;
    float saturation;
    float outline;      // the edge line's brightness
    float blur;         // 0..1
    float pad;          // the picture reaches this far past each edge, item units
    vec4 shade;         // the bar's colour over what is behind (premultiplied)
    float haze;         // frost: how much of hazeColor over what is behind, 0..1
    float grain;        // frost: the grain's strength
    vec4 hazeColor;     // frost's colour (opaque)
};

layout(binding = 1) uniform sampler2D source;
layout(binding = 2) uniform sampler2D overSource; // drawn over `source`

// Signed distance to the rounded rectangle (negative inside), item units.
float shapeDistance(vec2 p)
{
    float r = p.y < itemSize.y * 0.5 ? radius : bottomRadius;
    vec2 q = abs(p - itemSize * 0.5) - (itemSize * 0.5 - r);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

vec4 picture(vec2 uv, float lod)
{
    vec4 over = texture(overSource, uv, lod);
    return over + texture(source, uv, lod) * (1.0 - over.a);
}

// What is behind, blurred: taps on a disc, from a smaller copy (mipmap, by bias).
vec4 behind(vec2 uv)
{
    vec2 texel = 1.0 / (itemSize + 2.0 * pad);
    float reach = blur * 18.0; // item units
    float lod = log2(max(1.0, reach * texPerUnit / 3.0));
    vec4 sum = picture(uv, lod);
    const float golden = 2.39996;
    for (int i = 1; i < 16; ++i) {
        float r = sqrt(float(i) / 15.0) * reach;
        float a = float(i) * golden;
        sum += picture(uv + vec2(cos(a), sin(a)) * r * texel, lod);
    }
    return sum / 16.0;
}

void main()
{
    vec2 p = qt_TexCoord0 * itemSize;
    float d = shapeDistance(p);
    float inside = clamp(0.5 - d * pxPerUnit, 0.0, 1.0);

    // Outward direction of the nearest edge
    vec2 n = vec2(shapeDistance(p + vec2(1.0, 0.0)) - shapeDistance(p - vec2(1.0, 0.0)),
                  shapeDistance(p + vec2(0.0, 1.0)) - shapeDistance(p - vec2(0.0, 1.0)));
    n = length(n) > 0.0 ? normalize(n) : vec2(0.0);

    // The lens: near the edge, read from further inside (a magnified, bent rim)
    float bevel = min(24.0, min(itemSize.x, itemSize.y) * 0.3);
    float nearEdge = 1.0 - clamp(-d / bevel, 0.0, 1.0); // 1 at the edge, 0 inward
    vec2 bend = -n * refraction * bevel * 1.4 * nearEdge * nearEdge;
    vec2 uv = (p + bend + pad) / (itemSize + 2.0 * pad);
    vec4 color = behind(clamp(uv, vec2(0.0), vec2(1.0)));

    float grey = dot(color.rgb, vec3(0.299, 0.587, 0.114));
    color.rgb = max(mix(vec3(grey), color.rgb, 1.0 + saturation), vec3(0.0));

    // Frost: hazy, with a fixed grain (one value per device pixel)
    color.rgb = mix(color.rgb, hazeColor.rgb * color.a, haze);
    vec2 px = floor(p * pxPerUnit);
    float noise = fract(52.9829189 * fract(dot(px, vec2(0.06711056, 0.00583715)))) - 0.5;
    color.rgb = clamp(color.rgb + grain * noise * color.a, vec3(0.0), vec3(color.a));

    color = color * (1.0 - shade.a) + shade;

    // The edge line: about a device pixel and a half wide, just inside the edge
    float line = 1.0 - clamp((-d * pxPerUnit - 0.5) / 1.5, 0.0, 1.0);
    color.rgb = mix(color.rgb, vec3(color.a), outline * line);

    fragColor = color * inside * qt_Opacity;
}
