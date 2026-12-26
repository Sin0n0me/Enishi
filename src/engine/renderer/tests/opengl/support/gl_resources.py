"""OpenGL fixtures shared by offscreen shader tests."""
import ctypes as c

from gl_test_checks import check
from gl_test_context import gl

U = c.c_uint
I = c.c_int
P = c.c_void_p
TEXTURE = 0x0DE1
FRAMEBUFFER = 0x8D40
FLOAT = 0x1406


def identity():
    return [float(row == column) for column in range(4) for row in range(4)]


def object_id(function):
    value = U()
    gl(function, None, I, c.POINTER(U))(1, c.byref(value))
    return value.value


def compile_shader(path, stage):
    source = path.read_bytes()
    shader = gl("glCreateShader", U, U)(stage)
    text = c.c_char_p(source)
    gl("glShaderSource", None, U, I, c.POINTER(c.c_char_p), P)(shader, 1, c.byref(text), None)
    gl("glCompileShader", None, U)(shader)
    status = I()
    gl("glGetShaderiv", None, U, U, c.POINTER(I))(shader, 0x8B81, c.byref(status))
    log = c.create_string_buffer(8192)
    gl("glGetShaderInfoLog", None, U, I, P, P)(shader, len(log), None, log)
    check(status.value == 1, str(path) + ": " + log.value.decode())
    return shader


def link_program(result):
    gl("glLinkProgram", None, U)(result)
    status = I()
    gl("glGetProgramiv", None, U, U, c.POINTER(I))(result, 0x8B82, c.byref(status))
    log = c.create_string_buffer(8192)
    gl("glGetProgramInfoLog", None, U, I, P, P)(result, len(log), None, log)
    check(status.value == 1, log.value.decode())
    gl("glUseProgram", None, U)(result)
    return result


def program(directory, vertex, fragment):
    result = gl("glCreateProgram", U)()
    for filename, stage in ((vertex, 0x8B31), (fragment, 0x8B30)):
        shader = compile_shader(directory / filename, stage)
        gl("glAttachShader", None, U, U)(result, shader)
        gl("glDeleteShader", None, U)(shader)
    return link_program(result)


def bind_texture(unit, texture):
    gl("glActiveTexture", None, U)(0x84C0 + unit)
    gl("glBindTexture", None, U, U)(TEXTURE, texture)


def texture(internal, fmt, width, height, data=None):
    result = object_id("glGenTextures")
    bind_texture(0, result)
    gl("glTexImage2D", None, U, I, I, I, I, I, U, U, P)(
        TEXTURE, 0, internal, width, height, 0, fmt, FLOAT, data)
    for parameter in (0x2801, 0x2800):  # min/mag filter
        gl("glTexParameteri", None, U, U, I)(TEXTURE, parameter, 0x2600)
    gl("glTexParameteri", None, U, U, I)(TEXTURE, 0x813D, 0)  # max mip level
    return result


def framebuffer(texture_id, attachment, color):
    result = object_id("glGenFramebuffers")
    gl("glBindFramebuffer", None, U, U)(FRAMEBUFFER, result)
    gl("glFramebufferTexture2D", None, U, U, U, U, I)(FRAMEBUFFER, attachment, TEXTURE, texture_id, 0)
    gl("glDrawBuffer", None, U)(0x8CE0 if color else 0)
    gl("glReadBuffer", None, U)(0x8CE0 if color else 0)
    status = gl("glCheckFramebufferStatus", U, U)(FRAMEBUFFER)
    check(status == 0x8CD5, f"incomplete FBO {status:#x}")
    return result
