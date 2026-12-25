layout(location = 0) in vec2 aNdc;
layout(location = 1) in vec2 aShape;
layout(location = 2) in vec3 aInfo;  // along, kind, seed

out vec2 vShape;
out float vAlong;
flat out float vKind;
flat out float vSeed;

void main() {
    vShape = aShape;
    vAlong = aInfo.x;
    vKind = aInfo.y;
    vSeed = aInfo.z;
    gl_Position = vec4(aNdc, 0.0, 1.0);
}
