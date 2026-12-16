#version 440

// A glass panel: what lies behind it (the blurred backdrop, read at this pixel's
// place in the window), under the panel's own colour, inside its rounded shape.
// Liquid glass also bends the picture near the edges, like the rim of a lens,
// and lights the edges.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 itemSize;   // the panel, in its own units
    vec2 windowPx;   // the window, in device pixels
    float flipY;     // 1: the framebuffer counts y from the bottom (OpenGL)
    float pxPerUnit; // device pixels per item unit
    float radius;    // corner radius, item units
    float refraction;
    float rim;
    vec4 shade;      // the panel's colour (premultiplied)
};

layout(binding = 1) uniform sampler2D backdrop;

// Signed distance to the rounded rectangle (negative inside), item units.
float shapeDistance(vec2 p)
{
    vec2 q = abs(p - itemSize * 0.5) - (itemSize * 0.5 - radius);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
}

void main()
{
    vec2 p = qt_TexCoord0 * itemSize;
    float d = shapeDistance(p);
    float inside = clamp(0.5 - d, 0.0, 1.0);

    // Outward direction of the nearest edge
    vec2 n = vec2(shapeDistance(p + vec2(1.0, 0.0)) - shapeDistance(p - vec2(1.0, 0.0)),
                  shapeDistance(p + vec2(0.0, 1.0)) - shapeDistance(p - vec2(0.0, 1.0)));
    n = length(n) > 0.0 ? normalize(n) : vec2(0.0);

    float bevel = min(32.0, min(itemSize.x, itemSize.y) * 0.25);
    float nearEdge = 1.0 - clamp(-d / bevel, 0.0, 1.0); // 1 at the edge, 0 inward

    // The lens: near the edge, read from further inside (a magnified, bent rim)
    vec2 bend = -n * refraction * bevel * 1.6 * nearEdge * nearEdge;

    vec2 frag = gl_FragCoord.xy;
    if (flipY > 0.5)
        frag.y = windowPx.y - frag.y;
    vec2 uv = (frag + bend * pxPerUnit) / windowPx;
    vec3 color = texture(backdrop, clamp(uv, vec2(0.0), vec2(1.0))).rgb;

    // Liquid glass is a little more vivid than what is behind it
    float grey = dot(color, vec3(0.299, 0.587, 0.114));
    color = mix(vec3(grey), color, 1.0 + 0.35 * refraction);

    color = color * (1.0 - shade.a) + shade.rgb;

    // Light from the top left, along the edge
    float lit = 0.35 + 0.65 * max(dot(n, normalize(vec2(-1.0, -1.0))), 0.0);
    color += vec3(rim * lit * pow(nearEdge, 6.0) * 0.6);

    fragColor = vec4(color, 1.0) * inside * qt_Opacity;
}
