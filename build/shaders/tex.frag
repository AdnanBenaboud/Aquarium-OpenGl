#version 330 core
in vec2 uv;
out vec4 FragColor;

uniform sampler2D tex;
uniform float alpha;

void main() {
    FragColor = vec4(texture(tex, uv).rgb, alpha);
}
