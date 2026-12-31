#version 100
precision mediump float;

varying vec2 fragTexCoord;
varying vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec2 resolution;
uniform float dither_scale;

float bayer2(vec2 p) {
    vec2 q = floor(mod(p, 2.0));
    if (q.y < 1.0) return (q.x < 1.0) ? 0.0 : 2.0;
    return (q.x < 1.0) ? 3.0 : 1.0;
}

float bayer4(vec2 p) {
    return 4.0 * bayer2(p) + bayer2(floor(p / 2.0));
}

float bayer8(vec2 p) {
    float m = 4.0 * bayer4(p) + bayer2(floor(p / 4.0));
    return (m + 0.5) / 64.0;
}

void main() {
    vec4 texel = texture2D(texture0, fragTexCoord) * fragColor * colDiffuse;
    vec2 pixel = floor(fragTexCoord * resolution / dither_scale);
    float threshold = bayer8(pixel);
    float levels = 3.0;
    vec3 color = floor(texel.rgb * levels + threshold) / levels;
    gl_FragColor = vec4(color, texel.a);
}
