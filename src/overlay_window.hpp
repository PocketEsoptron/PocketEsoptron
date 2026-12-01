#pragma once
struct GLFWwindow;

// The see-through window over the game. OpenGL draws in a hidden window of its
// own, into a picture that's handed to Windows once a frame. A window OpenGL
// draws in itself can be shown without its see-through parts, e.g. with
// NVIDIA's "Vulkan/OpenGL present method" on layered.
namespace OverlayWindow {
    // Makes both windows, the see-through one not shown yet, and makes OpenGL
    // current. nullptr when that fails.
    GLFWwindow* Create(int width, int height, const char* title);
    // after glewInit
    bool StartDrawing();
    // between these two everything drawn goes into the picture, which
    // BeginFrame clears to see-through
    void BeginFrame();
    void EndFrame();
    // whether clicks go to what's under the window
    void SetClickThrough(bool through);
    void Destroy();
}
