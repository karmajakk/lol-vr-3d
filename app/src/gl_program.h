// lol-vr — compiling and linking a GLSL program, in one place for scene.cpp, dungeon.cpp and
// xr_platform.cpp (1.5.3: there were three copies).
#pragma once

#include <GLES3/gl3.h>
#include <string>

namespace lolvr {

// A failure is told to report(what, log): what = "shader" or "liaison", log = the driver's message.
typedef void (*GlslReport)(const char *what, const char *log);

inline GLuint glslCompile(GLenum type, const std::string &src, GlslReport report) {
	GLuint s = glCreateShader(type);
	const char *p = src.c_str();
	glShaderSource(s, 1, &p, nullptr);
	glCompileShader(s);
	GLint ok = 0;
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok && report) {
		char log[2048] = {0};
		glGetShaderInfoLog(s, sizeof(log) - 1, nullptr, log);
		report("shader", log);
	}
	return s;
}

// The program from its two sources (used as they are: each starts with its #version line). linked:
// whether the link worked.
inline GLuint glslLink(const std::string &vs, const std::string &fs, GlslReport report, bool *linked = nullptr) {
	GLuint p = glCreateProgram();
	GLuint v = glslCompile(GL_VERTEX_SHADER, vs, report);
	GLuint f = glslCompile(GL_FRAGMENT_SHADER, fs, report);
	glAttachShader(p, v);
	glAttachShader(p, f);
	glLinkProgram(p);
	GLint ok = 0;
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if (!ok && report) {
		char log[2048] = {0};
		glGetProgramInfoLog(p, sizeof(log) - 1, nullptr, log);
		report("liaison", log);
	}
	glDeleteShader(v);
	glDeleteShader(f);
	if (linked)
		*linked = ok != 0;
	return p;
}

} // namespace lolvr
