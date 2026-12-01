#version 330 core
layout(triangles) in;
layout(triangle_strip, max_vertices = 18) out;

uniform mat4 pointShadowFaces[6];
uniform int pointShadowLayer;

void main() {
    for (int face = 0; face < 6; ++face) {
        for (int vertex = 0; vertex < 3; ++vertex) {
            gl_Layer = pointShadowLayer + face;
            gl_Position = pointShadowFaces[face] * gl_in[vertex].gl_Position;
            EmitVertex();
        }
        EndPrimitive();
    }
}
