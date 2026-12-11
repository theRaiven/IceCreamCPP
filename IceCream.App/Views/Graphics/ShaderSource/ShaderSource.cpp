#include "ShaderSource.h"

#include <iostream>
#include <cstdlib>

// Шейдеры
const char* VertexShaderSource = R"(
#version 330 core

layout(location = 0) in vec3 aPosition;

layout(location = 1) in vec4 aColor;
layout(location = 2) in vec3 aNormal;
out vec4 PartColor;
out vec3 SmoothNormal;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

out float Height;
out vec3 WorldPosition;
out vec3 ObjectPosition;

void main()
{
	PartColor = aColor;
    SmoothNormal = aNormal;
	ObjectPosition = aPosition;
	Height = aPosition.z;
	vec4 position = uModel * vec4(aPosition, 1.0);

	WorldPosition = position.xyz;
	gl_Position = uProjection * uView * position;
}
)";
const char* FragmentShaderSource = R"(
#version 330 core

in vec4 PartColor;
in vec3 SmoothNormal;
uniform int uHasColors;
in vec3 WorldPosition;
in vec3 ObjectPosition;
in float Height;

uniform sampler2D uShadowMap;
uniform mat4 uLightSpaceMatrix;
uniform int uUseShadow;

uniform vec4 uBodyColor;
uniform vec4 uConeColor;
uniform vec4 uCapColor;
uniform float uJoinHeight;
uniform int uHasParts;

uniform vec4 uCutPlane;
uniform int uGhostPass;
uniform float uTransparentSide;

uniform int uLightType;

uniform float uAmbientIntensity;
uniform float uEmissionIntensity;
uniform float uLightIntensity;

uniform vec3 uLightPosition;
uniform vec3 uLightDirection;

uniform float uSpotAngle;
uniform float uSpotExponent;

uniform int uFlashlightEnabled;
uniform vec3 uFlashlightPosition;
uniform vec3 uFlashlightDirection;
uniform float uFlashlightIntensity;
uniform float uFlashlightAngle;
uniform float uFlashlightRange;

out vec4 FragColor;

float ShadowVisibility(	vec3 objectPosition, vec3 normal, vec3 lightDirection)
{
	vec4 lightPosition = uLightSpaceMatrix * vec4(objectPosition, 1.0);

	if (lightPosition.w <= 0.0)
	{
		return 1.0;
	}

	vec3 projected = lightPosition.xyz / lightPosition.w;

	projected = projected * 0.5 + 0.5;

	if (projected.x < 0.0 || projected.x > 1.0 || projected.y < 0.0 || projected.y > 1.0 || projected.z < 0.0 || projected.z > 1.0)
	{
		return 1.0;
	}

	float firstDepth = texture( uShadowMap,	projected.xy).r;

	float currentDepth = projected.z;

	float bias = max(0.0015 * (1.0 - max(dot(normal, lightDirection), 0.0)),	0.0003);

	if (currentDepth - bias > firstDepth)
	{
		return 0.0;
	}

	return 1.0;
}

void main()
{
	// Отсекаем часть фигуры для текущего прохода.
	float side = dot(uCutPlane, vec4(ObjectPosition, 1.0)) * uTransparentSide;

	if (uGhostPass == 0 && side > 0.000001)
	{
		discard;
	}

	if (uGhostPass == 1 && side <= 0.000001)
	{
		discard;
	}

    // Интерполированная нормаль: освещение по Фонгу.
    // На острых рёбрах MeshRenderer не смешивает нормали соседних граней.
    vec3 normal = normalize(SmoothNormal);

	vec3 lightDirection = vec3(0.0);
	float lightFactor = 1.0;

	if (uLightType == 0)
	{
		// Направленный источник.
		// uLightDirection направлен от источника, а нам нужен вектор к нему.
		lightDirection = -uLightDirection / max(length(uLightDirection), 0.000001);
	}
	else
	{
		// Точечный источник или прожектор.
		vec3 toLight = uLightPosition - ObjectPosition;
		float distanceToLight = length(toLight);

		lightDirection = toLight / max(distanceToLight, 0.000001);

		if (uLightType == 2)
		{
			// Проверяем, находится ли точка внутри конуса прожектора.
			vec3 spotDirection = uLightDirection / max(length(uLightDirection), 0.000001);
			float angleCos = dot(-lightDirection, spotDirection);
			float cutoffCos = cos(radians(clamp(uSpotAngle, 0.1, 89.9)));

			if (angleCos < cutoffCos)
			{
				lightFactor = 0.0;
			}
			else
			{
				// Чем больше показатель, тем уже яркая область у оси.
				lightFactor = pow(max(angleCos, 0.0), max(uSpotExponent, 0.0));

				if (uUseShadow == 1)
				{
					lightFactor *= ShadowVisibility(ObjectPosition,	normal,	lightDirection);
				}
			}
		}
	}

	// Освещённость зависит от угла между нормалью и направлением к свету.
	float diffuse = max(dot(normal, lightDirection), 0.0);
	float brightness = uAmbientIntensity + uLightIntensity * diffuse * lightFactor;

	if (uFlashlightEnabled == 1)
	{
		// Фонарик в координатах фигуры, как и остальные источники.
		vec3 toFlashlight = uFlashlightPosition - ObjectPosition;
		float distanceToFlashlight = length(toFlashlight);
		vec3 directionToFlashlight = toFlashlight / max(distanceToFlashlight, 0.000001);
		float angleCos = dot(-directionToFlashlight, uFlashlightDirection);
		float outerAngle = radians(clamp(uFlashlightAngle, 10.0, 70.0));
		float innerAngle = outerAngle * 0.70;
		float cone = smoothstep(cos(outerAngle), cos(innerAngle), angleCos);
		float normalizedDistance = distanceToFlashlight / max(uFlashlightRange, 0.001);
		float distanceFade = 1.0 - smoothstep(0.7, 1.0, normalizedDistance);
		float attenuation = distanceFade / (1.0 + 4.0 * normalizedDistance * normalizedDistance);
		brightness += uFlashlightIntensity * max(dot(normal, directionToFlashlight), 0.0) * cone * attenuation;
	}

	vec4 material;

	if (uHasColors == 1) { material = PartColor; }
    else if (uHasParts == 0)
	{
		material = uBodyColor;
	}
	else if (Height >= uJoinHeight)
	{
		// Фисташковое мороженое.
		material = uCapColor;
	}
	else
	{
		// Вафельный рожок.
		material = uConeColor;
	}

	// Собственная яркость материала не зависит от внешнего света.
	vec3 color = material.rgb * (brightness + uEmissionIntensity);

	float alpha = material.a;

	if (uGhostPass == 1)
	{
		alpha *= 0.16;
	}

	FragColor = vec4(color, alpha);
}
)";

