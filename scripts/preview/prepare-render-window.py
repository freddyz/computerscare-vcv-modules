#!/usr/bin/env python3
"""Derive offscreen CGL and hidden GLFW Window implementations from Rack source.

Keep Rack's exact private Internal layout rather than duplicating an SDK ABI.
Only the preview executable gets this constructor; Rack itself is never edited.
"""
from pathlib import Path
import re
import sys

source = (Path(sys.argv[1]) / 'src/window/Window.cpp').read_text()
internal = re.search(r'struct Window::Internal \{.*?\n\};', source, re.S)
start = source.index('Window::Window() {')
end = source.index('\n\nWindow::~Window()', start)
constructor = source[start:end]
constructor = re.sub(r'\tfloat contentScale;.*?(?=\tglfwSetWindowUserPointer)', '', constructor, flags=re.S)
constructor = re.sub(r'\tconst GLFWvidmode\* monitorMode.*?(?=\t// Set window callbacks)', '\tinternal->monitorRefreshRate = 60;\n\n', constructor, flags=re.S)
constructor = re.sub(r'\t// Set window callbacks.*?(?=\t// Set up GLEW)', '', constructor, flags=re.S)
constructor = re.sub(r'\t\tosdialog_message\([^\n]*\);\n', '', constructor)
if not internal or 'glfwShowWindow' in constructor or 'glfwGetVideoMode' in constructor:
    raise SystemExit('Unsupported Rack Window implementation; review preview initialization')
# Keep Rack's NanoVG/font setup, replacing only native-window creation for CGL.
window_start = constructor.index('\t// Set window hints')
window_end = constructor.index('\t// Set up GLEW')
native_setup = constructor[window_start:window_end]
headless_setup = r"""
    if (previewHeadless()) {
        CGLPixelFormatAttribute attributes[] = {
            kCGLPFAAllowOfflineRenderers, CGLPixelFormatAttribute(0)};
        CGLPixelFormatObj format = nullptr;
        GLint count = 0;
        auto error = CGLChoosePixelFormat(attributes, &format, &count);
        if (error != kCGLNoError || !format)
            throw Exception("Offscreen CGL pixel format: %s", CGLErrorString(error));
        error = CGLCreateContext(format, nullptr, &previewContext);
        CGLDestroyPixelFormat(format);
        if (error != kCGLNoError)
            throw Exception("Offscreen CGL context: %s", CGLErrorString(error));
        error = CGLSetCurrentContext(previewContext);
        if (error != kCGLNoError)
            throw Exception("Offscreen CGL activation: %s", CGLErrorString(error));
        internal->monitorRefreshRate = 60;
    } else {
""" + native_setup + '\n    }\n'
constructor = constructor[:window_start] + headless_setup + constructor[window_end:]
# Rack queries these during menu/layout operations. Headless captures have no
# physical keyboard or window, while GLFW mode retains Rack's implementation.
def method(signature):
    start = source.index(signature + ' {')
    end = source.index('\n}\n', start) + 3
    return source[start:end]
get_size = method('math::Vec Window::getSize()').replace(
    '{', '{\n\tif (!win) return math::Vec(1024, 720);', 1)
get_mods = method('int Window::getMods()').replace(
    '{', '{\n\tif (!win) return 0;', 1)
destructor = method('Window::~Window()').replace(
    '\tglfwDestroyWindow(win);',
    '\tif (win) glfwDestroyWindow(win);\n'
    '\telse if (previewContext) {\n'
    '\t\tCGLSetCurrentContext(nullptr);\n'
    '\t\tCGLDestroyContext(previewContext);\n'
    '\t\tpreviewContext = nullptr;\n\t}')
output = """// Generated for the development renderer only. Do not edit Rack's source.
#include <rack.hpp>
#include <app/Scene.hpp>
#include <window/Window.hpp>
#include <OpenGL/OpenGL.h>
#include <CoreFoundation/CoreFoundation.h>
#include <cstdlib>
#include <cstring>
#include <map>
namespace rack { namespace window {
static CGLContextObj previewContext = nullptr;
bool previewHeadless() {
    const char* renderer = std::getenv("RACK_PREVIEW_RENDERER");
    return !renderer || std::strcmp(renderer, "glfw") != 0;
}
void previewPollEvents() {
    if (previewHeadless())
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .001, true);
    else
        glfwPollEvents();
}
""" + internal.group(0) + '\n' + constructor + '\n' + destructor + '\n' + get_size + '\n' + get_mods + '\n} }\n'
Path(sys.argv[2]).write_text(output)
