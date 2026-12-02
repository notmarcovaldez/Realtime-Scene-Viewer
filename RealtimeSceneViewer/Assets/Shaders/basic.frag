#version 330 core

in vec3 normal;

uniform vec3 color;

out vec4 fragColor;

const vec3 lightDirection = normalize(vec3(0.4, 1.0, 0.6));

void main()
{
	float diffuse = max(dot(normalize(normal), lightDirection), 0.0);
	fragColor = vec4(color * (0.25 + 0.75 * diffuse), 1.0);
}
