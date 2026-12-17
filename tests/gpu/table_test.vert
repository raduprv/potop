#version 450
// (one triangle over the whole target, from the vertex's number)
void main()
{
	gl_Position = vec4(float((gl_VertexIndex << 1) & 2) * 2.0 - 1.0, float(gl_VertexIndex & 2) * 2.0 - 1.0, 0.0, 1.0);
}