const char* ShadowVertexShaderSource = R"(
#version 330 core

layout(location = 0) in vec3 aPosition;

uniform mat4 uLightSpaceMatrix;

void main()
{
	gl_Position = uLightSpaceMatrix * vec4(aPosition, 1.0);
}
)";

const char* ShadowFragmentShaderSource = R"(
#version 330 core

void main()
{
}
)";


GLuint CreateShadowShaderProgram()
{
	GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, ShadowVertexShaderSource);

	GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, ShadowFragmentShaderSource);

	GLuint program = glCreateProgram();

	glAttachShader(program, vertexShader);
	glAttachShader(program, fragmentShader);

	glLinkProgram(program);

	GLint success;

	glGetProgramiv(program, GL_LINK_STATUS, &success);

	if (!success)
	{
		char log[1024];

		glGetProgramInfoLog(program, sizeof(log), nullptr, log);

		std::cerr << "Ошибка линковки программы теней: " << log << std::endl;
		std::exit(EXIT_FAILURE);
	}

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	return program;
}
/// <summary>
/// Компилирует шейдер
/// </summary>
/// <param name="shaderType">Тип шейдера</param>
/// <param name="source">Источник кода шейдера</param>
/// <returns>Идентификатор скомпилированного шейдера</returns>
GLuint CompileShader(GLenum shaderType, const char* source)
{
	GLuint shader = glCreateShader(shaderType);

	glShaderSource(shader, 1, &source, nullptr);
	glCompileShader(shader);

	GLint success;

	glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

	if (!success)
	{
		char log[1024];

		glGetShaderInfoLog(shader, sizeof(log), nullptr, log);

		std::cerr << "Ошибка компиляции шейдера: " << log << std::endl;

		std::exit(EXIT_FAILURE);
	}

	return shader;
}

/// <summary>
/// Создает программу шейдеров
/// </summary>
/// <returns>Идентификатор программы шейдеров</returns>
GLuint CreateShaderProgram()
{
	GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, VertexShaderSource);
	GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, FragmentShaderSource);

	GLuint program = glCreateProgram();

	glAttachShader(program, vertexShader);
	glAttachShader(program, fragmentShader);

	glLinkProgram(program);

	GLint success;

	glGetProgramiv(program, GL_LINK_STATUS, &success);

	if (!success)
	{
		char log[1024];

		glGetProgramInfoLog(program, sizeof(log), nullptr, log);

		std::cerr << "Ошибка линковки программы: " << log << std::endl;

		std::exit(EXIT_FAILURE);
	}

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	return program;
}

const char* LineVertexShaderSource = R"(
#version 330 core

layout(location = 0) in vec3 aPosition;

uniform mat4 uMvp;

void main()
{
	gl_Position = uMvp * vec4(aPosition, 1.0);
}
)";

const char* LineFragmentShaderSource = R"(
#version 330 core

uniform vec4 uColor;

out vec4 FragColor;

void main()
{
	FragColor = uColor;
}
)";

GLuint CreateLineShaderProgram()
{
	GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, LineVertexShaderSource);
	GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, LineFragmentShaderSource);

	GLuint program = glCreateProgram();

	glAttachShader(program, vertexShader);
	glAttachShader(program, fragmentShader);
	glLinkProgram(program);

	GLint success;
	glGetProgramiv(program, GL_LINK_STATUS, &success);

	if (!success)
	{
		char log[1024];
		glGetProgramInfoLog(program, sizeof(log), nullptr, log);
		std::cerr << "Ошибка линковки программы линий: " << log << std::endl;
		std::exit(EXIT_FAILURE);
	}

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	return program;
}
