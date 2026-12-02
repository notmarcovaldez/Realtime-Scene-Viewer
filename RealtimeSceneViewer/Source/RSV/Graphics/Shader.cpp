#include <RSV/Graphics/Shader.h>
#include <glad/glad.h>
#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace rsv;

rsv::Shader::Shader(const std::string& vertexPath, const std::string& fragmentPath)
{
	std::string vertexSource = ReadFile(vertexPath);
	std::string fragmentSource = ReadFile(fragmentPath);

	ui32 vertexShader = Compile(GL_VERTEX_SHADER, vertexSource);
	ui32 fragmentShader = 0;
	try
	{
		fragmentShader = Compile(GL_FRAGMENT_SHADER, fragmentSource);
	}
	catch (...)
	{
		glDeleteShader(vertexShader);
		throw;
	}

	m_programID = glCreateProgram();
	glAttachShader(m_programID, vertexShader);
	glAttachShader(m_programID, fragmentShader);
	glLinkProgram(m_programID);

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	i32 success = 0;
	glGetProgramiv(m_programID, GL_LINK_STATUS, &success);
	if (!success)
	{
		char infoLog[1024];
		glGetProgramInfoLog(m_programID, sizeof(infoLog), nullptr, infoLog);
		glDeleteProgram(m_programID);
		m_programID = 0;
		throw std::runtime_error("Shader link failed\n" + std::string(infoLog));
	}
}

void rsv::Shader::Use() const
{
	glUseProgram(m_programID);
}

void rsv::Shader::SetMatrix4x4(const std::string& name, const Matrix4x4& value) const
{
	glUniformMatrix4fv(glGetUniformLocation(m_programID, name.c_str()), 1, GL_FALSE, value.GetData());
}

void rsv::Shader::SetVec3(const std::string& name, const Vec3& value) const
{
	glUniform3f(glGetUniformLocation(m_programID, name.c_str()), value.x, value.y, value.z);
}

rsv::Shader::~Shader()
{
	glDeleteProgram(m_programID);
}

std::string rsv::Shader::ReadFile(const std::string& path) const
{
	std::ifstream file(path);
	if (!file.is_open())
	{
		throw std::runtime_error("Could not open shader file " + path);
	}

	std::stringstream buffer;
	buffer << file.rdbuf();
	return buffer.str();
}

ui32 rsv::Shader::Compile(ui32 type, const std::string& source) const
{
	ui32 shader = glCreateShader(type);
	const char* sourceText = source.c_str();
	glShaderSource(shader, 1, &sourceText, nullptr);
	glCompileShader(shader);

	i32 success = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
	if (!success)
	{
		char infoLog[1024];
		glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
		glDeleteShader(shader);
		throw std::runtime_error("Shader compile failed\n" + std::string(infoLog));
	}

	return shader;
}
