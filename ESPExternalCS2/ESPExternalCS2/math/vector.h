#pragma once

#include <cmath> // Incluir funções matemáticas padrão (ex: atan2, hypot)
#include <numbers> // Incluir constantes matemáticas (ex: pi)

// Criar uma estrutura para representar um vetor 4D (quatro dimensões)
struct vec4 {
	float w, x, y, z; // Componentes desse vetor
};

// Estrutura para representar um vetor 3D (três dimensões)
struct vec3 {

	float x, y, z; // Componentes do vetor

	// Sobrecarga do operador + para soma de vetores 3D
	vec3 operator+(vec3 other)
	{
		return { this->x + other.x, this->y + other.y, this->z + other.z };
	}

	// Sobrecarga do operador - para subtração de vetores 3D
	vec3 operator-(vec3 other)
	{
		return { this->x - other.x, this->y - other.y, this->z - other.z };
	}

	//Calcular o ângulo relativo do vetor em relãção à origem
	// x = ângulo de inclinação (pitch) em graus
	// y = ângulo de rotação (yaw) em graus
	// z = sempre 0

	vec3 RelativeAngle() {
		return{
			std::atan2(-z, std::hypot(x,y)) * (180.0f / std::numbers::pi_v<float>),
			std::atan2(y, x) * (180.0f / std::numbers::pi_v<float>), 0.0f
		};
	}
};

// Estrutura para representar um vetor 2D (duas dimensões)
struct vec2 {
	float x, y; // Componentes do vetor 
};