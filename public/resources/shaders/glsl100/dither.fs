#version 100
precision mediump float;

varying vec2 fragTexCoord;
varying vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec2 resolution;
uniform float dither_scale;

float bayer4(vec2 p) {
    vec2 q = floor(mod(p, 4.0));
    float x = q.x;
    float y = q.y;
    float m = 0.0;

    if (y < 1.0) {
        if (x < 1.0) m = 0.0;
        else if (x < 2.0) m = 8.0;
        else if (x < 3.0) m = 2.0;
        else m = 10.0;
    } else if (y < 2.0) {
        if (x < 1.0) m = 12.0;
        else if (x < 2.0) m = 4.0;
        else if (x < 3.0) m = 14.0;
        else m = 6.0;
    } else if (y < 3.0) {
        if (x < 1.0) m = 3.0;
        else if (x < 2.0) m = 11.0;
        else if (x < 3.0) m = 1.0;
        else m = 9.0;
    } else {
        if (x < 1.0) m = 15.0;
        else if (x < 2.0) m = 7.0;
        else if (x < 3.0) m = 13.0;
        else m = 5.0;
    }

    return (m + 0.5) / 16.0;
}

void main() {
    vec4 texel = texture2D(texture0, fragTexCoord) * fragColor * colDiffuse;
    float lum = dot(texel.rgb, vec3(0.299, 0.587, 0.114));
    vec2 pixel = floor(fragTexCoord * resolution / dither_scale);
    float threshold = bayer4(pixel);
    float value = step(threshold, lum);
    gl_FragColor = vec4(vec3(value), texel.a);
}
